#include "virtio_disk.hpp"
#include "../arch/x86_64/apic.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/kesme.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../zaman.hpp"
#include "pci.hpp"
#include "seri.hpp"
#include "virtio.hpp"

namespace virtio_disk {

namespace {

using namespace virtio;

constexpr uint16_t KIMLIK_GECIS = 0x1001, KIMLIK_MODERN = 0x1042;
constexpr uint8_t SINIF_DEPOLAMA = 0x01;

constexpr uint64_t F_SALT_OKUNUR = 1ULL << 5, F_BOSALT = 1ULL << 9;

constexpr uint32_t ISTEK_OKU = 0, ISTEK_YAZ = 1, ISTEK_BOSALT = 4;
constexpr uint8_t SONUC_TAMAM = 0;
constexpr uint8_t SONUC_BEKLIYOR = 0xFF;    // aygıt yazmadıysa "tamam" görünmesin

constexpr uint16_t BOY = 16;                // kuyruk: aynı anda tek istek, 3 tanım
constexpr uint32_t PARCA_SEKTOR = 8;        // DMA tamponu bir sayfa
constexpr uint64_t ZAMAN_ASIMI_MS = 5000;

struct Baslik {
    uint32_t tur;
    uint32_t ayrilmis;
    uint64_t sektor;
};

volatile uint8_t* ortak = nullptr;
volatile uint16_t* bildirim = nullptr;
volatile Tanim* tanim = nullptr;
volatile uint16_t* verilen = nullptr;
volatile uint16_t* biten = nullptr;
uint16_t son_biten = 0;

uint64_t istek_fiz = 0, veri_fiz = 0;       // başlık + durum sayfası, DMA tamponu
uint64_t sektorler = 0;
bool kuruldu = false, salt_okunur_ = false, bosaltma_var = false, bozuk = false;

volatile uint64_t bekleyen = 0;             // isteği bekleyen görevin kimliği
volatile uint64_t kesme_sayaci = 0;

// Aynı anda tek istek: tutan görev uyuyabilir, bu yüzden bayrak + vazgeç
// (döndürmeli kilit yalnızca bayrağın kendisini korur).
kilit::Kilit mesgul_kilidi{"disk"};
bool mesgul = false;

class Sira {
public:
    Sira()
    {
        for (;;) {
            {
                kilit::KilitliBolge bolge(mesgul_kilidi);
                if (!mesgul) {
                    mesgul = true;
                    return;
                }
            }
            gorev::vazgec();
        }
    }
    ~Sira()
    {
        kilit::KilitliBolge bolge(mesgul_kilidi);
        mesgul = false;
    }
    Sira(const Sira&) = delete;
    Sira& operator=(const Sira&) = delete;
};

void kesme_isleyici(kesme::Cerceve&)
{
    kesme_sayaci = kesme_sayaci + 1;
    if (const uint64_t k = bekleyen) gorev::durt_oncelikli(k);
    apic::eoi();
}

uint64_t sifir_sayfa()
{
    const uint64_t f = pmm::ayir();
    if (!f) cokme::panik("virtio_disk: bellek yok");
    auto* p = vmm::fiz<uint8_t>(f);
    for (uint32_t i = 0; i < 4096; i++) p[i] = 0;
    return f;
}

// Zinciri kurar, aygıta verir, bitene kadar uyur. Sira tutulurken.
bool istek(uint32_t tur, uint64_t lba, uint32_t bayt)
{
    if (bozuk) return false;
    auto* b = vmm::fiz<volatile Baslik>(istek_fiz);
    auto* durum = vmm::fiz<volatile uint8_t>(istek_fiz + sizeof(Baslik));
    b->tur = tur;
    b->ayrilmis = 0;
    b->sektor = lba;
    *durum = SONUC_BEKLIYOR;

    uint16_t n = 0;
    const auto ekle = [&n](uint64_t adres, uint32_t uzunluk, uint16_t bayrak) {
        tanim[n].adres = adres;
        tanim[n].uzunluk = uzunluk;
        tanim[n].bayrak = bayrak;
        tanim[n].sonraki = static_cast<uint16_t>(n + 1);
        n++;
    };
    ekle(istek_fiz, sizeof(Baslik), T_SONRAKI);
    if (bayt) ekle(veri_fiz, bayt, static_cast<uint16_t>(T_SONRAKI | (tur == ISTEK_OKU ? T_YAZILIR : 0)));
    ekle(istek_fiz + sizeof(Baslik), 1, T_YAZILIR);

    bekleyen = gorev::simdiki_kimlik();
    const uint16_t v = verilen[1];
    verilen[2 + v % BOY] = 0;
    engel();
    verilen[1] = static_cast<uint16_t>(v + 1);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    *bildirim = 0;

    const uint64_t son = zaman::ms() + ZAMAN_ASIMI_MS;
    for (;;) {
        // Denetim ve uyku kesmesiz: dürtme aradaki boşluğa düşmesin.
        cpu::KesmesizBolge bolge;
        if (biten[1] != son_biten) break;
        if (zaman::ms() >= son) break;
        gorev::uyu(cpu::tsc() + zaman::tsc_hz() / 10);
    }
    bekleyen = 0;
    if (biten[1] == son_biten) {
        bozuk = true;
        seri::yaz("Disk      : aygit 5 s icinde yanitlamadi, kullanim disi\n");
        return false;
    }
    son_biten++;
    return *durum == SONUC_TAMAM;
}

bool sinirda(uint64_t lba, uint32_t adet)
{
    return adet && lba < sektorler && adet <= sektorler - lba;
}

void baglam_denetle()
{
    if (!cpu::kesmeler_acik()) cokme::panik("virtio_disk: kesmeler kapaliyken cagrildi");
}

const pci::Aygit* aygiti_bul()
{
    for (uint32_t i = 0; i < pci::adet(); i++) {
        const pci::Aygit& a = pci::aygit(i);
        if (a.satici == SATICI && (a.kimlik == KIMLIK_MODERN || a.kimlik == KIMLIK_GECIS) && a.sinif == SINIF_DEPOLAMA) return &a;
    }
    return nullptr;
}

bool basarisiz(const char* neden)
{
    seri::yaz("Disk      : ");
    seri::yaz(neden);
    seri::yaz(", disk kullanilmiyor\n");
    return false;
}

} // namespace

bool kur()
{
    const pci::Aygit* a = aygiti_bul();
    if (!a) {
        seri::yaz("Disk      : virtio-blk yok\n");
        return false;
    }
    pci::efendi_ac(*a);
    const Yetenekler y = yetenekleri_oku(*a);
    if (!y.ortak || !y.bildirim || !y.aygit) return basarisiz("virtio 1.0 yetenekleri eksik");
    ortak = y.ortak;

    kesme::isleyici_kaydet(kesme::VEKTOR_DISK, kesme_isleyici);
    if (!msix_kur(*a, kesme::VEKTOR_DISK)) return basarisiz("MSI-X yok");

    uint64_t kabul = 0;
    if (!ozellik_anlas(ortak, F_SURUM_1, F_SALT_OKUNUR | F_BOSALT, kabul)) return basarisiz("ozellikler anlasilamadi");
    salt_okunur_ = kabul & F_SALT_OKUNUR;
    bosaltma_var = kabul & F_BOSALT;

    virtio::yaz<uint16_t>(ortak, MSIX_AYAR, VEKTOR_YOK);
    virtio::yaz<uint16_t>(ortak, KUYRUK_SEC, 0);
    if (virtio::oku<uint16_t>(ortak, KUYRUK_BOY) < BOY) return basarisiz("kuyruk cok kisa");
    virtio::yaz<uint16_t>(ortak, KUYRUK_BOY, BOY);

    // Tanımlar 0, avail 1024, used 1536: tek sayfada, hizalar sağlanır.
    const uint64_t kuyruk = sifir_sayfa();
    auto* p = vmm::fiz<volatile uint8_t>(kuyruk);
    tanim = reinterpret_cast<volatile Tanim*>(p);
    verilen = reinterpret_cast<volatile uint16_t*>(p + 1024);
    biten = reinterpret_cast<volatile uint16_t*>(p + 1536);
    istek_fiz = sifir_sayfa();
    veri_fiz = sifir_sayfa();

    virtio::yaz<uint64_t>(ortak, KUYRUK_TANIM, kuyruk);
    virtio::yaz<uint64_t>(ortak, KUYRUK_SURUCU, kuyruk + 1024);
    virtio::yaz<uint64_t>(ortak, KUYRUK_AYGIT, kuyruk + 1536);
    virtio::yaz<uint16_t>(ortak, KUYRUK_MSIX, 0);
    if (virtio::oku<uint16_t>(ortak, KUYRUK_MSIX) != 0) return basarisiz("MSI-X vektoru alinmadi");
    bildirim = reinterpret_cast<volatile uint16_t*>(y.bildirim + virtio::oku<uint16_t>(ortak, KUYRUK_BILDIRIM) * y.carpan);
    virtio::yaz<uint16_t>(ortak, KUYRUK_AC, 1);

    sektorler = *reinterpret_cast<volatile uint64_t*>(y.aygit);
    virtio::yaz<uint8_t>(ortak, DURUM, D_TANIDI | D_SURUCU | D_OZELLIK_TAMAM | D_HAZIR);
    kuruldu = true;

    seri::yaz("Disk      : virtio-blk, ");
    seri::yaz_sayi(sektorler);
    seri::yaz(" sektor (");
    seri::yaz_sayi(sektorler / 2048);
    seri::yaz(" MiB)");
    if (salt_okunur_) seri::yaz(", salt okunur");
    seri::yaz(", MSI-X -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_DISK);
    seri::yaz('\n');
    return true;
}

bool var_mi() { return kuruldu; }
uint64_t sektor_sayisi() { return sektorler; }
bool salt_okunur() { return salt_okunur_; }

bool oku(uint64_t lba, uint32_t adet, void* hedef)
{
    if (!kuruldu || !sinirda(lba, adet)) return false;
    baglam_denetle();
    Sira sira;
    auto* h = static_cast<uint8_t*>(hedef);
    while (adet) {
        const uint32_t n = adet < PARCA_SEKTOR ? adet : PARCA_SEKTOR;
        if (!istek(ISTEK_OKU, lba, n * SEKTOR)) return false;
        const auto* t = vmm::fiz<const uint8_t>(veri_fiz);
        for (uint32_t i = 0; i < n * SEKTOR; i++) h[i] = t[i];
        h += n * SEKTOR;
        lba += n;
        adet -= n;
    }
    return true;
}

bool yaz(uint64_t lba, uint32_t adet, const void* kaynak)
{
    if (!kuruldu || salt_okunur_ || !sinirda(lba, adet)) return false;
    baglam_denetle();
    Sira sira;
    const auto* k = static_cast<const uint8_t*>(kaynak);
    while (adet) {
        const uint32_t n = adet < PARCA_SEKTOR ? adet : PARCA_SEKTOR;
        auto* t = vmm::fiz<uint8_t>(veri_fiz);
        for (uint32_t i = 0; i < n * SEKTOR; i++) t[i] = k[i];
        if (!istek(ISTEK_YAZ, lba, n * SEKTOR)) return false;
        k += n * SEKTOR;
        lba += n;
        adet -= n;
    }
    return true;
}

bool bosalt()
{
    if (!kuruldu) return false;
    if (!bosaltma_var) return true;
    baglam_denetle();
    Sira sira;
    return istek(ISTEK_BOSALT, 0, 0);
}

// ---- Öz sınama ------------------------------------------------------------

namespace {

// tools/tum-testler.ps1 sınama diskinin ilk sektörüne yazar. Bu imza yoksa
// disk kullanıcınındır: yalnızca okunur.
constexpr char IMZA[] = "RAIDEN-DISK-SINAMA";
constexpr uint32_t UZUN = 20;               // üç DMA parçasına yayılır
constexpr uint32_t UZUN_LBA = 16;
uint8_t tampon[UZUN * SEKTOR], geri[UZUN * SEKTOR];

uint8_t desen(uint64_t i) { return static_cast<uint8_t>(i * 31 + (i >> 9) + 0x5A); }

void sina(bool iyi, const char* neden)
{
    if (iyi) return;
    seri::yaz("disk oz sinama: ");
    seri::yaz(neden);
    seri::yaz('\n');
    cokme::panik("disk oz sinama basarisiz");
}

struct Yarisci {
    uint64_t lba;
    volatile bool hata;
};
Yarisci yarisci[2];

// İki görev aynı anda: istekler sırayla gitmeli, tek kuyruk girdisi ezilmemeli.
void yarisci_isi(void* v)
{
    auto* y = static_cast<Yarisci*>(v);
    uint8_t b[SEKTOR];
    for (uint32_t t = 0; t < 40; t++) {
        for (uint32_t i = 0; i < SEKTOR; i++) b[i] = static_cast<uint8_t>(y->lba + t + i);
        if (!yaz(y->lba, 1, b)) y->hata = true;
        for (uint32_t i = 0; i < SEKTOR; i++) b[i] = 0;
        if (!oku(y->lba, 1, b)) y->hata = true;
        for (uint32_t i = 0; i < SEKTOR; i++)
            if (b[i] != static_cast<uint8_t>(y->lba + t + i)) y->hata = true;
    }
}

} // namespace

void oz_sinama()
{
    if (!kuruldu) return;
    const uint64_t kesme_once = kesme_sayaci;
    uint8_t s[SEKTOR];

    sina(sektorler > 0, "sektor sayisi sifir");
    sina(!oku(sektorler, 1, s), "sinir disi okuma kabul edildi");
    sina(!oku(sektorler - 1, 2, s), "sinirdan tasan okuma kabul edildi");
    sina(!oku(~0ULL, 2, s), "tasan lba kabul edildi");
    sina(!oku(0, 0, s), "sifir sektorluk okuma kabul edildi");
    sina(!yaz(sektorler, 1, s), "sinir disi yazma kabul edildi");
    sina(kesme_sayaci == kesme_once, "sinir disi istek aygita gitti");
    sina(oku(sektorler - 1, 1, s), "son sektor okunamadi");
    sina(oku(0, 1, s), "ilk sektor okunamadi");
    sina(kesme_sayaci >= kesme_once + 2, "okuma kesmesi gelmedi");

    // Aygıtın hata dönüşü: sürücünün sınırını aşıp doğrudan aygıta sor. Durum
    // baytına bakılmasa bu "başarılı" olurdu.
    {
        Sira sira;
        sina(!istek(ISTEK_OKU, sektorler, SEKTOR), "aygitin hata donusu gorulmedi");
    }

    // Kesme dürtüyor mu: dürtme yoksa her istek 100 ms'lik uyku yedeğine kalır.
    const uint64_t hiz_bas = zaman::ms();
    for (int i = 0; i < 20; i++) sina(oku(0, 1, s), "ilk sektor okunamadi");
    sina(zaman::ms() - hiz_bas < 1500, "20 okuma cok uzun surdu (kesme gorevi durtmuyor)");

    bool imzali = true;
    for (uint32_t i = 0; i < sizeof IMZA; i++) imzali = imzali && s[i] == static_cast<uint8_t>(IMZA[i]);
    if (!imzali) {
        seri::yaz("disk oz sinama: salt okuma sinamasi gecti (sinir denetimi, kesme); sinama imzasi yok, yazilmadi.\n");
        return;
    }

    sina(sektorler >= UZUN_LBA + UZUN + 3, "sinama diski cok kucuk");
    for (uint32_t i = 0; i < sizeof tampon; i++) tampon[i] = desen(i);
    sina(yaz(UZUN_LBA, UZUN, tampon), "uzun yazma basarisiz");
    sina(bosalt(), "bosaltma basarisiz");
    sina(oku(UZUN_LBA, UZUN, geri), "uzun okuma basarisiz");
    bool ayni = true;
    for (uint32_t i = 0; i < sizeof tampon; i++) ayni = ayni && tampon[i] == geri[i];
    sina(ayni, "okunan yazilanla ayni degil");

    // Parça sınırı kaymaları: ortadan okuma yazmayla aynı baytları vermeli.
    sina(oku(UZUN_LBA + 7, 3, geri), "kaymali okuma basarisiz");
    ayni = true;
    for (uint32_t i = 0; i < 3 * SEKTOR; i++) ayni = ayni && geri[i] == tampon[7 * SEKTOR + i];
    sina(ayni, "kaymali okuma yanlis sektorleri getirdi");

    // Son sektör: sınır denetimi bir eksik sayıyorsa burada yakalanır.
    for (uint32_t i = 0; i < SEKTOR; i++) s[i] = static_cast<uint8_t>(0xC0 ^ i);
    sina(yaz(sektorler - 1, 1, s), "son sektor yazilamadi");
    for (uint32_t i = 0; i < SEKTOR; i++) s[i] = 0;
    sina(oku(sektorler - 1, 1, s), "son sektor geri okunamadi");
    ayni = true;
    for (uint32_t i = 0; i < SEKTOR; i++) ayni = ayni && s[i] == static_cast<uint8_t>(0xC0 ^ i);
    sina(ayni, "son sektor yanlis");
    sina(bosalt(), "bosaltma basarisiz");

    uint64_t kimlik[2];
    for (int i = 0; i < 2; i++) {
        yarisci[i].lba = UZUN_LBA + UZUN + static_cast<uint64_t>(i);
        yarisci[i].hata = false;
        kimlik[i] = gorev::olustur("disk yarisci", yarisci_isi, &yarisci[i]);
        sina(kimlik[i] != 0, "gorev acilamadi");
    }
    while (gorev::yasiyor_mu(kimlik[0]) || gorev::yasiyor_mu(kimlik[1])) zaman::bekle_ms(1);
    sina(!yarisci[0].hata && !yarisci[1].hata, "es zamanli istekler birbirini bozdu");

    seri::yaz("disk oz sinama: sinir denetimi, kesme, ");
    seri::yaz_sayi(UZUN);
    seri::yaz(" sektor yaz/oku (DMA parcalari), son sektor, bosaltma, iki gorev ayni anda; dogru.\n");
}

} // namespace virtio_disk

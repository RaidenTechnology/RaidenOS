#include "virtio_ag.hpp"
#include "../arch/x86_64/apic.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/kesme.hpp"
#include "../bellek/fiziksel.hpp"
#include "../bellek/sanal.hpp"
#include "../cokme.hpp"
#include "../gorev.hpp"
#include "../kripto/rastgele.hpp"
#include "../zaman.hpp"
#include "pci.hpp"
#include "seri.hpp"
#include "virtio.hpp"

namespace virtio_ag {

namespace {

using namespace virtio;

constexpr uint16_t KIMLIK_GECIS = 0x1000, KIMLIK_MODERN = 0x1041;   // geçiş dönemi ve 1.0

constexpr uint64_t F_MAC = 1ULL << 5;

constexpr uint16_t BOY = 64;            // kuyruk başına girdi
constexpr uint32_t TAMPON = 2048;
constexpr uint32_t BASLIK = 12;         // virtio_net_hdr, F_SURUM_1 ile hep 12
constexpr uint32_t CERCEVE_AZAMI = 1514;

// Üç dizi tek sayfada: tanımlar 0, avail 1024, used 1536 (hizalar sağlanır).
struct Kuyruk {
    uint16_t no = 0;
    volatile uint16_t* bildirim = nullptr;
    volatile Tanim* tanim = nullptr;
    volatile uint16_t* verilen = nullptr;   // [0] bayrak, [1] sayaç, [2..] halka
    volatile uint16_t* biten = nullptr;     // [0] bayrak, [1] sayaç, [2..] Biten dizisi
    uint16_t son_biten = 0;
    uint64_t tampon[BOY] = {};              // fiziksel
};

volatile uint8_t* ortak = nullptr;
volatile uint8_t* aygit_ayar = nullptr;
uint8_t mac_[6];
bool kuruldu = false;
Kuyruk alim, gonderim;
Alici alici = nullptr;
Izleyici izleyici = nullptr;
Sayac sayaclar = {};
uint64_t alim_gorevi_kimlik = 0;

template <typename T> T oku(uint32_t ofs) { return virtio::oku<T>(ortak, ofs); }
template <typename T> void yaz(uint32_t ofs, T d) { virtio::yaz<T>(ortak, ofs, d); }

uint64_t sayfa()
{
    const uint64_t f = pmm::ayir();
    if (!f) cokme::panik("virtio_ag: bellek yok");
    auto* p = vmm::fiz<uint8_t>(f);
    for (uint32_t i = 0; i < 4096; i++) p[i] = 0;
    return f;
}

// Kuyruk sayfasını ve iki tampon başına bir sayfayı ayırır, karta tanıtır.
void kuyruk_kur(Kuyruk& k, uint16_t no, uint32_t carpan, volatile uint8_t* bildirim_tabani, uint16_t vektor)
{
    k.no = no;
    yaz<uint16_t>(KUYRUK_SEC, no);
    if (oku<uint16_t>(KUYRUK_BOY) < BOY) cokme::panik("virtio_ag: kuyruk cok kisa");
    yaz<uint16_t>(KUYRUK_BOY, BOY);

    const uint64_t f = sayfa();
    auto* p = vmm::fiz<volatile uint8_t>(f);
    k.tanim = reinterpret_cast<volatile Tanim*>(p);
    k.verilen = reinterpret_cast<volatile uint16_t*>(p + 1024);
    k.biten = reinterpret_cast<volatile uint16_t*>(p + 1536);
    for (uint16_t i = 0; i < BOY; i += 2) {
        const uint64_t t = sayfa();
        k.tampon[i] = t;
        k.tampon[i + 1] = t + TAMPON;
    }

    yaz<uint64_t>(KUYRUK_TANIM, f);
    yaz<uint64_t>(KUYRUK_SURUCU, f + 1024);
    yaz<uint64_t>(KUYRUK_AYGIT, f + 1536);
    yaz<uint16_t>(KUYRUK_MSIX, vektor);
    if (oku<uint16_t>(KUYRUK_MSIX) != vektor) cokme::panik("virtio_ag: MSI-X vektoru alinmadi");
    k.bildirim = reinterpret_cast<volatile uint16_t*>(bildirim_tabani + oku<uint16_t>(KUYRUK_BILDIRIM) * carpan);
    yaz<uint16_t>(KUYRUK_AC, 1);
}

volatile uint64_t kesme_tsc = 0;

void kesme_isleyici(kesme::Cerceve&)
{
    rastgele::olay(cpu::tsc());
    kesme_tsc = cpu::tsc();
    gorev::durt(alim_gorevi_kimlik);
    apic::eoi();
}

uint16_t biten_sayac(const Kuyruk& k) { return k.biten[1]; }

// Biten tamponları dinleyiciye verip yeniden karta sunar. Kesmeyle dürtülür;
// durtme uyku başlamadan gelirse kaçmasın diye denetim ve uyku kesmesiz bölgede.
void alim_gorevi(void*)
{
    for (;;) {
        bool bildir = false;
        while (alim.son_biten != biten_sayac(alim)) {
            const auto* bitenler = reinterpret_cast<const volatile Biten*>(alim.biten + 2);
            const uint32_t kimlik = bitenler[alim.son_biten % BOY].kimlik;
            const uint32_t uzunluk = bitenler[alim.son_biten % BOY].uzunluk;
            if (uzunluk > BASLIK) {
                sayaclar.alinan++;
                sayaclar.alinan_bayt += uzunluk - BASLIK;
                const uint8_t* veri = vmm::fiz<const uint8_t>(alim.tampon[kimlik]) + BASLIK;
                if (Izleyici iz = izleyici) iz(false, veri, uzunluk - BASLIK);
                if (Alici a = alici) a(veri, uzunluk - BASLIK);
            }
            const uint16_t v = alim.verilen[1];
            alim.verilen[2 + v % BOY] = static_cast<uint16_t>(kimlik);
            engel();
            alim.verilen[1] = static_cast<uint16_t>(v + 1);
            alim.son_biten++;
            bildir = true;
        }
        if (bildir) *alim.bildirim = alim.no;

        cpu::KesmesizBolge bolge;
        if (alim.son_biten == biten_sayac(alim)) gorev::uyu(cpu::tsc() + zaman::tsc_hz());
    }
}

const pci::Aygit* karti_bul()
{
    for (uint32_t i = 0; i < pci::adet(); i++) {
        const pci::Aygit& a = pci::aygit(i);
        if (a.satici == SATICI && (a.kimlik == KIMLIK_MODERN || a.kimlik == KIMLIK_GECIS) && a.sinif == 0x02) return &a;
    }
    return nullptr;
}

void mac_yaz(const uint8_t* m)
{
    static constexpr char H[] = "0123456789ABCDEF";
    for (int i = 0; i < 6; i++) {
        if (i) seri::yaz(':');
        seri::yaz(H[m[i] >> 4]);
        seri::yaz(H[m[i] & 15]);
    }
}

} // namespace

bool kur()
{
    const pci::Aygit* kart = karti_bul();
    if (!kart) {
        seri::yaz("Ag karti  : virtio-net yok\n");
        return false;
    }
    pci::efendi_ac(*kart);
    const Yetenekler y = yetenekleri_oku(*kart);
    if (!y.ortak || !y.bildirim || !y.aygit) cokme::panik("virtio_ag: yetenek eksik (virtio 1.0 degil mi?)");
    ortak = y.ortak;
    aygit_ayar = y.aygit;

    kesme::isleyici_kaydet(kesme::VEKTOR_AG, kesme_isleyici);
    if (!msix_kur(*kart, kesme::VEKTOR_AG)) cokme::panik("virtio_ag: MSI-X yok");

    uint64_t kabul = 0;
    if (!ozellik_anlas(ortak, F_SURUM_1 | F_MAC, 0, kabul)) cokme::panik("virtio_ag: F_VERSION_1 ya da F_MAC yok");

    yaz<uint16_t>(MSIX_AYAR, VEKTOR_YOK);
    kuyruk_kur(alim, 0, y.carpan, y.bildirim, 0);
    kuyruk_kur(gonderim, 1, y.carpan, y.bildirim, VEKTOR_YOK);

    for (uint16_t i = 0; i < BOY; i++) {
        alim.tanim[i].adres = alim.tampon[i];
        alim.tanim[i].uzunluk = TAMPON;
        alim.tanim[i].bayrak = T_YAZILIR;
        alim.verilen[2 + i] = i;
    }
    engel();
    alim.verilen[1] = BOY;
    for (int i = 0; i < 6; i++) mac_[i] = aygit_ayar[i];

    yaz<uint8_t>(DURUM, D_TANIDI | D_SURUCU | D_OZELLIK_TAMAM | D_HAZIR);
    *alim.bildirim = alim.no;
    kuruldu = true;

    alim_gorevi_kimlik = gorev::olustur("ag alim", alim_gorevi, nullptr);
    if (!alim_gorevi_kimlik) cokme::panik("virtio_ag: alim gorevi acilamadi");

    seri::yaz("Ag karti  : virtio-net, MAC ");
    mac_yaz(mac_);
    seri::yaz(", kuyruklar ");
    seri::yaz_sayi(BOY);
    seri::yaz(" girdi, MSI-X -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_AG);
    seri::yaz('\n');
    return true;
}

bool var_mi() { return kuruldu; }
const uint8_t* mac() { return mac_; }
void alici_kur(Alici a) { alici = a; }
void izleyici_kur(Izleyici i) { izleyici = i; }

uint64_t son_kesme_tsc() { return kesme_tsc; }

Sayac sayac()
{
    cpu::KesmesizBolge bolge;
    return sayaclar;
}

bool gonder(const void* cerceve, uint32_t uzunluk)
{
    if (!kuruldu) return false;
    cpu::KesmesizBolge bolge;
    const uint16_t v = gonderim.verilen[1];
    if (uzunluk > CERCEVE_AZAMI || static_cast<uint16_t>(v - biten_sayac(gonderim)) >= BOY) {
        sayaclar.dusen++;
        return false;
    }
    const uint16_t i = v % BOY;
    auto* t = vmm::fiz<uint8_t>(gonderim.tampon[i]);
    for (uint32_t n = 0; n < BASLIK; n++) t[n] = 0;
    const auto* kaynak = static_cast<const uint8_t*>(cerceve);
    for (uint32_t n = 0; n < uzunluk; n++) t[BASLIK + n] = kaynak[n];
    gonderim.tanim[i].adres = gonderim.tampon[i];
    gonderim.tanim[i].uzunluk = BASLIK + uzunluk;
    gonderim.tanim[i].bayrak = 0;
    gonderim.verilen[2 + i] = i;
    engel();
    gonderim.verilen[1] = static_cast<uint16_t>(v + 1);
    *gonderim.bildirim = gonderim.no;
    sayaclar.gonderilen++;
    sayaclar.gonderilen_bayt += uzunluk;
    if (izleyici) izleyici(true, kaynak, uzunluk);
    return true;
}

// ---- Öz sınama ------------------------------------------------------------

namespace {

constexpr uint8_t GECIT_IP[4] = {10, 0, 2, 2}, BIZIM_IP[4] = {10, 0, 2, 15};
volatile bool cevap_geldi = false;
uint8_t cevap_mac[6];

// ARP cevabı mı, sorduğumuz adresten mi: Ethernet türü 0x0806, işlem 2.
void arp_dinle(const uint8_t* c, uint32_t n)
{
    if (n < 42 || c[12] != 0x08 || c[13] != 0x06 || c[20] != 0 || c[21] != 2) return;
    for (int i = 0; i < 4; i++)
        if (c[28 + i] != GECIT_IP[i]) return;
    for (int i = 0; i < 6; i++) cevap_mac[i] = c[22 + i];
    cevap_geldi = true;
}

} // namespace

void oz_sinama()
{
    if (!kuruldu) return;
    uint8_t c[42] = {};
    for (int i = 0; i < 6; i++) {
        c[i] = 0xFF;                            // yayın
        c[6 + i] = mac_[i];
        c[22 + i] = mac_[i];
    }
    c[12] = 0x08; c[13] = 0x06;                 // ARP
    c[15] = 1;                                  // donanım: Ethernet
    c[16] = 0x08;                               // protokol: IPv4
    c[18] = 6; c[19] = 4;
    c[21] = 1;                                  // işlem: soru
    for (int i = 0; i < 4; i++) {
        c[28 + i] = BIZIM_IP[i];
        c[38 + i] = GECIT_IP[i];
    }

    alici_kur(arp_dinle);
    const uint64_t basla = zaman::ms();
    const bool gitti = gonder(c, sizeof c);
    while (gitti && !cevap_geldi && zaman::ms() - basla < 500) zaman::bekle_ms(1);
    alici_kur(nullptr);

    seri::yaz("ag oz sinama: ");
    if (!cevap_geldi) {
        seri::yaz("10.0.2.2 ARP sorusuna cevap gelmedi (kablo ya da kullanici agi yok).\n");
        return;
    }
    seri::yaz("10.0.2.2 ARP -> ");
    mac_yaz(cevap_mac);
    seri::yaz(", ");
    seri::yaz_sayi(zaman::ms() - basla);
    seri::yaz(" ms; kesme ve alim gorevi calisiyor.\n");
}

} // namespace virtio_ag

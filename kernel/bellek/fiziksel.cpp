#include "fiziksel.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"

#include <stddef.h>

extern "C" void* memset(void*, int, size_t);

namespace pmm {

namespace {

constexpr uint64_t DORT_GB = 0x100000000;
constexpr uint64_t ILK_MB  = 0x100000;   // SMP başlatma trambolini için ayrılmış

// UEFI bellek türleri (spesifikasyondaki değerler).
enum : uint32_t {
    EFI_LOADER_CODE         = 1,
    EFI_LOADER_DATA         = 2,
    EFI_BOOT_SERVICES_CODE  = 3,
    EFI_BOOT_SERVICES_DATA  = 4,
    EFI_CONVENTIONAL        = 7,
    EFI_ACPI_RECLAIM        = 9,
};

// İki bitmap, sayfa başına birer bit:
//   dolu: 1 = ayrılmış ya da hiç dağıtılamaz
//   ram : 1 = bu sayfa ayırıcının yönettiği RAM (birak() bunu denetler)
uint64_t* dolu = nullptr;
uint64_t* ram = nullptr;
uint64_t sayfa_sayisi = 0;      // bitmap'lerin kapsadığı sayfa (0'dan en yüksek RAM'e)
uint64_t sozcuk_sayisi = 0;
uint64_t bos = 0;
uint64_t yonetilen = 0;
uint64_t ipucu = 0;             // bir sonraki aramaya başlanacak sözcük

bool bit(const uint64_t* harita, uint64_t s) { return (harita[s / 64] >> (s % 64)) & 1; }
void bit_ac(uint64_t* harita, uint64_t s) { harita[s / 64] |= 1ULL << (s % 64); }
void bit_kapa(uint64_t* harita, uint64_t s) { harita[s / 64] &= ~(1ULL << (s % 64)); }

template <typename F>
void kayitlari_gez(const BootInfo& bi, F islev)
{
    const auto* bayt = reinterpret_cast<const uint8_t*>(bi.bellek_haritasi);
    for (uint64_t ofs = 0; ofs < bi.harita_boyutu; ofs += bi.kayit_boyutu)
        islev(*reinterpret_cast<const BootBellekKaydi*>(bayt + ofs));
}

// Kaydın ayırıcıya girebilecek kısmı: [1 MiB, 4 GiB) ile kesişimi.
bool kirp(const BootBellekKaydi& k, uint64_t& bas, uint64_t& son)
{
    bas = k.fiziksel < ILK_MB ? ILK_MB : k.fiziksel;
    uint64_t gercek_son = k.fiziksel + k.sayfa_sayisi * SAYFA;
    son = gercek_son > DORT_GB ? DORT_GB : gercek_son;
    return bas < son;
}

void mb_yaz(uint64_t sayfa)
{
    seri::yaz_sayi(sayfa * SAYFA / (1024 * 1024));
    seri::yaz(" MB");
}

// Şu an kullanılan sayfa tablosu ağacının bütün tablo sayfalarını (yapraklar
// hariç) toplar. Yükleyicinin kurduğu ağaç ~10 sayfa; sınır bol tutuldu.
constexpr int AZAMI_TABLO = 64;
constexpr uint64_t VAR = 0x1, BUYUK = 0x80, ADRES = 0x000FFFFFFFFFF000;

int tablolari_topla(uint64_t* cikti)
{
    int n = 0;
    auto ekle = [&](uint64_t adres) {
        if (n == AZAMI_TABLO) cokme::panik("pmm: sayfa tablosu agaci beklenenden buyuk");
        cikti[n++] = adres;
    };
    auto alt = [](uint64_t girdi) { return reinterpret_cast<const uint64_t*>(girdi & ADRES); };

    const uint64_t kok = cpu::cr3() & ADRES;
    ekle(kok);
    const uint64_t* pml4 = reinterpret_cast<const uint64_t*>(kok);
    for (int i = 0; i < 512; i++) {
        if (!(pml4[i] & VAR)) continue;
        ekle(pml4[i] & ADRES);
        const uint64_t* pdpt = alt(pml4[i]);
        for (int j = 0; j < 512; j++) {
            if (!(pdpt[j] & VAR) || (pdpt[j] & BUYUK)) continue;
            ekle(pdpt[j] & ADRES);
            const uint64_t* pd = alt(pdpt[j]);
            for (int k = 0; k < 512; k++)
                if ((pd[k] & VAR) && !(pd[k] & BUYUK)) ekle(pd[k] & ADRES);
        }
    }
    return n;
}

} // namespace

bool kullanilabilir_mi(uint32_t efi_tipi)
{
    // TODO(sen): ExitBootServices'tan sonra, GDT/IDT de artık bizimken
    // hangi türler ayırıcıya verilebilir? Bkz. oz_sinama: yanlış bir karar
    // açılışta "korunan bolge" paniğiyle yakalanır.
    return efi_tipi == EFI_CONVENTIONAL;
}

void kur(const BootInfo& bi)
{
    // 1. Bitmap'in boyu: kullanılabilir en yüksek adrese kadar.
    uint64_t en_yuksek = 0, ustte_kalan = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        if (!kullanilabilir_mi(k.tip)) return;
        uint64_t bas, son;
        if (kirp(k, bas, son) && son > en_yuksek) en_yuksek = son;
        uint64_t gercek_son = k.fiziksel + k.sayfa_sayisi * SAYFA;
        if (gercek_son > DORT_GB)
            ustte_kalan += (gercek_son - (k.fiziksel > DORT_GB ? k.fiziksel : DORT_GB)) / SAYFA;
    });
    if (en_yuksek == 0) cokme::panik("pmm: kullanilabilir bellek yok");

    sayfa_sayisi = en_yuksek / SAYFA;
    sozcuk_sayisi = (sayfa_sayisi + 63) / 64;
    const uint64_t bitmap_bayt = sozcuk_sayisi * 8;
    const uint64_t gereken_sayfa = (2 * bitmap_bayt + SAYFA - 1) / SAYFA;

    // 2. Bitmap'leri koyacak yer: yeterince büyük ilk kullanılabilir bölge.
    uint64_t yer = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t bas, son;
        if (yer || !kullanilabilir_mi(k.tip) || !kirp(k, bas, son)) return;
        if ((son - bas) / SAYFA >= gereken_sayfa) yer = bas;
    });
    if (!yer) cokme::panik("pmm: bitmap icin yer yok");

    dolu = reinterpret_cast<uint64_t*>(yer);    // 0–4 GiB kimlik eşlemeli
    ram = dolu + sozcuk_sayisi;

    // 3. Varsayılan: her şey dolu, hiçbir şey RAM değil. Sonra yalnızca
    //    politikanın onayladığı sayfaları aç. Ters yön (her şeyi boş say,
    //    tehlikelileri kapat) bir türü unutunca sessizce bellek bozar.
    memset(dolu, 0xFF, bitmap_bayt);
    memset(ram, 0x00, bitmap_bayt);

    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t bas, son;
        if (!kullanilabilir_mi(k.tip) || !kirp(k, bas, son)) return;
        for (uint64_t a = bas; a < son; a += SAYFA) {
            bit_kapa(dolu, a / SAYFA);
            bit_ac(ram, a / SAYFA);
            bos++;
        }
    });

    // 4. Bitmap'lerin kendi sayfaları RAM ama kalıcı olarak dolu.
    for (uint64_t i = 0; i < gereken_sayfa; i++) {
        bit_ac(dolu, yer / SAYFA + i);
        bos--;
    }
    yonetilen = bos;

    seri::yaz("Fiziksel bellek: ");
    mb_yaz(bos);
    seri::yaz(" bos (bitmap ");
    seri::yaz_sayi(2 * bitmap_bayt / 1024);
    seri::yaz(" KB @ ");
    seri::yaz_hex(yer);
    seri::yaz(")\n");
    if (ustte_kalan) {
        seri::yaz("  4 GiB ustu simdilik yok sayildi: ");
        mb_yaz(ustte_kalan);
        seri::yaz("\n");
    }
}

uint64_t ayir()
{
    for (uint64_t i = 0; i < sozcuk_sayisi; i++) {
        uint64_t s = (ipucu + i) % sozcuk_sayisi;
        if (dolu[s] == ~0ULL) continue;
        // En düşük sıfır biti: tersindeki en düşük 1 biti.
        uint64_t sayfa = s * 64 + static_cast<uint64_t>(__builtin_ctzll(~dolu[s]));
        if (sayfa >= sayfa_sayisi) continue;    // son sözcüğün dolgu bitleri
        bit_ac(dolu, sayfa);
        bos--;
        ipucu = s;
        return sayfa * SAYFA;
    }
    return 0;
}

void birak(uint64_t fiziksel)
{
    if (fiziksel % SAYFA) cokme::panik("pmm: hizasiz adres birakildi");
    uint64_t sayfa = fiziksel / SAYFA;
    if (sayfa >= sayfa_sayisi || !bit(ram, sayfa)) cokme::panik("pmm: RAM olmayan sayfa birakildi");
    if (!bit(dolu, sayfa)) cokme::panik("pmm: cift birakma");
    bit_kapa(dolu, sayfa);
    bos++;
    if (sayfa / 64 < ipucu) ipucu = sayfa / 64;
}

uint64_t bos_sayfa() { return bos; }
uint64_t yonetilen_sayfa() { return yonetilen; }

void oz_sinama(const BootInfo& bi)
{
    struct Bolge { uint64_t bas, son; const char* ad; };
    const uint64_t bi_adres = reinterpret_cast<uint64_t>(&bi);
    const Bolge korunan[] = {
        {bi.cekirdek_fiziksel, bi.cekirdek_fiziksel + bi.cekirdek_boyut, "cekirdek imaji"},
        {bi_adres & ~(SAYFA - 1), (bi_adres & ~(SAYFA - 1)) + SAYFA, "BootInfo"},
        {bi.bellek_haritasi, bi.bellek_haritasi + bi.harita_boyutu, "bellek haritasi"},
        {bi.ekran.taban, bi.ekran.taban + bi.ekran.boyut, "framebuffer"},
    };
    uint64_t tablolar[AZAMI_TABLO];
    const int tablo_sayisi = tablolari_topla(tablolar);

    auto korunan_mi = [&](uint64_t a) -> const char* {
        for (const Bolge& b : korunan)
            if (a >= b.bas && a < b.son) return b.ad;
        for (int i = 0; i < tablo_sayisi; i++)
            if (a == tablolar[i]) return "sayfa tablosu";
        return nullptr;
    };

    // Ayrılan sayfaları, sayfaların kendisinde tutulan bir bağlı listeyle
    // izliyoruz: ek bellek gerekmez. Yazmadan ÖNCE korunan bölge denetimi
    // yapılır, yoksa yanlış politika çekirdeğin kendi kodunu ezerdi.
    const uint64_t baslangic = bos;
    uint64_t liste = 0, adet = 0;
    for (uint64_t a = ayir(); a; a = ayir()) {
        if (const char* ad = korunan_mi(a)) {
            seri::yaz("pmm: ");
            seri::yaz_hex(a);
            seri::yaz(" -> ");
            seri::yaz(ad);
            seri::yaz("\n");
            cokme::panik("pmm oz sinama: korunan bolge dagitildi (kullanilabilir_mi yanlis)");
        }
        *reinterpret_cast<uint64_t*>(a) = liste;
        liste = a;
        adet++;
    }
    if (adet != baslangic || bos != 0) cokme::panik("pmm oz sinama: sayac uyusmuyor");

    while (liste) {
        uint64_t sonraki = *reinterpret_cast<uint64_t*>(liste);
        birak(liste);
        liste = sonraki;
    }
    if (bos != baslangic) cokme::panik("pmm oz sinama: geri birakma eksik");

    seri::yaz("pmm oz sinama: ");
    seri::yaz_sayi(adet);
    seri::yaz(" sayfa ayrildi ve geri birakildi; ");
    seri::yaz_sayi(static_cast<uint64_t>(tablo_sayisi));
    seri::yaz(" sayfa tablosu dahil korunan bolgeler saglam.\n");
}

} // namespace pmm

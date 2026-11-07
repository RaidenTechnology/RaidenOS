#include "fiziksel.hpp"
#include "sanal.hpp"
#include "../arch/x86_64/cpu.hpp"
#include "../arch/x86_64/kilit.hpp"
#include "../cokme.hpp"
#include "../surucu/seri.hpp"

#include <stddef.h>

extern "C" void* memset(void*, int, size_t);

namespace pmm {

namespace {

// Bu yapının döndürmeli kilidi: çekirdekler arası (kilit.hpp). Sıra: obek/yigin → vmm → pmm.
kilit::Kilit kilidi{"pmm"};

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
// Bitmap'in yalnızca FİZİKSEL adresi saklanır; sanal adres her erişimde
// vmm::fiz() ile çıkar, böylece sayfa tablosu değişiminden etkilenmez.
uint64_t bitmap_fiz = 0;
uint64_t sayfa_sayisi = 0;      // bitmap'lerin kapsadığı sayfa (0'dan en yüksek RAM'e)
uint64_t sozcuk_sayisi = 0;
uint64_t bos = 0;
uint64_t yonetilen = 0;
uint64_t ipucu = 0;             // bir sonraki aramaya başlanacak sözcük

uint64_t* dolu() { return vmm::fiz<uint64_t>(bitmap_fiz); }
uint64_t* ram() { return dolu() + sozcuk_sayisi; }

bool bit(const uint64_t* harita, uint64_t s) { return (harita[s / 64] >> (s % 64)) & 1; }
void bit_ac(uint64_t* harita, uint64_t s) { harita[s / 64] |= 1ULL << (s % 64); }
void bit_kapa(uint64_t* harita, uint64_t s) { harita[s / 64] &= ~(1ULL << (s % 64)); }

template <typename F>
void kayitlari_gez(const BootInfo& bi, F islev)
{
    const auto* bayt = vmm::fiz<const uint8_t>(bi.bellek_haritasi);
    for (uint64_t ofs = 0; ofs < bi.harita_boyutu; ofs += bi.kayit_boyutu)
        islev(*reinterpret_cast<const BootBellekKaydi*>(bayt + ofs));
}

// Kaydın [alt, ust) penceresiyle kesişimi. İlk 1 MiB hiçbir pencereye girmez.
bool kirp(const BootBellekKaydi& k, uint64_t alt, uint64_t ust, uint64_t& bas, uint64_t& son)
{
    if (alt < ILK_MB) alt = ILK_MB;
    bas = k.fiziksel < alt ? alt : k.fiziksel;
    const uint64_t gercek_son = k.fiziksel + k.sayfa_sayisi * SAYFA;
    son = gercek_son > ust ? ust : gercek_son;
    return bas < son;
}

// Politikanın onayladığı kayıtların [alt, ust) içindeki sayfalarını boş say.
uint64_t pencereyi_ac(const BootInfo& bi, uint64_t alt, uint64_t ust)
{
    uint64_t eklenen = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t bas, son;
        if (!kullanilabilir_mi(k.tip) || !kirp(k, alt, ust, bas, son)) return;
        for (uint64_t a = bas; a < son; a += SAYFA) {
            bit_kapa(dolu(), a / SAYFA);
            bit_ac(ram(), a / SAYFA);
            eklenen++;
        }
    });
    bos += eklenen;
    yonetilen += eklenen;
    return eklenen;
}

void mb_yaz(uint64_t sayfa)
{
    seri::yaz_sayi(sayfa * SAYFA / (1024 * 1024));
    seri::yaz(" MB");
}

// Şu an kullanılan sayfa tablosu ağacının bütün tablo sayfalarını (yapraklar
// hariç) toplar. Çekirdeğin ağacı 256 PDPT (üst yarı önceden açık, sanal.hpp)
// artı birkaç düzine sayfa; sınır bol tutuldu.
constexpr int AZAMI_TABLO = 1024;
constexpr uint64_t VAR = 0x1, BUYUK = 0x80, ADRES = 0x000FFFFFFFFFF000;

int tablolari_topla(uint64_t* cikti)
{
    int n = 0;
    auto ekle = [&](uint64_t adres) {
        if (n == AZAMI_TABLO) cokme::panik("pmm: sayfa tablosu agaci beklenenden buyuk");
        cikti[n++] = adres;
    };
    auto alt = [](uint64_t girdi) { return vmm::fiz<const uint64_t>(girdi & ADRES); };

    const uint64_t kok = cpu::cr3() & ADRES;
    ekle(kok);
    const uint64_t* pml4 = vmm::fiz<const uint64_t>(kok);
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
    switch (efi_tipi) {
    case EFI_CONVENTIONAL:
    case EFI_BOOT_SERVICES_CODE:
    case EFI_BOOT_SERVICES_DATA:
        return true;
    default:
        // LOADER_*: çekirdek imajı ve bellek haritası hâlâ içinde.
        // ACPI_RECLAIM: MADT okunduktan sonra ayrıca eklenecek.
        return false;
    }
}

void kur(const BootInfo& bi)
{
    // 1. Bitmap'in boyu: kullanılabilir en yüksek adrese kadar (4 GiB üstü dahil).
    uint64_t en_yuksek = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t bas, son;
        if (kullanilabilir_mi(k.tip) && kirp(k, 0, ~0ULL, bas, son) && son > en_yuksek) en_yuksek = son;
    });
    if (en_yuksek == 0) cokme::panik("pmm: kullanilabilir bellek yok");

    sayfa_sayisi = en_yuksek / SAYFA;
    sozcuk_sayisi = (sayfa_sayisi + 63) / 64;
    const uint64_t bitmap_bayt = sozcuk_sayisi * 8;
    const uint64_t gereken_sayfa = (2 * bitmap_bayt + SAYFA - 1) / SAYFA;

    // 2. Bitmap'leri koyacak yer: 4 GiB altında yeterince büyük ilk bölge.
    //    Henüz yükleyicinin tablolarındayız; yalnızca orası kimlik eşlemeli.
    uint64_t yer = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        uint64_t bas, son;
        if (yer || !kullanilabilir_mi(k.tip) || !kirp(k, 0, DORT_GB, bas, son)) return;
        if ((son - bas) / SAYFA >= gereken_sayfa) yer = bas;
    });
    if (!yer) cokme::panik("pmm: bitmap icin yer yok");
    bitmap_fiz = yer;

    // 3. Varsayılan: her şey dolu, hiçbir şey RAM değil. Sonra yalnızca
    //    politikanın onayladığı sayfaları aç. Ters yön (her şeyi boş say,
    //    tehlikelileri kapat) bir türü unutunca sessizce bellek bozar.
    //    4 GiB üstü, HHDM kurulunca ust_bellegi_ekle() ile açılır.
    memset(dolu(), 0xFF, bitmap_bayt);
    memset(ram(), 0x00, bitmap_bayt);
    pencereyi_ac(bi, 0, DORT_GB);

    // 4. Bitmap'lerin kendi sayfaları RAM ama kalıcı olarak dolu.
    for (uint64_t i = 0; i < gereken_sayfa; i++) bit_ac(dolu(), yer / SAYFA + i);
    bos -= gereken_sayfa;
    yonetilen -= gereken_sayfa;

    seri::yaz("Fiziksel bellek: ");
    mb_yaz(bos);
    seri::yaz(" bos (bitmap ");
    seri::yaz_sayi(2 * bitmap_bayt / 1024);
    seri::yaz(" KB @ ");
    seri::yaz_hex(yer);
    seri::yaz(")\n");
}

void ust_bellegi_ekle(const BootInfo& bi)
{
    if (!vmm::kayma) cokme::panik("pmm: 4 GiB ustu HHDM kurulmadan eklenemez");
    const uint64_t eklenen = pencereyi_ac(bi, DORT_GB, ~0ULL);
    if (!eklenen) return;
    seri::yaz("Fiziksel bellek: 4 GiB ustunden ");
    mb_yaz(eklenen);
    seri::yaz(" eklendi, toplam ");
    mb_yaz(bos);
    seri::yaz(" bos\n");
}

uint64_t ayir()
{
    kilit::KilitliBolge bolge(kilidi);
    uint64_t* d = dolu();
    for (uint64_t i = 0; i < sozcuk_sayisi; i++) {
        uint64_t s = (ipucu + i) % sozcuk_sayisi;
        if (d[s] == ~0ULL) continue;
        // En düşük sıfır biti: tersindeki en düşük 1 biti.
        uint64_t sayfa = s * 64 + static_cast<uint64_t>(__builtin_ctzll(~d[s]));
        if (sayfa >= sayfa_sayisi) continue;    // son sözcüğün dolgu bitleri
        bit_ac(d, sayfa);
        bos--;
        ipucu = s;
        return sayfa * SAYFA;
    }
    return 0;
}

void birak(uint64_t fiziksel)
{
    kilit::KilitliBolge bolge(kilidi);
    if (fiziksel % SAYFA) cokme::panik("pmm: hizasiz adres birakildi");
    uint64_t sayfa = fiziksel / SAYFA;
    if (sayfa >= sayfa_sayisi || !bit(ram(), sayfa)) cokme::panik("pmm: RAM olmayan sayfa birakildi");
    if (!bit(dolu(), sayfa)) cokme::panik("pmm: cift birakma");
    bit_kapa(dolu(), sayfa);
    bos++;
    if (sayfa / 64 < ipucu) ipucu = sayfa / 64;
}

uint64_t bos_sayfa() { return bos; }
uint64_t yonetilen_sayfa() { return yonetilen; }

void oz_sinama(const BootInfo& bi)
{
    // BootInfo listede yok: çekirdek onu açılışta kendi .bss'ine kopyalıyor.
    struct Bolge { uint64_t bas, son; const char* ad; };
    const Bolge korunan[] = {
        {bi.cekirdek_fiziksel, bi.cekirdek_fiziksel + bi.cekirdek_boyut, "cekirdek imaji"},
        {bi.bellek_haritasi, bi.bellek_haritasi + bi.harita_boyutu, "bellek haritasi"},
        {bi.ekran.taban, bi.ekran.taban + bi.ekran.boyut, "framebuffer"},
    };
    uint64_t tablolar[AZAMI_TABLO];
    const int tablo_sayisi = tablolari_topla(tablolar);
    if (static_cast<uint64_t>(tablo_sayisi) != vmm::tablo_sayisi())
        cokme::panik("pmm oz sinama: sayfa tablosu agaci vmm'nin kurduguyla uyusmuyor");

    // ACPI tabloları (MADT: I/O APIC'ler, işlemciler) henüz okunmadı. Bölgeleri
    // ayırıcıya verilmişse aşağıdaki yazmalar onları sessizce ezer; hata çok
    // sonra, I/O APIC kurulurken anlamsız bir çökme olarak çıkardı.
    constexpr int AZAMI_ACPI = 16;
    Bolge acpi[AZAMI_ACPI];
    int acpi_sayisi = 0;
    kayitlari_gez(bi, [&](const BootBellekKaydi& k) {
        if (k.tip != EFI_ACPI_RECLAIM) return;
        if (acpi_sayisi == AZAMI_ACPI) cokme::panik("pmm oz sinama: beklenenden cok ACPI bolgesi");
        acpi[acpi_sayisi++] = {k.fiziksel, k.fiziksel + k.sayfa_sayisi * SAYFA, "ACPI tablolari"};
    });
    const uint64_t rsdp_sayfasi = bi.acpi_rsdp & ~(SAYFA - 1);

    auto korunan_mi = [&](uint64_t a) -> const char* {
        for (const Bolge& b : korunan)
            if (a >= b.bas && a < b.son) return b.ad;
        for (int i = 0; i < acpi_sayisi; i++)
            if (a >= acpi[i].bas && a < acpi[i].son) return acpi[i].ad;
        if (bi.acpi_rsdp && a == rsdp_sayfasi) return "ACPI RSDP";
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
        *vmm::fiz<uint64_t>(a) = liste;
        liste = a;
        adet++;
    }
    if (adet != baslangic || bos != 0) cokme::panik("pmm oz sinama: sayac uyusmuyor");

    while (liste) {
        uint64_t sonraki = *vmm::fiz<uint64_t>(liste);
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

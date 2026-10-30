// RaidenOS çekirdeği — giriş noktası.
//
// Buraya gelindiğinde UEFI artık yok (ExitBootServices çağrıldı): makinenin
// tek sahibi biziz. Faz 1 bu dosyadan büyüyecek.

#include <stdint.h>

#include "../boot/bootinfo.h"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/gdt.hpp"
#include "arch/x86_64/io.hpp"
#include "arch/x86_64/kesme.hpp"
#include "bellek/fiziksel.hpp"
#include "bellek/obek.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

namespace {

// UEFI bellek türleri; değerler spesifikasyondan.
enum : uint32_t {
    EFI_LOADER_CODE         = 1,
    EFI_LOADER_DATA         = 2,
    EFI_BOOT_SERVICES_CODE  = 3,
    EFI_BOOT_SERVICES_DATA  = 4,
    EFI_CONVENTIONAL        = 7,
    EFI_ACPI_RECLAIM        = 9,
};

void satir(const char* etiket, uint64_t sayfa)
{
    seri::yaz(etiket);
    uint64_t kb = sayfa * 4;
    if (kb < 1024) {                // küçük bölgeler "0 MB" diye kaybolmasın
        seri::yaz_sayi(kb);
        seri::yaz(" KB\n");
    } else {
        seri::yaz_sayi(kb / 1024);
        seri::yaz(" MB\n");
    }
}

// ExitBootServices sonrası bellek haritasının dökümü. Hangi türün
// "kullanılabilir RAM" sayılacağı kararı fiziksel bellek ayırıcıda verilecek;
// burada yalnızca neyin ne kadar olduğunu gösteriyoruz.
void bellek_dokumu(const BootInfo* bi)
{
    uint64_t bos = 0, boot = 0, yukleyici = 0, acpi = 0, diger = 0;
    const auto* bayt = vmm::fiz<const uint8_t>(bi->bellek_haritasi);
    for (uint64_t ofs = 0; ofs < bi->harita_boyutu; ofs += bi->kayit_boyutu) {
        const auto* k = reinterpret_cast<const BootBellekKaydi*>(bayt + ofs);
        switch (k->tip) {
        case EFI_CONVENTIONAL:       bos += k->sayfa_sayisi; break;
        case EFI_BOOT_SERVICES_CODE:
        case EFI_BOOT_SERVICES_DATA: boot += k->sayfa_sayisi; break;
        case EFI_LOADER_CODE:
        case EFI_LOADER_DATA:        yukleyici += k->sayfa_sayisi; break;
        case EFI_ACPI_RECLAIM:       acpi += k->sayfa_sayisi; break;
        default:                     diger += k->sayfa_sayisi; break;
        }
    }

    seri::yaz("Bellek haritasi (");
    seri::yaz_sayi(bi->harita_boyutu / bi->kayit_boyutu);
    seri::yaz(" kayit):\n");
    satir("  bos (conventional)      : ", bos);
    satir("  boot services (serbest) : ", boot);
    satir("  yukleyici + cekirdek    : ", yukleyici);
    satir("  ACPI geri kazanilabilir : ", acpi);
    satir("  diger (MMIO, rezerve..) : ", diger);
}

uint32_t renk(const BootFramebuffer& e, uint8_t r, uint8_t g, uint8_t b)
{
    if (e.bicim == PIKSEL_RGBX) return r | g << 8 | b << 16;
    return b | g << 8 | r << 16;
}

// Ekranı devraldığımızın kanıtı: firmware'in yazılarını sil, koyu zemin
// üstüne üstte bir şerit çiz. Yazı tipi Faz 1'de gelecek.
void ekrani_devral(const BootFramebuffer& e)
{
    auto* fb = vmm::fiz<volatile uint32_t>(e.taban);
    const uint32_t zemin = renk(e, 10, 10, 18);
    for (uint32_t y = 0; y < e.yukseklik; y++)
        for (uint32_t x = 0; x < e.genislik; x++)
            fb[y * e.satir_piksel + x] = zemin;

    for (uint32_t y = 0; y < 6; y++) {
        for (uint32_t x = 0; x < e.genislik; x++) {
            uint32_t t = x * 255 / e.genislik;
            fb[y * e.satir_piksel + x] =
                renk(e, static_cast<uint8_t>(123 - t * 123 / 255), static_cast<uint8_t>(47 + t * 182 / 255), 255);
        }
    }
}

// Global nesnelerin kurucuları. Freestanding ortamda bunları kimse bizim
// yerimize çağırmaz.
extern "C" void (*__init_array_basi[])();
extern "C" void (*__init_array_sonu[])();

void kuruculari_cagir()
{
    for (auto* f = __init_array_basi; f != __init_array_sonu; f++) (*f)();
}

#if defined(RAIDEN_TEST_YIGIN) || defined(RAIDEN_TEST_ISYIGINI)
// Sonsuz özyineleme. Çerçeve ~32 bayt: derleyici yalnızca [0]'ı kullanılan
// diziyi küçültüyor (16 KiB'lık yığın ~510 çerçevede taşıyor). Yığın koruma sayfasına çarpınca
// CPU #PF çerçevesini de itemez, #DF olur ve IST1 yığınında raporlanır.
[[gnu::noinline]] uint64_t yigini_tasir(uint64_t derinlik)
{
    volatile uint8_t tampon[1024];
    tampon[0] = static_cast<uint8_t>(derinlik);
    if (derinlik == ~0ULL) return 0;    // hiç doğru olmaz; -Winfinite-recursion için
    return yigini_tasir(derinlik + 1) + tampon[0];
}
#endif

// Çökme yolunu sınamak için: ./tools/boot-testi.ps1 -Test <ad> (adlar build.ps1'de)
// Ayrı ve satır içine alınmayan bir işlev, yığın izinde bir çerçeve daha görünsün diye.
[[gnu::noinline]] void test_cokmesi([[maybe_unused]] const BootInfo* bi)
{
#if defined(RAIDEN_TEST_SAYFA)
    // 4 GiB üstü eşlenmemiş: sayfa hatası, yazma, çekirdek.
    *reinterpret_cast<volatile uint64_t*>(0x0000123400000000) = 0x52;
#elif defined(RAIDEN_TEST_UD)
    __asm__ volatile("ud2");
#elif defined(RAIDEN_TEST_BOLME)
    __asm__ volatile("xorl %%ecx, %%ecx; divl %%ecx" ::: "eax", "ecx", "edx");
#elif defined(RAIDEN_TEST_CIFT)
    // Yığını eşlenmemiş bir adrese al ve istisna üret: CPU #BP çerçevesini
    // itemez → #PF; onu da itemez → #DF. Ancak IST1 yığını sayesinde raporlanır.
    __asm__ volatile("movabsq $0x0000123400000000, %%rsp; int3" ::: "memory");
#elif defined(RAIDEN_TEST_PANIK)
    cokme::panik("kasitli panik testi");
#elif defined(RAIDEN_TEST_CIFTBIRAK)
    uint64_t sayfa = pmm::ayir();
    pmm::birak(sayfa);
    pmm::birak(sayfa);          // → panik: cift birakma
#elif defined(RAIDEN_TEST_RAMDISI)
    pmm::birak(bi->ekran.taban); // → panik: RAM olmayan sayfa
#elif defined(RAIDEN_TEST_NULL)
    // Yükleyicinin tablolarında 0 adresi kimlik eşlemeliydi ve bu okuma
    // sessizce "çalışırdı". Artık sayfa hatası. (C++'ta *nullptr tanımsız
    // davranış; derleyici ud2'ye çevirmesin diye asm.)
    uint64_t deger;
    __asm__ volatile("movq 0x10, %0" : "=r"(deger));
#elif defined(RAIDEN_TEST_YAZKOD)
    // .text salt okunur: CR0.WP sayesinde halka 0 bile yazamaz.
    *reinterpret_cast<volatile uint8_t*>(&test_cokmesi) = 0xC3;
#elif defined(RAIDEN_TEST_NX)
    // .data çalıştırılamaz: içinde "ret" komutu olsa bile oraya atlanamaz.
    static uint8_t kod[] = {0xC3};
    reinterpret_cast<void (*)()>(reinterpret_cast<uintptr_t>(kod))();
#elif defined(RAIDEN_TEST_YIGIN)
    yigini_tasir(0);
#elif defined(RAIDEN_TEST_ISYIGINI)
    // Bir iş parçacığı yığınına geçip taşır. rbp korunur: yığın izi taşan
    // yığındaki çerçevelerden açılış yığınındaki test_cokmesi'ne uzanmalı.
    const yigin::Yigin y = yigin::ayir();
    __asm__ volatile("movq %0, %%rsp\n\t"
                     "xorl %%edi, %%edi\n\t"
                     "call *%1"
                     :: "r"(y.ust), "r"(yigini_tasir) : "memory");
    __builtin_unreachable();
#elif defined(RAIDEN_TEST_OBEKCIFT)
    void* a = obek::ayir(64);
    void* b = obek::ayir(64);   // dilim boşalıp geri verilmesin diye ikinci nesne
    obek::birak(a);
    obek::birak(a);             // → panik: cift birakma
    obek::birak(b);
#elif defined(RAIDEN_TEST_OBEKUAF)
    auto* a = static_cast<volatile uint8_t*>(obek::ayir(64));
    void* b = obek::ayir(64);
    obek::birak(const_cast<uint8_t*>(a));
    a[40] = 0x41;               // bırakılmış nesneye yazma
    obek::ayir(64);             // aynı nesne geri verilirken zehir bozuk → panik
    obek::birak(b);
#elif defined(RAIDEN_TEST_OBEKTASMA)
    // Büyük nesnenin arkasında eşlenmemiş boşluk var: taşma sayfa hatası.
    auto* a = static_cast<volatile uint8_t*>(obek::ayir(8000));
    for (uint32_t i = 0; i < 64 * 1024; i++) a[i] = 0x41;
#elif defined(RAIDEN_TEST_KESMEPANIK)
    zaman::bekle_ms(2000);      // 200. tikte zaman.cpp'deki işleyici panik eder
#elif defined(RAIDEN_TEST_KESMEYOK)
    __asm__ volatile("int $0x99");  // işleyicisi olmayan vektör: sessizce yutulmamalı
#endif
}

// Sağ üst köşede küçük bir kare: yanıyorsa camgöbeği, sönükse zemin rengi.
void kalp_atisi(const BootFramebuffer& e, bool yanik)
{
    auto* fb = vmm::fiz<volatile uint32_t>(e.taban);
    const uint32_t r = yanik ? renk(e, 47, 229, 255) : renk(e, 10, 10, 18);
    for (uint32_t y = 16; y < 32; y++)
        for (uint32_t x = e.genislik - 32; x < e.genislik - 16; x++)
            fb[y * e.satir_piksel + x] = r;
}

// Yükleyicinin verdiği BootInfo kimlik eşlemeli bir adreste; vmm::kur() o
// eşlemeyi kaldırınca işaretçi geçersizleşir. Değerleri buraya kopyalıyoruz.
BootInfo bilgi;

} // namespace

extern "C" [[noreturn]] void cekirdek_main(const BootInfo* yukleyici_bilgisi)
{
    seri::baslat();
    kuruculari_cagir();

    seri::yaz("\n=== RaidenOS cekirdegi ayakta ===\n");

    if (yukleyici_bilgisi->imza != BOOTINFO_IMZA || yukleyici_bilgisi->surum != BOOTINFO_SURUM) {
        seri::yaz("[HATA] BootInfo imzasi/surumu uyusmuyor\n");
        io::durdur();
    }
    bilgi = *yukleyici_bilgisi;
    const BootInfo* bi = &bilgi;

    // Firmware'in GDT'si ve IDT'si BootServices belleğinde; o bellek geri
    // kazanılmadan önce kendi tablolarımıza geçiyoruz.
    cokme::ekran_ayarla(bi->ekran);
    gdt::kur();
    kesme::kur();
    seri::yaz("GDT, TSS ve IDT kuruldu; istisnalar yakalaniyor.\n");

    seri::yaz("Cekirdek  : ");
    seri::yaz_hex(bi->cekirdek_sanal);
    seri::yaz(" -> fiziksel ");
    seri::yaz_hex(bi->cekirdek_fiziksel);
    seri::yaz(" (");
    seri::yaz_sayi(bi->cekirdek_boyut / 1024);
    seri::yaz(" KB)\n");

    seri::yaz("Ekran     : ");
    seri::yaz_sayi(bi->ekran.genislik);
    seri::yaz("x");
    seri::yaz_sayi(bi->ekran.yukseklik);
    seri::yaz(" @ ");
    seri::yaz_hex(bi->ekran.taban);
    seri::yaz("\n");

    seri::yaz("ACPI RSDP : ");
    seri::yaz_hex(bi->acpi_rsdp);
    seri::yaz("\n");

    bellek_dokumu(bi);
    pmm::kur(*bi);
    vmm::kur(*bi);
    pmm::ust_bellegi_ekle(*bi);
    pmm::oz_sinama(*bi);
    obek::oz_sinama();
    yigin::oz_sinama();

    apic::kur();
    zaman::kur();
    kesme::ac();
    zaman::oz_sinama();

    ekrani_devral(bi->ekran);
    test_cokmesi(bi);

    seri::yaz("Cekirdek bekliyor.\n");
    // Boşta: işlemci tikler arasında hlt ile uyur; ekranın sağ üstündeki
    // kare yarım saniyede bir yanıp sönerek zamanlayıcının çalıştığını gösterir.
    for (bool yanik = true;; yanik = !yanik) {
        kalp_atisi(bi->ekran, yanik);
        zaman::bekle_ms(500);
    }
}

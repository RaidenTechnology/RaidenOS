// RaidenOS çekirdeği — giriş noktası.
//
// Buraya gelindiğinde UEFI artık yok (ExitBootServices çağrıldı): makinenin
// tek sahibi biziz. Faz 1 bu dosyadan büyüyecek.

#include <stdint.h>

#include "../boot/bootinfo.h"
#include "acpi.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/ioapic.hpp"
#include "arch/x86_64/gdt.hpp"
#include "arch/x86_64/io.hpp"
#include "arch/x86_64/kesme.hpp"
#include "bellek/fiziksel.hpp"
#include "bellek/obek.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "gorev.hpp"
#include "surucu/klavye.hpp"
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
    zaman::kesmede_panik_kur(); // 50 tik sonra zaman.cpp'deki işleyici panik eder
    zaman::bekle_ms(2000);
#elif defined(RAIDEN_TEST_KESMEYOK)
    __asm__ volatile("int $0x99");  // işleyicisi olmayan vektör: sessizce yutulmamalı
#elif defined(RAIDEN_TEST_GOREVPANIK)
    // Döküm hangi görevin çöktüğünü söylemeli; iz görevin başına uzanmalı.
    gorev::olustur("panikci", [](void*) { cokme::panik("gorev icinde kasitli panik"); }, nullptr);
    zaman::bekle_ms(1000);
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

// Kilometre taşı gösterisi: iki görev ekrana aynı anda çizer. İkisi de hiç
// vazgeçmez; ikisinin de çubuğu ilerliyorsa bunu yalnızca zamanlayıcının
// önlemesi sağlıyor. Çubuklar aynı hızda doluyorsa paylaşım adil.
struct Boyaci {
    const BootFramebuffer* ekran;
    uint32_t y;                     // çubuğun üst kenarı
    uint8_t r, g, b;
    volatile uint64_t sutun = 0;    // açılıştan beri çizilen sütun
    volatile uint64_t sonuc = 0;    // hesabın gözlenen çıktısı (aşağıya bkz.)
};

// İşlemciyi meşgul eden hesap. Sonucu volatile bir alana yazılmazsa clang
// zincirin tamamını ölü kod sayıp siler (noinline bunu engellemez).
// Miktar gözle izlenebilsin diye: QEMU'da yarım işlemciyle ~300 sütun/s,
// çubuk ~4 saniyede dolar. Daha hızlısı pencerede yırtılma (tearing) yapar.
[[gnu::noinline]] uint64_t hesap(uint64_t x)
{
    for (int i = 0; i < 1000000; i++) {
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
    }
    return x;
}

void boyaci(void* arg)
{
    auto* p = static_cast<Boyaci*>(arg);
    const BootFramebuffer& e = *p->ekran;
    auto* fb = vmm::fiz<volatile uint32_t>(e.taban);
    constexpr uint32_t SOL = 64, YUKSEKLIK = 24;
    const uint32_t genislik = e.genislik - 2 * SOL;
    const uint32_t dolu = renk(e, p->r, p->g, p->b), bos = renk(e, 24, 24, 40);

    uint64_t x = p->y + 1;
    for (;;) {
        const uint32_t s = static_cast<uint32_t>(p->sutun % genislik);
        if (s == 0)     // yeni tur: çubuğu boşalt
            for (uint32_t yy = 0; yy < YUKSEKLIK; yy++)
                for (uint32_t xx = 0; xx < genislik; xx++)
                    fb[(p->y + yy) * e.satir_piksel + SOL + xx] = bos;
        x = hesap(x);
        p->sonuc = x;
        for (uint32_t yy = 0; yy < YUKSEKLIK; yy++)
            fb[(p->y + yy) * e.satir_piksel + SOL + s] = dolu;
        p->sutun = p->sutun + 1;
    }
}

void yaz_kod_noktasi(uint32_t k)
{
    static constexpr char hane[] = "0123456789ABCDEF";
    seri::yaz("U+");
    for (int i = k > 0xFFFF ? 20 : 12; i >= 0; i -= 4) seri::yaz(hane[k >> i & 0xF]);
}

// Klavyeden ya da seri terminalden (RaidenTerminal) gelen karakter; 0 = yok.
// Satırı bitiren Enter'ın kaynağı satırın etiketi olur.
uint32_t girdi_al(const char*& kaynak)
{
    klavye::Olay o;
    while (klavye::oku(o))
        if (o.basildi && o.karakter) {
            kaynak = "klavye";
            return o.karakter;
        }
    uint32_t k;
    if (seri::oku(k)) {
        kaynak = "seri";
        return k;
    }
    return 0;
}

// Satır düzenleyici: yazılanı terminale geri yansıtır (QEMU'nun stdio'su
// Windows konsolunu ham kipe alır, yerel yankı yok), geri silmeyi işler,
// Enter'da satırı UTF-8 ve kod noktalarıyla yazar. Test betiği seri günlüğü
// ASCII okur; Türkçe harfleri U+ ile arar. Kabuk (shell) gelene kadar
// klavyenin ve seri alımın tek okuyucusu.
void satir_gorevi(void*)
{
    constexpr int AZAMI = 120;
    uint32_t satir[AZAMI];
    int n = 0;
    seri::yaz("raiden> ");
    for (;;) {
        const char* kaynak = "";
        const uint32_t k = girdi_al(kaynak);
        if (!k) {
            zaman::bekle_ms(10);
            continue;
        }
        if (k == '\b') {
            if (n) {
                n--;
                seri::yaz("\b \b");
            }
            continue;
        }
        if (k != '\n') {
            if (k < 0x20 || n == AZAMI) continue;   // Tab, Esc… satıra girmez
            satir[n++] = k;
            seri::yaz_utf8(k);
            continue;
        }
        cpu::KesmesizBolge bolge;   // satır, başka bir görevin satırıyla karışmasın
        seri::yaz("\n");
        seri::yaz(kaynak);
        seri::yaz(" satiri: ");
        for (int i = 0; i < n; i++) seri::yaz_utf8(satir[i]);
        seri::yaz("  [");
        for (int i = 0; i < n; i++) {
            if (i) seri::yaz(" ");
            yaz_kod_noktasi(satir[i]);
        }
        seri::yaz("]\nraiden> ");
        n = 0;
    }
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

    acpi::kur(bi->acpi_rsdp);
    apic::kur();
    ioapic::kur();
    zaman::kur();
    kesme::ac();
    zaman::oz_sinama();
    gorev::kur();
    gorev::oz_sinama();
    ioapic::oz_sinama();
    klavye::oz_sinama();
    klavye::kur();      // yoksa uyarır; satır görevi seri terminalle yine çalışır
    seri::alim_ac();

    ekrani_devral(bi->ekran);
    test_cokmesi(bi);

    // Ana görev bitmez; yerel değişkenleri sonsuza dek yaşar.
    Boyaci mavi{&bi->ekran, 120, 47, 229, 255};
    Boyaci turuncu{&bi->ekran, 170, 255, 140, 0};
    if (!gorev::olustur("boyaci-mavi", boyaci, &mavi) || !gorev::olustur("boyaci-turuncu", boyaci, &turuncu))
        cokme::panik("gosteri gorevleri olusturulamadi");

    seri::yaz("Cekirdek bekliyor.\n");
    // Ana görev beklerken işlemciyi boyacılara bırakır; sağ üstteki kare
    // yarım saniyede bir yanıp söner. İlk 4 saniyede iki kez ilerleme yazılır,
    // sonra terminal satır görevine kalır: etkileşimli bir terminalde periyodik
    // satır, yazılan satırın ortasına düşerdi. O arada basılan tuşlar halkada
    // bekler.
    uint64_t mavi_once = 0, turuncu_once = 0, gecis_once = gorev::gecis_sayisi();
    for (uint64_t n = 0;; n++) {
        kalp_atisi(bi->ekran, n % 2 == 0);
        zaman::bekle_ms(500);
        if (n == 8) {   // ipucu önce: istem ("raiden> ") onun altında kalsın
            seri::yaz("Satir gorevi: bu terminale ya da QEMU penceresine yazip Enter'a basin.\n");
            if (!gorev::olustur("satir", satir_gorevi, nullptr)) cokme::panik("satir gorevi olusturulamadi");
        }
        if (n > 8 || n % 4 != 3) continue;
        const uint64_t m = mavi.sutun, t = turuncu.sutun, g = gorev::gecis_sayisi();
        seri::yaz("Gorevler: mavi ");
        seri::yaz_sayi((m - mavi_once) / 2);
        seri::yaz(" sutun/s, turuncu ");
        seri::yaz_sayi((t - turuncu_once) / 2);
        seri::yaz(" sutun/s, ");
        seri::yaz_sayi((g - gecis_once) / 2);
        seri::yaz(" gecis/s\n");
        mavi_once = m;
        turuncu_once = t;
        gecis_once = g;
    }
}

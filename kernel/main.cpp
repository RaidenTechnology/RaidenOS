// RaidenOS çekirdeği — giriş noktası.
//
// Buraya gelindiğinde UEFI artık yok (ExitBootServices çağrıldı): makinenin
// tek sahibi biziz. Faz 1 bu dosyadan büyüyecek.

#include <stdint.h>

#include "../boot/bootinfo.h"
#include "acpi.hpp"
#include "ag/ag.hpp"
#include "ag/paket.hpp"
#include "ag/yakala.hpp"
#include "ag/tcp.hpp"
#include "ag/udp.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/ioapic.hpp"
#include "arch/x86_64/gdt.hpp"
#include "arch/x86_64/yerel.hpp"
#include "arch/x86_64/kilit.hpp"
#include "arch/x86_64/io.hpp"
#include "arch/x86_64/kesme.hpp"
#include "bellek/fiziksel.hpp"
#include "bellek/obek.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "gosteri/gosteri.hpp"
#include "kripto/rastgele.hpp"
#include "gorev.hpp"
#include "kabuk.hpp"
#include "smp.hpp"
#include "surec/elf.hpp"
#include "dosya/dosya.hpp"
#include "dosya/fat32.hpp"
#include "surec/surec.hpp"
#include "surucu/klavye.hpp"
#include "surucu/pci.hpp"
#include "surucu/seri.hpp"
#include "surucu/virtio_ag.hpp"
#include "surucu/virtio_disk.hpp"
#include "ag/dhcp.hpp"
#include "yetki.hpp"
#include "denetim.hpp"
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
#elif defined(RAIDEN_TEST_KILITIKI)
    // Aynı çekirdek aynı kilidi ikinci kez: sessizce sonsuza dek dönmek yerine panik.
    static kilit::Kilit k{"sinama"};
    kilit::KilitliBolge bir(k);
    kilit::KilitliBolge iki(k);
#elif defined(RAIDEN_TEST_GSBOZUK)
    // syscall ile swapgs arasına düşen bir NMI gibi: GS sürecin tabanında (0),
    // çekirdek bloğu öteki yuvada. Döküm önce GS'yi onarmalı, yoksa kendi
    // içinde sayfa hatasıyla sonsuza dek yeniden başlardı.
    __asm__ volatile("swapgs" ::: "memory");
    cokme::panik("GS bozukken kasitli panik");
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
#elif defined(RAIDEN_TEST_YAZIMPANIK)
    // Üç yazım yolu da bekler; kilit yeniden tutulurken panik dökümü beklemez.
    gorev::olustur("kilitci", [](void*) {
        {
            seri::YazimKilidi kilit;
            seri::yaz("kilit[");
            zaman::bekle_ms(300);
            seri::yaz("]kilit\n");
        }
        seri::YazimKilidi kilit;
        for (;;) zaman::bekle_ms(1000);
    }, nullptr);
    zaman::bekle_ms(100);
    seri::yaz('x');
    seri::yaz("y");
    seri::yaz_utf8('z');
    seri::yaz('\n');
    zaman::bekle_ms(100);
    cokme::panik("yazim kilidi tutulurken kasitli panik");
#endif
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
            // Seri terminal Ctrl+C'yi 3 olarak yollar; klavyede aynısı.
            if (o.degistirici & klavye::CTRL) {
                if (o.karakter == 'c') return 3;
                if (o.karakter == 'd') return 4;
            }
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
    constexpr int AZAMI = kabuk::SATIR_AZAMI;
    static uint32_t satir[AZAMI];
    int n = 0;
    int asan = 0;   // sığmayan karakterler: kısalmış satır çalışmaz, anlamı değişmiş olabilir
    seri::yaz(kabuk::istem());
    for (;;) {
        // Ön plan süreci bitince kabuk geri gelir. Yarım satır kabuğa kalır ve görünür:
        // Enter'a basılmadan çalışmaz.
        const uint64_t on_plan = surec::on_plan_kimlik();
        const bool on_planda = on_plan && surec::on_plan_yasiyor();
        if (on_plan && !on_planda) {
            surec::on_plan_birak();
            if (n) seri::yaz("\n");
            seri::yaz(kabuk::istem());
            for (int i = 0; i < n; i++) seri::yaz_utf8(satir[i]);
        }
        const char* kaynak = "";
        const uint32_t k = girdi_al(kaynak);
        // Parola kipinde hiçbir şey yansımaz ve satır hiçbir yere gitmez.
        const bool gizli = kabuk::parola_kipinde();
        if (gizli && k == 3) {
            seri::yaz("^C\n");
            yetki::sil(satir, sizeof satir);
            n = asan = 0;
            kabuk::parola_vazgec();
            seri::yaz(kabuk::istem());
            continue;
        }
        if (on_planda && k == 3) {
            seri::yaz("^C\n");
            surec::oldur(on_plan);
            n = asan = 0;
            continue;
        }
        if (on_planda && k == 4 && !n) {
            surec::on_plan_girdi_bitti();
            continue;
        }
        if (!k) {
            zaman::bekle_ms(10);
            continue;
        }
        if (k == '\b') {
            if (asan) {
                asan--;
            } else if (n) {
                n--;
                if (!gizli) seri::yaz("\b \b");
            }
            continue;
        }
        if (k != '\n') {
            if (k < 0x20) continue;     // Tab, Esc… satıra girmez
            if (n == AZAMI) {
                asan++;
                continue;
            }
            satir[n++] = k;
            if (!gizli) seri::yaz_utf8(k);
            continue;
        }
        seri::yaz("\n");
        if (gizli) {
            kabuk::parola_bitti(satir, n, asan != 0, kaynak);
            yetki::sil(satir, sizeof satir);
            n = asan = 0;
            // Ceza sırasında yazılan parola komut olarak çalışıp ekrana düşmesin.
            while (girdi_al(kaynak)) {}
            seri::yaz(kabuk::istem());
            continue;
        }
        if (asan) {
            seri::yaz("satir cok uzun, calistirilmadi: en cok ");
            seri::yaz_sayi(AZAMI);
            seri::yaz(" karakter\n");
            n = asan = 0;
            if (!on_planda) seri::yaz(kabuk::istem());
            continue;
        }
        if (on_planda) {
            static char bayt[AZAMI * 4];
            uint32_t b = 0;
            for (int i = 0; i < n; i++) b += kabuk::utf8_yaz(satir[i], bayt + b);
            if (!surec::on_plan_satir(bayt, b)) seri::yaz("girdi dolu, satir atildi\n");
            n = 0;
            continue;
        }
        if (kabuk::calistir(satir, n)) {
            if (!surec::on_plan_kimlik() && !kabuk::parola_kipinde()) seri::yaz(kabuk::istem());
            n = 0;
            continue;
        }
        seri::YazimKilidi kilit;    // satır, başka bir görevin satırıyla karışmasın
        seri::yaz(kaynak);
        seri::yaz(" satiri: ");
        for (int i = 0; i < n; i++) seri::yaz_utf8(satir[i]);
        seri::yaz("  [");
        for (int i = 0; i < n; i++) {
            if (i) seri::yaz(" ");
            yaz_kod_noktasi(satir[i]);
        }
        seri::yaz("]\n");
        seri::yaz(kabuk::istem());
        n = 0;
    }
}

// Yükleyicinin verdiği BootInfo kimlik eşlemeli bir adreste; vmm::kur() o
// eşlemeyi kaldırınca işaretçi geçersizleşir. Değerleri buraya kopyalıyoruz.
BootInfo bilgi;

} // namespace

extern "C" [[noreturn]] void cekirdek_main(const BootInfo* yukleyici_bilgisi)
{
    yerel::kur(0);      // ilk iş: seri ve görev kodu bile gs:0'a dokunur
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
    rastgele::kur();
    kesme::ac();
    zaman::oz_sinama();
    rastgele::oz_sinama();
    gorev::kur();
    gorev::oz_sinama();
    dosya::kur();
    dosya::oz_sinama();
    surec::kur();
    elf::oz_sinama();
    surec::oz_sinama();
    smp::kur(*bi);      // AP'ler BSP'nin son CR4/EFER'ini kopyalar: surec::kur()'dan sonra
    smp::oz_sinama();
    ioapic::oz_sinama();
    klavye::oz_sinama();
    klavye::kur();      // yoksa uyarır; satır görevi seri terminalle yine çalışır
    seri::alim_ac();
    pci::kur();
    pci::oz_sinama(bi->ekran);
    paket::oz_sinama();
    yakala::oz_sinama();
    ag::oz_sinama();
    tcp::oz_sinama();
    udp::oz_sinama();
    dhcp::oz_sinama();
    yetki::oz_sinama();
    denetim::oz_sinama();
    paket::izle();
    virtio_disk::kur();
    virtio_disk::oz_sinama();
    fat32::boylari_denetle();
    fat32::oz_sinama();
    dosya::disk_bagla();
    virtio_ag::kur();
    virtio_ag::oz_sinama();
    ag::kur();

    gosteri::ekrani_devral(bi->ekran, virtio_ag::var_mi());
    test_cokmesi(bi);

    gosteri::baslat();

    seri::yaz("Cekirdek bekliyor.\n");
    // Ana görev beklerken işlemciyi çubuklara bırakır; sağ üstteki kare
    // yarım saniyede bir yanıp söner. İlk 4 saniyede iki kez ilerleme yazılır,
    // sonra terminal satır görevine kalır: etkileşimli bir terminalde periyodik
    // satır, yazılan satırın ortasına düşerdi. O arada basılan tuşlar halkada
    // bekler.
    uint64_t ust_once = 0, alt_once = 0, gecis_once = gorev::gecis_sayisi();
    for (uint64_t n = 0;; n++) {
        gosteri::kalp_atisi(n % 2 == 0);
        zaman::bekle_ms(500);
        if (n % 2 == 1) gosteri::durum(gorev::gecis_sayisi(), zaman::ms());
        if (n == 8) {   // ipucu önce: istem ("raiden> ") onun altında kalsın
            seri::yaz("Satir gorevi: bu terminale ya da QEMU penceresine yazip Enter'a basin.\n");
            if (!gorev::olustur("satir", satir_gorevi, nullptr)) cokme::panik("satir gorevi olusturulamadi");
        }
        if (n > 8 || n % 4 != 3) continue;
        const uint64_t u = gosteri::adim(0), a = gosteri::adim(1), g = gorev::gecis_sayisi();
        seri::yaz("Gorevler: ust cubuk ");
        seri::yaz_sayi((u - ust_once) / 2);
        seri::yaz(" adim/s, alt cubuk ");
        seri::yaz_sayi((a - alt_once) / 2);
        seri::yaz(" adim/s, ");
        seri::yaz_sayi((g - gecis_once) / 2);
        seri::yaz(" gecis/s\n");
        ust_once = u;
        alt_once = a;
        gecis_once = g;
    }
}

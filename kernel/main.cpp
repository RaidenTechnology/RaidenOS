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
#include "gosteri/pencere.hpp"
#include "kripto/rastgele.hpp"
#include "gorev.hpp"
#include "sirali_kilit.hpp"
#include "kabuk.hpp"
#include "smp.hpp"
#include "surec/elf.hpp"
#include "dosya/dosya.hpp"
#include "dosya/fat32.hpp"
#include "surec/surec.hpp"
#include "surucu/fare.hpp"
#include "surucu/klavye.hpp"
#include "surucu/pci.hpp"
#include "surucu/rtc.hpp"
#include "surucu/kart.hpp"
#include "surucu/seri.hpp"
#include "surucu/virtio_ag.hpp"
#include "surucu/virtio_disk.hpp"
#include "ag/dhcp.hpp"
#include "yetki.hpp"
#include "denetim.hpp"
#include "zaman.hpp"

namespace {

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
    if (kb < 1024) {
        seri::yaz_sayi(kb);
        seri::yaz(" KB\n");
    } else {
        seri::yaz_sayi(kb / 1024);
        seri::yaz(" MB\n");
    }
}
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
extern "C" void (*__init_array_basi[])();
extern "C" void (*__init_array_sonu[])();
void kuruculari_cagir()
{
    for (auto* f = __init_array_basi; f != __init_array_sonu; f++) (*f)();
}

#if defined(RAIDEN_TEST_YIGIN) || defined(RAIDEN_TEST_ISYIGINI)
[[gnu::noinline]] uint64_t yigini_tasir(uint64_t derinlik)
{
    volatile uint8_t tampon[1024];
    tampon[0] = static_cast<uint8_t>(derinlik);
    if (derinlik == ~0ULL) return 0;
    return yigini_tasir(derinlik + 1) + tampon[0];
}
#endif

#if defined(RAIDEN_TEST_DERIN)
[[gnu::noinline]] uint64_t derin_b(uint64_t n);
[[gnu::noinline]] uint64_t derin_a(uint64_t n)
{
    if (!n) {
        *reinterpret_cast<volatile uint64_t*>(0x0000123400000000) = 0x52;
        return 0;
    }
    return derin_b(n - 1) + 1;
}
[[gnu::noinline]] uint64_t derin_b(uint64_t n) { return derin_a(n) + 1; }
#endif

[[gnu::noinline]] void test_cokmesi([[maybe_unused]] const BootInfo* bi)
{
#if defined(RAIDEN_TEST_SAYFA)
    *reinterpret_cast<volatile uint64_t*>(0x0000123400000000) = 0x52;
#elif defined(RAIDEN_TEST_UD)
    __asm__ volatile("ud2");
#elif defined(RAIDEN_TEST_BOLME)
    __asm__ volatile("xorl %%ecx, %%ecx; divl %%ecx" ::: "eax", "ecx", "edx");
#elif defined(RAIDEN_TEST_CIFT)
    __asm__ volatile("movabsq $0x0000123400000000, %%rsp; int3" ::: "memory");
#elif defined(RAIDEN_TEST_PANIK)
    cokme::panik("kasitli panik testi");
#elif defined(RAIDEN_TEST_DERIN)
    derin_a(20);
#elif defined(RAIDEN_TEST_KILITIKI)
    static kilit::Kilit k{"sinama"};
    kilit::KilitliBolge bir(k);
    kilit::KilitliBolge iki(k);
#elif defined(RAIDEN_TEST_GSBOZUK)
    __asm__ volatile("swapgs" ::: "memory");
    cokme::panik("GS bozukken kasitli panik");
#elif defined(RAIDEN_TEST_CIFTBIRAK)
    uint64_t sayfa = pmm::ayir();
    pmm::birak(sayfa);
    pmm::birak(sayfa);
#elif defined(RAIDEN_TEST_RAMDISI)
    pmm::birak(bi->ekran.taban);
#elif defined(RAIDEN_TEST_NULL)
    uint64_t deger;
    __asm__ volatile("movq 0x10, %0" : "=r"(deger));
#elif defined(RAIDEN_TEST_YAZKOD)
    *reinterpret_cast<volatile uint8_t*>(&test_cokmesi) = 0xC3;
#elif defined(RAIDEN_TEST_NX)
    static uint8_t kod[] = {0xC3};
    reinterpret_cast<void (*)()>(reinterpret_cast<uintptr_t>(kod))();
#elif defined(RAIDEN_TEST_YIGIN)
    yigini_tasir(0);
#elif defined(RAIDEN_TEST_ISYIGINI)
    const yigin::Yigin y = yigin::ayir();
    __asm__ volatile("movq %0, %%rsp\n\t"
                     "xorl %%edi, %%edi\n\t"
                     "call *%1"
                     :: "r"(y.ust), "r"(yigini_tasir) : "memory");
    __builtin_unreachable();
#elif defined(RAIDEN_TEST_OBEKCIFT)
    void* a = obek::ayir(64);
    void* b = obek::ayir(64);
    obek::birak(a);
    obek::birak(a);
    obek::birak(b);
#elif defined(RAIDEN_TEST_OBEKUAF)
    auto* a = static_cast<volatile uint8_t*>(obek::ayir(64));
    void* b = obek::ayir(64);
    obek::birak(const_cast<uint8_t*>(a));
    a[40] = 0x41;
    obek::ayir(64);
    obek::birak(b);
#elif defined(RAIDEN_TEST_OBEKTASMA)
    auto* a = static_cast<volatile uint8_t*>(obek::ayir(8000));
    for (uint32_t i = 0; i < 64 * 1024; i++) a[i] = 0x41;
#elif defined(RAIDEN_TEST_KESMEPANIK)
    zaman::kesmede_panik_kur();
    zaman::bekle_ms(2000);
#elif defined(RAIDEN_TEST_KESMEYOK)
    __asm__ volatile("int $0x99");
#elif defined(RAIDEN_TEST_GOREVPANIK)
    gorev::olustur("panikci", [](void*) { cokme::panik("gorev icinde kasitli panik"); }, nullptr);
    zaman::bekle_ms(1000);
#elif defined(RAIDEN_TEST_YAZIMPANIK)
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
uint32_t girdi_al(const char*& kaynak)
{
    klavye::Olay o;
    while (klavye::oku(o)) {
        if (o.basildi && pencere::tus_ilet(o.karakter, o.tus, o.degistirici)) continue;
        if (o.basildi && !o.karakter && (o.tus == klavye::TUS_YUKARI || o.tus == klavye::TUS_ASAGI)) {
            kaynak = "klavye";
            return o.tus == klavye::TUS_YUKARI ? seri::OK_YUKARI : seri::OK_ASAGI;
        }
        if (o.basildi && o.karakter) {
            kaynak = "klavye";
            if (o.degistirici & klavye::CTRL) {
                if (o.karakter == 'c') return 3;
                if (o.karakter == 'd') return 4;
            }
            return o.karakter;
        }
    }
    uint32_t k;
    if (seri::oku(k)) {
        kaynak = "seri";
        return k;
    }
    return 0;
}
void satir_gorevi(void*)
{
    constexpr int AZAMI = kabuk::SATIR_AZAMI;
    static uint32_t satir[AZAMI];
    int n = 0;
    int asan = 0;

    constexpr uint32_t GECMIS = 32;
    static uint32_t gecmis[GECMIS][AZAMI];
    static int gecmis_boy[GECMIS];
    static uint32_t taslak[AZAMI];
    int taslak_boy = 0;
    uint32_t yazilan = 0, geri = 0;
    bool root_iken = yetki::root_mu();
    auto goster = [&](const uint32_t* kayit, int boy) {
        for (int i = 0; i < n; i++) seri::yaz("\b \b");
        for (int i = 0; i < boy; i++) seri::yaz_utf8(satir[i] = kayit[i]);
        n = boy;
        asan = 0;
    };
    seri::yaz(kabuk::istem());
    for (;;) {
        if (yetki::root_mu() != root_iken) {
            root_iken = !root_iken;
            yetki::sil(gecmis, sizeof gecmis);
            yetki::sil(taslak, sizeof taslak);
            yazilan = geri = 0;
            taslak_boy = 0;
        }
        const uint64_t on_plan = surec::on_plan_kimlik();
        const bool on_planda = on_plan && surec::on_plan_yasiyor();
        if (on_plan && !on_planda) {
            if (surec::on_plan_gizli()) {
                yetki::sil(satir, sizeof satir);
                n = asan = 0;
            }
            surec::on_plan_birak();
            if (n) seri::yaz("\n");
            seri::yaz(kabuk::istem());
            for (int i = 0; i < n; i++) seri::yaz_utf8(satir[i]);
        }
        const char* kaynak = "";
        const uint32_t k = girdi_al(kaynak);
        const bool gizli = on_planda && surec::on_plan_gizli();
        if (on_planda && k == 3) {
            seri::yaz("^C\n");
            surec::oldur(on_plan);
            if (gizli) yetki::sil(satir, sizeof satir);
            n = asan = 0;
            continue;
        }
        if (on_planda && !gizli && k == 4 && !n) {
            surec::on_plan_girdi_bitti();
            continue;
        }
        if (!k) {
            zaman::bekle_ms(10);
            continue;
        }
        if (k == seri::OK_YUKARI || k == seri::OK_ASAGI) {
            if (gizli || on_planda) continue;
            const uint32_t var = yazilan < GECMIS ? yazilan : GECMIS;
            if (k == seri::OK_YUKARI) {
                if (geri == var) continue;
                if (!geri) {
                    for (int i = 0; i < n; i++) taslak[i] = satir[i];
                    taslak_boy = n;
                }
                geri++;
            } else {
                if (!geri) continue;
                geri--;
            }
            if (geri) {
                const uint32_t y = (yazilan - geri) % GECMIS;
                goster(gecmis[y], gecmis_boy[y]);
            } else {
                goster(taslak, taslak_boy);
            }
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
        if (k == '\t') {
            if (gizli || on_planda || asan) continue;
            int sabit;
            const int yeni = kabuk::tamamla(satir, n, AZAMI, sabit);
            for (int i = sabit; i < n; i++) seri::yaz("\b \b");
            for (int i = sabit; i < yeni; i++) seri::yaz_utf8(satir[i]);
            n = yeni;
            continue;
        }
        if (k != '\n') {
            if (k < 0x20) continue;
            if (n == AZAMI) {
                asan++;
                continue;
            }
            satir[n++] = k;
            if (!gizli) seri::yaz_utf8(k);
            continue;
        }
        seri::yaz("\n");
        geri = 0;
        if (gizli) {
            static char gizli_bayt[AZAMI * 4];
            uint32_t b = 0;
            for (int i = 0; i < n; i++) b += kabuk::utf8_yaz(satir[i], gizli_bayt + b);
            surec::on_plan_satir(gizli_bayt, b, kaynak, asan != 0);
            yetki::sil(gizli_bayt, sizeof gizli_bayt);
            yetki::sil(satir, sizeof satir);
            n = asan = 0;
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
        if (n) {
            const uint32_t onceki = (yazilan + GECMIS - 1) % GECMIS;
            bool ayni = yazilan && gecmis_boy[onceki] == n;
            for (int i = 0; ayni && i < n; i++) ayni = gecmis[onceki][i] == satir[i];
            if (!ayni) {
                const uint32_t y = yazilan++ % GECMIS;
                for (int i = 0; i < n; i++) gecmis[y][i] = satir[i];
                gecmis_boy[y] = n;
            }
        }
        if (kabuk::calistir(satir, n)) {
            if (!surec::on_plan_kimlik()) seri::yaz(kabuk::istem());
            n = 0;
            continue;
        }
        seri::YazimKilidi kilit;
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

BootInfo bilgi;

}

extern "C" [[noreturn]] void cekirdek_main(const BootInfo* yukleyici_bilgisi)
{
    yerel::kur(0);
    seri::baslat();
    kuruculari_cagir();
    seri::yaz("\n=== RaidenOS cekirdegi ayakta ===\n");
    if (yukleyici_bilgisi->imza != BOOTINFO_IMZA || yukleyici_bilgisi->surum != BOOTINFO_SURUM) {
        seri::yaz("[HATA] BootInfo imzasi/surumu uyusmuyor\n");
        io::durdur();
    }
    bilgi = *yukleyici_bilgisi;
    const BootInfo* bi = &bilgi;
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
    pmm::acpi_geri_kazan(*bi);
    apic::kur();
    ioapic::kur();
    zaman::kur();
    rastgele::kur();
    kesme::ac();
    zaman::oz_sinama();
    rtc::kur();
    rtc::oz_sinama();
    rastgele::oz_sinama();
    gorev::kur();
    gorev::oz_sinama();
    kilit::sirali_oz_sinama();
    dosya::kur();
    dosya::oz_sinama();
    kabuk::tamamla_oz_sinama();
    surec::kur();
    elf::oz_sinama();
    surec::oz_sinama();
    smp::kur(*bi);
    smp::oz_sinama();
    ioapic::oz_sinama();
    klavye::oz_sinama();
    gosteri::yazi_oz_sinama();
    klavye::kur();
    fare::oz_sinama();
    pencere::oz_sinama();
    fare::kur();
    seri::alim_ac();
    kart::oz_sinama();
    kart::kur();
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
    denetim::disk_baslat();
    virtio_ag::kur();
    virtio_ag::oz_sinama();
    ag::kur();
    pencere::simge_islevi(kabuk::masaustunden_ac);
    gosteri::ekrani_devral(bi->ekran, virtio_ag::var_mi());
    test_cokmesi(bi);
    gosteri::baslat();
    seri::yaz("Cekirdek bekliyor.\n");
    uint64_t ust_once = 0, alt_once = 0, gecis_once = gorev::gecis_sayisi();
    for (uint64_t n = 0;; n++) {
        gosteri::kalp_atisi(n % 2 == 0);
        zaman::bekle_ms(500);
        if (n % 2 == 1) gosteri::durum(gorev::gecis_sayisi(), zaman::ms());
        if (n == 8) {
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

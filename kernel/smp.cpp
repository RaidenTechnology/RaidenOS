#include "smp.hpp"
#include "acpi.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/gdt.hpp"
#include "arch/x86_64/kesme.hpp"
#include "bellek/fiziksel.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

#include <stddef.h>

extern "C" void* memset(void*, int, size_t);
extern "C" void* memcpy(void*, const void*, size_t);

extern "C" const char trambolin_basi[], trambolin_param[], trambolin_sonu[];
extern "C" [[noreturn]] void smp_ap_giris(uint64_t no);

namespace smp {

namespace {

constexpr uint64_t SAYFA = pmm::SAYFA;
constexpr int TRAM_SAYFA = 4;                   // kod, PML4, PDPT, PD
constexpr uint64_t ALT_SINIR = 0x1000;          // sıfır sayfası hiç kullanılmaz
constexpr uint64_t UST_SINIR = 0xA0000;         // VGA penceresi ve BIOS bölgesi öncesi
constexpr uint32_t EFI_CONVENTIONAL = 7;
constexpr uint64_t EFER_LMA = 1ULL << 10;       // salt okunur: uzun kip etkin

// trambolin.S'teki trambolin_param düzeni.
struct TramParam {
    uint64_t pml4;
    uint64_t yigin;
    uint64_t giris;
    uint64_t no;
};

// BSP'nin AP'lere kopyalattığı yazmaçlar.
struct Yazmaclar {
    uint64_t cr0, cr4, efer, pat;
};

// Her çekirdeğin kendi doldurduğu kayıt. ayakta bayrağı yayın (release) ile
// açılır: BSP onu gördüğünde öteki alanlar da görünür.
struct Cekirdek {
    uint8_t madt_kimlik;        // MADT'nin söylediği yerel APIC kimliği
    bool bsp;
    bool ayakta;
    uint32_t apic;              // AP'nin kendi okuduğu kimlik
    uint64_t apic_taban;
    Yazmaclar y;                // AP'nin yükledikten SONRA okudukları
    uint64_t cr3;
};

Cekirdek cekirdekler[acpi::CEKIRDEK_AZAMI];
int kayitli = 0;                // MADT'den kaydedilen (en çok CEKIRDEK_AZAMI)
int uyanan = 0;                 // BSP dahil
Yazmaclar bsp_yaz;
uint64_t trambolin = 0;

Yazmaclar oku()
{
    return {cpu::cr0(), cpu::cr4(), cpu::msr_oku(cpu::MSR_EFER) & ~EFER_LMA, cpu::msr_oku(cpu::MSR_PAT)};
}

void bekle_us(uint64_t us)
{
    const uint64_t son = cpu::tsc() + zaman::tsc_hz() / 1000000 * us;
    while (cpu::tsc() < son) __asm__ volatile("pause");
}

bool ayakta_mi(int i) { return __atomic_load_n(&cekirdekler[i].ayakta, __ATOMIC_ACQUIRE); }

// 1 MiB altında, bellek haritasında boş (conventional) TRAM_SAYFA bitişik sayfa.
// pmm ilk 1 MiB'ı hiç dağıtmaz (fiziksel.cpp), yani burası yalnızca bizim.
// Boot services belleği de boş sayılırdı ama firmware'in AP park döngüsü
// ExitBootServices'ta oradan taşınmış olsa da güvenilmez; yalnızca conventional.
uint64_t yer_bul(const BootInfo& bi)
{
    const auto* bayt = vmm::fiz<const uint8_t>(bi.bellek_haritasi);
    for (uint64_t ofs = 0; ofs < bi.harita_boyutu; ofs += bi.kayit_boyutu) {
        const auto& k = *reinterpret_cast<const BootBellekKaydi*>(bayt + ofs);
        if (k.tip != EFI_CONVENTIONAL) continue;
        uint64_t bas = k.fiziksel < ALT_SINIR ? ALT_SINIR : k.fiziksel;
        bas = (bas + SAYFA - 1) & ~(SAYFA - 1);
        uint64_t son = k.fiziksel + k.sayfa_sayisi * SAYFA;
        if (son > UST_SINIR) son = UST_SINIR;
        if (bas + TRAM_SAYFA * SAYFA <= son) return bas;
    }
    return 0;
}

void trambolini_kur()
{
    const uint64_t t = trambolin;
    const uint64_t boy = static_cast<uint64_t>(trambolin_sonu - trambolin_basi);
    if (boy > SAYFA) cokme::panik("smp: trambolin bir sayfaya sigmiyor");
    memset(vmm::fiz<void>(t), 0, TRAM_SAYFA * SAYFA);
    memcpy(vmm::fiz<void>(t), trambolin_basi, boy);

    // [0] → PDPT → PD → ilk 2 MiB kimlik (çalıştırılabilir), [256–511] çekirdek.
    uint64_t* pml4 = vmm::fiz<uint64_t>(t + SAYFA);
    uint64_t* pdpt = vmm::fiz<uint64_t>(t + 2 * SAYFA);
    uint64_t* pd = vmm::fiz<uint64_t>(t + 3 * SAYFA);
    const uint64_t* kok = vmm::fiz<const uint64_t>(vmm::cekirdek_koku());
    pml4[0] = (t + 2 * SAYFA) | vmm::VAR | vmm::YAZILIR;
    for (int i = 256; i < 512; i++) pml4[i] = kok[i];
    pdpt[0] = (t + 3 * SAYFA) | vmm::VAR | vmm::YAZILIR;
    pd[0] = 0 | vmm::VAR | vmm::YAZILIR | vmm::BUYUK;

    auto* p = vmm::fiz<TramParam>(t + static_cast<uint64_t>(trambolin_param - trambolin_basi));
    p->pml4 = t + SAYFA;
    p->giris = reinterpret_cast<uint64_t>(&smp_ap_giris);
}

// Intel SDM Cilt 3, 8.4.4.1: INIT, 10 ms, SIPI, 200 µs, gerekirse ikinci SIPI.
// AP'ler tek tek uyandırılır: trambolinin yığın ve sıra alanı ortak.
bool uyandir(int i)
{
    const yigin::Yigin y = yigin::ayir();
    if (!y.ust) cokme::panik("smp: AP yigini icin bellek yok");
    auto* p = vmm::fiz<TramParam>(trambolin + static_cast<uint64_t>(trambolin_param - trambolin_basi));
    p->yigin = y.ust;
    p->no = static_cast<uint64_t>(i);
    __atomic_thread_fence(__ATOMIC_SEQ_CST);

    const uint8_t hedef = cekirdekler[i].madt_kimlik;
    const uint8_t vektor = static_cast<uint8_t>(trambolin / SAYFA);
    apic::init_gonder(hedef);
    zaman::bekle_ms(10);
    apic::sipi_gonder(hedef, vektor);
    bekle_us(200);
    if (!ayakta_mi(i)) apic::sipi_gonder(hedef, vektor);

    // QEMU'da (TCG) ilk komutlar ev sahibi iş parçacığı uyanınca çalışır: bol pay.
    const uint64_t son = zaman::ms() + 500;
    while (!ayakta_mi(i) && zaman::ms() < son) bekle_us(50);
    if (ayakta_mi(i)) return true;
    yigin::birak(y);    // uyanmadı: yığına dokunmamış olmalı
    return false;
}

void sina(const char* ne, int i, bool kosul)
{
    if (kosul) return;
    seri::yaz("smp sinama: cekirdek ");
    seri::yaz_sayi(static_cast<uint64_t>(i));
    seri::yaz(": ");
    seri::yaz(ne);
    seri::yaz("\n");
    cokme::panik("smp sinama basarisiz");
}

} // namespace

void kur(const BootInfo& bi)
{
    const acpi::Madt& m = acpi::madt();
    const uint32_t bsp = apic::kimlik();
    kayitli = m.cekirdek_sayisi < acpi::CEKIRDEK_AZAMI ? m.cekirdek_sayisi : acpi::CEKIRDEK_AZAMI;
    bool bsp_bulundu = false;
    for (int i = 0; i < kayitli; i++) {
        cekirdekler[i].madt_kimlik = m.apic_kimlik[i];
        cekirdekler[i].bsp = m.apic_kimlik[i] == bsp;
        bsp_bulundu |= cekirdekler[i].bsp;
    }
    if (!bsp_bulundu) cokme::panik("smp: acilis islemcisi MADT'de yok");
    uyanan = 1;

    if (kayitli == 1) {
        seri::yaz("SMP       : tek cekirdek\n");
        return;
    }

    trambolin = yer_bul(bi);
    if (!trambolin) cokme::panik("smp: 1 MiB altinda trambolin icin bos sayfa yok");
    if (vmm::cekirdek_koku() >= 0x100000000) cokme::panik("smp: cekirdek koku 4 GiB ustunde");
    bsp_yaz = oku();
    trambolini_kur();

    int uyanmayan = 0;
    for (int i = 0; i < kayitli; i++) {
        if (cekirdekler[i].bsp) {
            cekirdekler[i].ayakta = true;
            continue;
        }
        if (uyandir(i)) {
            uyanan++;
        } else {
            uyanmayan++;
            seri::yaz("  UYARI: apic ");
            seri::yaz_sayi(cekirdekler[i].madt_kimlik);
            seri::yaz(" uyanmadi\n");
        }
    }
    // Trambolin kayıtları yerinde kalabilir: pmm o sayfaları hiç dağıtmaz.

    seri::yaz("SMP       : ");
    seri::yaz_sayi(static_cast<uint64_t>(m.cekirdek_sayisi));
    seri::yaz(" cekirdek, BSP apic ");
    seri::yaz_sayi(bsp);
    seri::yaz("; ");
    seri::yaz_sayi(static_cast<uint64_t>(uyanan - 1));
    seri::yaz(" AP uyandi");
    if (uyanmayan) {
        seri::yaz(", ");
        seri::yaz_sayi(static_cast<uint64_t>(uyanmayan));
        seri::yaz(" uyanmadi");
    }
    if (m.cekirdek_sayisi > acpi::CEKIRDEK_AZAMI) {
        seri::yaz(" (UYARI: ");
        seri::yaz_sayi(static_cast<uint64_t>(m.cekirdek_sayisi - acpi::CEKIRDEK_AZAMI));
        seri::yaz(" cekirdek CEKIRDEK_AZAMI disinda, uyandirilmadi)");
    }
    seri::yaz("; trambolin @ ");
    seri::yaz_hex(trambolin);
    seri::yaz("\n");
}

int ayakta() { return uyanan; }

void oz_sinama()
{
    int ap = 0;
    for (int i = 0; i < kayitli; i++) {
        const Cekirdek& c = cekirdekler[i];
        if (c.bsp || !ayakta_mi(i)) continue;
        ap++;
        sina("APIC kimligi MADT ile ayni olmali", i, c.apic == c.madt_kimlik);
        sina("APIC tabani BSP ile ayni olmali", i, c.apic_taban == apic::taban());
        sina("CR3 cekirdek koku olmali", i, c.cr3 == vmm::cekirdek_koku());
        sina("CR0 BSP ile ayni olmali", i, c.y.cr0 == bsp_yaz.cr0);
        sina("CR4 BSP ile ayni olmali (SMEP/SMAP/UMIP)", i, c.y.cr4 == bsp_yaz.cr4);
        sina("EFER BSP ile ayni olmali (NXE/SCE)", i, c.y.efer == bsp_yaz.efer);
        sina("PAT BSP ile ayni olmali (WC girdisi)", i, c.y.pat == bsp_yaz.pat);
        for (int j = 0; j < i; j++)
            sina("iki cekirdek ayni APIC kimligini okudu", i, cekirdekler[j].bsp || !ayakta_mi(j) || cekirdekler[j].apic != c.apic);
    }
    sina("ayakta sayisi tutmali", ap, ap + 1 == uyanan);
    seri::yaz("smp oz sinama: ");
    if (!ap) {
        seri::yaz("tek cekirdek, sinanacak AP yok\n");
        return;
    }
    seri::yaz_sayi(static_cast<uint64_t>(ap));
    seri::yaz(" AP ayakta; APIC kimligi, CR0/CR3/CR4, EFER ve PAT BSP ile ayni\n");
}

} // namespace smp

// trambolin.S buraya trambolin PML4'üyle gelir; kimlik eşlemesi yalnızca orada.
// Sırası rdi'de. Seri porta yazmaz (yazım kilidi görev düzeyinde, çekirdekler
// arası değil) ve panik etmez: bulduğunu kaydına yazar, BSP sınar.
extern "C" [[noreturn]] void smp_ap_giris(uint64_t no)
{
    using namespace smp;
    cpu::cr3_yaz(vmm::cekirdek_koku());
    gdt::ap_yukle();
    kesme::yukle();

    cpu::msr_yaz(cpu::MSR_PAT, bsp_yaz.pat);
    cpu::msr_yaz(cpu::MSR_EFER, cpu::msr_oku(cpu::MSR_EFER) | bsp_yaz.efer);
    cpu::cr4_yaz(bsp_yaz.cr4);
    cpu::cr0_yaz(bsp_yaz.cr0);
    apic::ap_kur();

    Cekirdek& c = cekirdekler[no];
    c.apic = apic::kimlik();
    c.apic_taban = apic::kendi_taban();
    c.cr3 = cpu::cr3();
    c.y = oku();
    __atomic_store_n(&c.ayakta, true, __ATOMIC_RELEASE);

    for (;;) __asm__ volatile("cli; hlt");
}

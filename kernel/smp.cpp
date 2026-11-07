#include "smp.hpp"
#include "acpi.hpp"
#include "arch/x86_64/apic.hpp"
#include "arch/x86_64/cpu.hpp"
#include "arch/x86_64/gdt.hpp"
#include "arch/x86_64/io.hpp"
#include "arch/x86_64/kesme.hpp"
#include "arch/x86_64/kilit.hpp"
#include "arch/x86_64/tlb.hpp"
#include "arch/x86_64/yerel.hpp"
#include "bellek/fiziksel.hpp"
#include "bellek/sanal.hpp"
#include "bellek/yigin.hpp"
#include "cokme.hpp"
#include "gorev.hpp"
#include "surucu/seri.hpp"
#include "zaman.hpp"

#include <stddef.h>

extern "C" void* memset(void*, int, size_t);
extern "C" void* memcpy(void*, const void*, size_t);

extern "C" const char trambolin_basi[], trambolin_param[], trambolin_sonu[];
extern "C" [[noreturn]] void smp_ap_giris(uint64_t no);

namespace smp {

static_assert(yerel::AZAMI == acpi::CEKIRDEK_AZAMI, "cekirdek basina blok sayisi MADT siniriyla ayni olmali");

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
    uint32_t sira;              // yerel::Veri sırası: BSP 0, AP'ler 1…
    uint16_t tr;                // AP'nin yüklediği görev yazmacı (TSS seçicisi)
    uint64_t gs;                // AP'nin GS_BASE'i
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

// Başka bir çekirdek çöktü (cokme.cpp): döküm bölünmesin, burada dur.
void dur_kesmesi(kesme::Cerceve&) { io::durdur(); }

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
    p->no = static_cast<uint64_t>(i);   // AP, sırasını cekirdekler[i].sira'dan okur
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
    // Uyanmadıysa yığın geri verilmez: geç uyanırsa başkasına verilmiş bir
    // yığını ezerdi. Aynı sebeple sırası (ve bloğu) da başkasına verilmez.
    return ayakta_mi(i);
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
    uint32_t sonraki = 1;
    for (int i = 0; i < kayitli; i++) {
        cekirdekler[i].madt_kimlik = m.apic_kimlik[i];
        cekirdekler[i].bsp = m.apic_kimlik[i] == bsp;
        cekirdekler[i].sira = cekirdekler[i].bsp ? 0 : sonraki++;
        bsp_bulundu |= cekirdekler[i].bsp;
    }
    if (!bsp_bulundu) cokme::panik("smp: acilis islemcisi MADT'de yok");
    yerel::bu().apic = bsp;
    yerel::bu().ayakta = true;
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
    tlb::kur();     // AP ayakta der demez vuruş hedefi olur
    kesme::isleyici_kaydet(kesme::VEKTOR_DUR, dur_kesmesi);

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

namespace {

// ---- Kilit sınaması: bütün çekirdekler aynı anda --------------------------
// AP'nin iş yuvası (smp_ap_giris'teki boşta döngüsü her tikte bakar). Görev
// dağıtımı (adım 5) gelene kadar çekirdekler arası tek iş yolu bu.
using Is = void (*)(uint32_t sira);
Is isler[acpi::CEKIRDEK_AZAMI];

// Toplam iş sabit, çekirdeklere bölünür: QEMU'da (tek iş parçacıklı TCG) bekleyen
// çekirdek dilimini dönerek harcar, iş çekirdek başına sabit olsa 8 çekirdekte
// sınama açılışı dakikalarca uzatırdı.
constexpr uint64_t ARTIRMA_TOPLAM = 20000;
constexpr uint64_t PMM_TOPLAM = 8000;
uint64_t ARTIRMA = 0, PMM_TUR = 0;     // çekirdek başına; kilit_sinama hesaplar
constexpr uint64_t IMZA_SOZCUK = 64;

kilit::Kilit sinama_kilidi{"smp sinama"};
volatile uint64_t paylasilan = 0;       // kasıtlı olarak atomik değil: oku, artır, yaz
volatile uint64_t pmm_cakisma = 0;
volatile uint64_t biten = 0;
volatile uint64_t hazir = 0;            // başlangıç engeli: herkes gelince birlikte başlanır
uint64_t katilan = 0;

// AP'ler işi kendi tiklerinde (≤ 1 ms gecikmeyle) görür; engel olmasa BSP işini
// bitirmiş olur ve döngüler hiç çakışmaz: kilitsiz sürüm de "geçerdi".
void engel(volatile uint64_t& sayac)
{
    __atomic_fetch_add(&sayac, 1, __ATOMIC_ACQ_REL);
    while (__atomic_load_n(&sayac, __ATOMIC_ACQUIRE) < katilan) __asm__ volatile("pause");
}

void sayac_yuku(uint32_t)
{
    for (uint64_t k = 0; k < ARTIRMA; k++) {
        kilit::KilitliBolge bolge(sinama_kilidi);
        // Oku-bekle-yaz: pencere bilerek geniş. QEMU (TCG) bir çeviri bloğunu
        // bölmeden çalıştırır; tek blokluk oku-artır-yaz kilitsiz de "atomik"
        // görünür ve kilitsiz sürüm sınamadan geçerdi. pause döngüsü bloğu böler.
        const uint64_t x = paylasilan;
        for (int i = 0; i < 16; i++) __asm__ volatile("pause");
        paylasilan = x + 1;
    }
}

// Aynı sayfa iki çekirdeğe birden verilirse imzalardan biri ötekini ezer.
void pmm_yuku(uint32_t sira)
{
    for (uint64_t k = 0; k < PMM_TUR; k++) {
        const uint64_t s = pmm::ayir();
        if (!s) continue;
        volatile uint64_t* p = vmm::fiz<volatile uint64_t>(s);
        const uint64_t imza = (static_cast<uint64_t>(sira) << 56) | k;
        for (uint64_t i = 0; i < IMZA_SOZCUK; i++) p[i] = imza ^ i;
        for (uint64_t i = 0; i < IMZA_SOZCUK; i++)
            if (p[i] != (imza ^ i)) {
                __atomic_fetch_add(&pmm_cakisma, 1, __ATOMIC_RELAXED);
                break;
            }
        pmm::birak(s);
    }
}

volatile uint64_t hazir2 = 0;

void yuk(uint32_t sira)
{
    engel(hazir);
    sayac_yuku(sira);
    engel(hazir2);
    pmm_yuku(sira);
    __atomic_fetch_add(&biten, 1, __ATOMIC_RELEASE);
}

void kilit_sinama(int ap)
{
    const uint64_t bos_once = pmm::bos_sayfa();
    paylasilan = 0;
    biten = 0;
    hazir = 0;
    hazir2 = 0;
    katilan = static_cast<uint64_t>(ap + 1);
    ARTIRMA = ARTIRMA_TOPLAM / katilan;
    PMM_TUR = PMM_TOPLAM / katilan;
    const uint64_t bas = zaman::ms();
    for (int i = 0; i < kayitli; i++)
        if (!cekirdekler[i].bsp && ayakta_mi(i)) __atomic_store_n(&isler[i], &yuk, __ATOMIC_RELEASE);
    yuk(0);
    const uint64_t son = zaman::ms() + 20000;
    while (__atomic_load_n(&biten, __ATOMIC_ACQUIRE) < static_cast<uint64_t>(ap + 1) && zaman::ms() < son) zaman::bekle_ms(5);

    sina("butun cekirdekler isini bitirmeli", 0, biten == static_cast<uint64_t>(ap + 1));
    if (paylasilan != ARTIRMA * (ap + 1)) {
        seri::yaz("smp sinama: kilitli sayac ");
        seri::yaz_sayi(paylasilan);
        seri::yaz(", beklenen ");
        seri::yaz_sayi(ARTIRMA * (ap + 1));
        seri::yaz("\n");
        sina("kilitli artirmada kayip olmamali", 0, false);
    }
    sina("pmm ayni sayfayi iki cekirdege vermemeli", 0, pmm_cakisma == 0);
    sina("pmm bos sayfa sayisi geri donmeli", 0, pmm::bos_sayfa() == bos_once);

    seri::yaz("kilit oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(ap + 1));
    seri::yaz(" cekirdek ayni anda: ");
    seri::yaz_sayi(paylasilan);
    seri::yaz(" kilitli artirma, kayip yok; pmm ");
    seri::yaz_sayi(static_cast<uint64_t>(ap + 1));
    seri::yaz(" x ");
    seri::yaz_sayi(PMM_TUR);
    seri::yaz(" ayir/birak, cakisma yok, bos sayfa geri dondu (");
    seri::yaz_sayi(zaman::ms() - bas);
    seri::yaz(" ms)\n");
}

// ---- TLB vurusu sınaması ----------------------------------------------------
// Bir AP sınama adresini okur (TLB'si eşlemeyi önbelleğe alır). BSP adresi başka
// bir fiziksel sayfaya taşır; AP yeniden okur. Vuruş olmasa AP eski sayfayı
// görmeyi sürdürürdü (QEMU da gerçek işlemci gibi tablo yazımını izlemez).
constexpr uint64_t SINAMA_ADRESI = 0xFFFFE00100000000;   // yığın bölgesinin ötesi, boş
constexpr uint64_t ESKI = 0x1111111111111111, YENI = 0x2222222222222222;
volatile uint64_t tlb_asama = 0;
volatile uint64_t tlb_okunan[2];

void tlb_isi(uint32_t)
{
    tlb_okunan[0] = *reinterpret_cast<volatile uint64_t*>(SINAMA_ADRESI);
    __atomic_store_n(&tlb_asama, 1, __ATOMIC_RELEASE);
    // Kesmeler açık: vuruş IPI'si burada gelir.
    while (__atomic_load_n(&tlb_asama, __ATOMIC_ACQUIRE) != 2) __asm__ volatile("pause");
    tlb_okunan[1] = *reinterpret_cast<volatile uint64_t*>(SINAMA_ADRESI);
    __atomic_store_n(&tlb_asama, 3, __ATOMIC_RELEASE);
}

// Kilitlenme tuzağı: BSP bir kilit tutarken vurur, AP aynı kilidi kesmesi
// kapalı bekliyor. AP IPI'yi alamaz; vuruşu kilit beklerken posta kutusundan
// görmeli (kilit.hpp), yoksa ikisi de sonsuza dek bekler.
void tlb_kilit_isi(uint32_t)
{
    while (__atomic_load_n(&tlb_asama, __ATOMIC_ACQUIRE) != 4) __asm__ volatile("pause");
    kilit::KilitliBolge bolge(sinama_kilidi);
    __atomic_store_n(&tlb_asama, 5, __ATOMIC_RELEASE);
}

bool asama_bekle(uint64_t n)
{
    const uint64_t son = zaman::ms() + 5000;
    while (__atomic_load_n(&tlb_asama, __ATOMIC_ACQUIRE) != n && zaman::ms() < son) zaman::bekle_ms(1);
    return tlb_asama == n;
}

void tlb_sinama()
{
    int ap = -1;
    for (int i = 0; i < kayitli && ap < 0; i++)
        if (!cekirdekler[i].bsp && ayakta_mi(i)) ap = i;
    if (ap < 0) return;

    const uint64_t eski = pmm::ayir(), yeni = pmm::ayir();
    if (!eski || !yeni) cokme::panik("smp: tlb sinamasi icin bellek yok");
    *vmm::fiz<volatile uint64_t>(eski) = ESKI;
    *vmm::fiz<volatile uint64_t>(yeni) = YENI;
    vmm::esle(SINAMA_ADRESI, eski, SAYFA, vmm::YAZILIR | vmm::CALISTIRILAMAZ);

    const uint64_t vurus_once = tlb::vurus_sayisi();
    tlb_asama = 0;
    __atomic_store_n(&isler[ap], &tlb_isi, __ATOMIC_RELEASE);
    sina("AP sinama adresini okumali", ap, asama_bekle(1) && tlb_okunan[0] == ESKI);

    if (vmm::kaldir(SINAMA_ADRESI) != eski) cokme::panik("smp: tlb sinama eslemesi kaldirilamadi");
    vmm::esle(SINAMA_ADRESI, yeni, SAYFA, vmm::YAZILIR | vmm::CALISTIRILAMAZ);
    __atomic_store_n(&tlb_asama, 2, __ATOMIC_RELEASE);
    sina("AP ikinci okumayi bitirmeli", ap, asama_bekle(3));
    if (tlb_okunan[1] != YENI) {
        seri::yaz("smp sinama: AP eski sayfayi gordu: ");
        seri::yaz_hex(tlb_okunan[1]);
        seri::yaz("\n");
        sina("vurustan sonra AP yeni sayfayi gormeli (bayat TLB)", ap, false);
    }
    sina("kaldir bir vurus yapmali", ap, tlb::vurus_sayisi() == vurus_once + 1);

    vmm::kaldir(SINAMA_ADRESI);

    vmm::esle(SINAMA_ADRESI, eski, SAYFA, vmm::YAZILIR | vmm::CALISTIRILAMAZ);
    __atomic_store_n(&isler[ap], &tlb_kilit_isi, __ATOMIC_RELEASE);
    {
        kilit::KilitliBolge bolge(sinama_kilidi);
        __atomic_store_n(&tlb_asama, 4, __ATOMIC_RELEASE);
        bekle_us(20000);                    // AP işi görüp kilidi beklemeye başlasın
        vmm::kaldir(SINAMA_ADRESI);         // AP kesmesi kapalı dönüyor: posta kutusu
    }
    sina("kilit bekleyen AP vurusu yanitlamali", ap, asama_bekle(5));

    pmm::birak(eski);
    pmm::birak(yeni);
    seri::yaz("tlb oz sinama: AP eslemeyi onbellege aldi, BSP adresi tasidi; vurustan sonra AP yeni sayfayi gordu; kilit bekleyen AP de yanitladi (");
    seri::yaz_sayi(tlb::vurus_sayisi());
    seri::yaz(" vurus)\n");
}

// ---- Görev dağıtımı sınaması (SMP adım 5b) -----------------------------------
struct Sayan {
    volatile uint64_t n = 0;
    volatile uint32_t cekirdek = 0xFFFFFFFF;
};
volatile bool sayanlar_dursun = false;

// Hiç vazgeçmez. Aynı AP'de üçü birden ilerliyorsa o AP'nin tiki halkasını
// işliyor ve önlüyor; BSP bu sırada uyurken ilerliyorlarsa gerçekten başka
// çekirdekteler.
void sayan(void* arg)
{
    auto* s = static_cast<Sayan*>(arg);
    s->cekirdek = yerel::bu().sira;
    while (!sayanlar_dursun) s->n = s->n + 1;
}

constexpr int AP_UYKU_TUR = 10;
constexpr uint64_t AP_UYKU_MS = 5;

struct ApUykucu {
    volatile uint64_t uyanis = 0;
    volatile bool erken = false;
    volatile uint32_t cekirdek = 0xFFFFFFFF;
};

// Uykudan yalnızca AP'nin kendi tiki uyandırır (uyandir, kendi halkası).
void ap_uykucu(void* arg)
{
    auto* u = static_cast<ApUykucu*>(arg);
    u->cekirdek = yerel::bu().sira;
    for (int i = 0; i < AP_UYKU_TUR; i++) {
        const uint64_t hedef = cpu::tsc() + zaman::tsc_hz() / 1000 * AP_UYKU_MS;
        gorev::uyu(hedef);
        if (cpu::tsc() < hedef) u->erken = true;
        u->uyanis = u->uyanis + 1;
    }
}

// Dürtme: AP'nin tiki kapalıyken hlt'i yalnızca bir IPI bitirebilir.
volatile uint64_t durt_asama = 0;
volatile uint32_t durt_cekirdek = 0xFFFFFFFF;

void tik_kapat(uint32_t)
{
    apic::zamanlayici_maskele(true);
    __atomic_store_n(&durt_asama, 1, __ATOMIC_RELEASE);
}

void durtulen(void*)
{
    durt_cekirdek = yerel::bu().sira;
    __atomic_store_n(&durt_asama, 2, __ATOMIC_RELEASE);
    gorev::uyu(~0ULL);              // vakti hiç gelmez: yalnızca durt uyandırır
    __atomic_store_n(&durt_asama, 3, __ATOMIC_RELEASE);
    apic::zamanlayici_maskele(false);
}

// Kilit baskısı: AP'nin halkası sürekli dönerken BSP ona görev koyar.
volatile uint64_t kisa_biten = 0;
constexpr int KISA_ADET = 200;

void vazgecen(void*)
{
    while (!sayanlar_dursun) gorev::vazgec();
}

void kisa(void*) { __atomic_fetch_add(&kisa_biten, 1, __ATOMIC_RELAXED); }

bool olmelerini_bekle(const uint64_t* kimlik, int adet, uint64_t ms)
{
    const uint64_t son = zaman::ms() + ms;
    for (;;) {
        bool yasayan = false;
        for (int i = 0; i < adet; i++) yasayan |= gorev::yasiyor_mu(kimlik[i]);
        if (!yasayan) return true;
        if (zaman::ms() >= son) return false;
        zaman::bekle_ms(1);
    }
}

bool durt_asama_bekle(uint64_t n, uint64_t ms)
{
    const uint64_t son = zaman::ms() + ms;
    while (__atomic_load_n(&durt_asama, __ATOMIC_ACQUIRE) < n && zaman::ms() < son) zaman::bekle_ms(1);
    return durt_asama >= n;
}

void gorev_sinama()
{
    int ilk = -1;
    for (int i = 0; i < kayitli && ilk < 0; i++)
        if (!cekirdekler[i].bsp && ayakta_mi(i)) ilk = i;
    if (ilk < 0) return;
    const uint32_t ilk_sira = cekirdekler[ilk].sira;
    const uint64_t yigin_once = yigin::verilen();
    const uint64_t bas = zaman::ms();

    Sayan bos;
    sina("olmayan cekirdege gorev konamamali", 0, gorev::olustur_cekirdekte("sayan", sayan, &bos, yerel::AZAMI) == 0);

    // 1. Her AP'ye bir sayan, ilk AP'ye iki fazladan.
    constexpr int SAYAN_AZAMI = acpi::CEKIRDEK_AZAMI + 2;
    Sayan sayanlar[SAYAN_AZAMI];
    uint64_t kimlik[SAYAN_AZAMI];
    uint32_t beklenen[SAYAN_AZAMI];
    int adet = 0;
    sayanlar_dursun = false;
    for (int i = 0; i < kayitli; i++) {
        if (cekirdekler[i].bsp || !ayakta_mi(i)) continue;
        beklenen[adet] = cekirdekler[i].sira;
        kimlik[adet] = gorev::olustur_cekirdekte("sayan", sayan, &sayanlar[adet], beklenen[adet]);
        sina("AP'ye gorev konabilmeli", i, kimlik[adet] != 0);
        adet++;
    }
    const int ap_adet = adet;
    for (int k = 0; k < 2; k++) {
        beklenen[adet] = ilk_sira;
        kimlik[adet] = gorev::olustur_cekirdekte("sayan", sayan, &sayanlar[adet], ilk_sira);
        sina("AP'ye gorev konabilmeli", ilk, kimlik[adet] != 0);
        adet++;
    }
    // Sabit bir pencere yetmez: QEMU'nun tek iş parçacıklı TCG'si dönen bir
    // çekirdeği 100 ms'ye kadar bırakmayabiliyor (50 ms'de bir AP'nin görevi
    // hiç başlamamıştı). Hepsi ilerleyene kadar, sınırla bekle.
    uint64_t sayilan[SAYAN_AZAMI];
    const uint64_t sayan_son = zaman::ms() + 2000;
    for (;;) {
        bool hepsi = true;
        for (int k = 0; k < adet; k++) {
            sayilan[k] = sayanlar[k].n;
            hepsi &= sayilan[k] > 0;
        }
        if (hepsi || zaman::ms() >= sayan_son) break;
        zaman::bekle_ms(5);
    }
    sayanlar_dursun = true;
    sina("sayan gorevler bitmeli", ilk, olmelerini_bekle(kimlik, adet, 2000));
    for (int k = 0; k < adet; k++) {
        sina("gorev konuldugu cekirdekte calismali", ilk, sayanlar[k].cekirdek == beklenen[k]);
        sina(k < ap_adet ? "AP'deki gorev BSP uyurken ilerlemeli"
                         : "ayni AP'deki inatci gorevler onlenmeli (AP tiki halkayi islemeli)",
             ilk, sayilan[k] > 0);
    }

    // 2. AP'de uyku: uyandıran AP'nin kendi tiki.
    ApUykucu u;
    kimlik[0] = gorev::olustur_cekirdekte("uykucu", ap_uykucu, &u, ilk_sira);
    sina("AP'ye gorev konabilmeli", ilk, kimlik[0] != 0);
    sina("AP'deki uykucu bitmeli (AP tiki uyandirmali)", ilk, olmelerini_bekle(kimlik, 1, 2000));
    sina("AP'deki uykucu her uykudan uyanmali", ilk, u.uyanis == AP_UYKU_TUR && u.cekirdek == ilk_sira);
    sina("AP'deki uykucu erken uyanmamali", ilk, !u.erken);

    // 3. Dürtme: AP'nin tiki kapalı, hlt'i yalnızca IPI bitirir. Yeni görev
    //    dürtmesiz hiç başlamaz; uyuyan görev de durt()'un IPI'si olmadan uyanmaz.
    durt_asama = 0;
    durt_cekirdek = 0xFFFFFFFF;
    __atomic_store_n(&isler[ilk], &tik_kapat, __ATOMIC_RELEASE);
    sina("AP tikini kapatmali", ilk, durt_asama_bekle(1, 1000));
    const uint64_t tik_kapali = yerel::al(ilk_sira).tik;
    zaman::bekle_ms(5);                 // AP hlt'e girsin
    kimlik[0] = gorev::olustur_cekirdekte("durtulen", durtulen, nullptr, ilk_sira);
    sina("AP'ye gorev konabilmeli", ilk, kimlik[0] != 0);
    sina("hlt'teki AP yeni gorevi durtmeyle baslatmali", ilk, durt_asama_bekle(2, 1000));
    sina("durtme sinamasinda AP tiki kapali kalmali", ilk, yerel::al(ilk_sira).tik == tik_kapali);
    // Görev uyumadan önceki dürtme boşa gider: uyanana kadar her ms dürt.
    const uint64_t son = zaman::ms() + 1000;
    while (__atomic_load_n(&durt_asama, __ATOMIC_ACQUIRE) < 3 && zaman::ms() < son) {
        gorev::durt(kimlik[0]);
        zaman::bekle_ms(1);
    }
    sina("baska cekirdekte uyuyan gorev durt() ile uyanmali", ilk, durt_asama == 3 && durt_cekirdek == ilk_sira);
    sina("durtulen gorev bitmeli", ilk, olmelerini_bekle(kimlik, 1, 1000));
    const uint64_t tik_acik = yerel::al(ilk_sira).tik;
    zaman::bekle_ms(10);
    sina("AP tiki yeniden akmali", ilk, yerel::al(ilk_sira).tik > tik_acik);

    // 4. Kilit baskısı: AP'de iki görev durmadan vazgeçerken (halka her an
    //    değişiyor) BSP aynı halkaya kısa görevler koyar.
    kisa_biten = 0;
    sayanlar_dursun = false;
    for (int k = 0; k < 2; k++) {
        kimlik[k] = gorev::olustur_cekirdekte("vazgecen", vazgecen, nullptr, ilk_sira);
        sina("AP'ye gorev konabilmeli", ilk, kimlik[k] != 0);
    }
    for (int k = 0; k < KISA_ADET; k++)
        sina("AP'ye kisa gorev konabilmeli", ilk, gorev::olustur_cekirdekte("kisa", kisa, nullptr, ilk_sira) != 0);
    const uint64_t kisa_son = zaman::ms() + 5000;
    while (__atomic_load_n(&kisa_biten, __ATOMIC_RELAXED) < KISA_ADET && zaman::ms() < kisa_son) zaman::bekle_ms(1);
    sayanlar_dursun = true;
    sina("vazgecen gorevler bitmeli", ilk, olmelerini_bekle(kimlik, 2, 2000));
    if (kisa_biten != KISA_ADET) {
        seri::yaz("smp sinama: kisa gorev ");
        seri::yaz_sayi(kisa_biten);
        seri::yaz(" / ");
        seri::yaz_sayi(KISA_ADET);
        seri::yaz("\n");
        sina("donen halkaya konan her gorev calismali", ilk, false);
    }

    // 5. Biten görevlerin yığınlarını kendi çekirdekleri gömer: biraz sürebilir.
    const uint64_t yigin_son = zaman::ms() + 1000;
    while (yigin::verilen() != yigin_once && zaman::ms() < yigin_son) zaman::bekle_ms(1);
    sina("AP'de biten gorevlerin yiginlari geri donmeli", ilk, yigin::verilen() == yigin_once);

    seri::yaz("gorev dagitimi oz sinama: ");
    seri::yaz_sayi(static_cast<uint64_t>(ap_adet));
    seri::yaz(" AP'de gorev kendi cekirdeginde calisti, BSP uyurken ilerledi; ilk AP'de 3 inatci gorev onlendi; AP'de ");
    seri::yaz_sayi(AP_UYKU_TUR);
    seri::yaz(" x ");
    seri::yaz_sayi(AP_UYKU_MS);
    seri::yaz(" ms uyku; tik kapaliyken durtme IPI'si yeni gorevi baslatti ve uyuyani uyandirdi; donen halkaya ");
    seri::yaz_sayi(KISA_ADET);
    seri::yaz(" gorev kondu, hepsi calisti; yiginlar geri dondu (");
    seri::yaz_sayi(zaman::ms() - bas);
    seri::yaz(" ms)\n");
}

} // namespace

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
        const yerel::Veri& v = yerel::al(c.sira);
        sina("GS_BASE kendi blogunu gostermeli", i, c.gs == reinterpret_cast<uint64_t>(&v) && v.oz == &v);
        sina("blok sirasi ve APIC kimligi tutmali", i, v.sira == c.sira && v.apic == c.apic);
        sina("kendi TSS'i yuklu olmali", i, c.tr == gdt::TSS);
        sina("TSS BSP'ninkinden ayri olmali", i, &v.tss != &yerel::bu().tss);
        for (int j = 0; j < i; j++)
            sina("iki cekirdek ayni APIC kimligini okudu", i, cekirdekler[j].bsp || !ayakta_mi(j) || cekirdekler[j].apic != c.apic);
    }
    sina("ayakta sayisi tutmali", ap, ap + 1 == uyanan);
    sina("BSP sirasi 0 olmali", 0, yerel::bu().sira == 0 && yerel::gs_tabani() == reinterpret_cast<uint64_t>(&yerel::bu()));

    // Her AP kendi APIC zamanlayıcısıyla kesme alıyor mu? 30 ms'de ~30 tik.
    uint64_t once[acpi::CEKIRDEK_AZAMI];
    for (int i = 0; i < kayitli; i++) once[i] = yerel::al(cekirdekler[i].sira).tik;
    zaman::bekle_ms(30);
    int tikleyen = 0;
    for (int i = 0; i < kayitli; i++) {
        const Cekirdek& c = cekirdekler[i];
        if (c.bsp || !ayakta_mi(i)) continue;
        const uint64_t fark = yerel::al(c.sira).tik - once[i];
        sina("AP'nin kendi zamanlayici tiki ilerlemeli", i, fark > 0);
        tikleyen++;
    }
    seri::yaz("smp oz sinama: ");
    if (!ap) {
        seri::yaz("tek cekirdek, sinanacak AP yok\n");
        return;
    }
    seri::yaz_sayi(static_cast<uint64_t>(ap));
    seri::yaz(" AP ayakta; APIC kimligi, CR0/CR3/CR4, EFER ve PAT BSP ile ayni; her birinin kendi GS blogu ve TSS'i var, ");
    seri::yaz_sayi(static_cast<uint64_t>(tikleyen));
    seri::yaz(" AP kendi tikini sayiyor\n");
    kilit_sinama(ap);
    tlb_sinama();
    gorev_sinama();
}

} // namespace smp

// trambolin.S buraya trambolin PML4'üyle gelir; kimlik eşlemesi yalnızca orada.
// Sırası rdi'de. Seri porta yazmaz (yazım kilidi görev düzeyinde, çekirdekler
// arası değil) ve panik etmez: bulduğunu kaydına yazar, BSP sınar.
extern "C" [[noreturn]] void smp_ap_giris(uint64_t no)
{
    using namespace smp;
    Cekirdek& c = cekirdekler[no];
    cpu::cr3_yaz(vmm::cekirdek_koku());
    yerel::kur(c.sira);
    gdt::kur();
    kesme::yukle();

    cpu::msr_yaz(cpu::MSR_PAT, bsp_yaz.pat);
    cpu::msr_yaz(cpu::MSR_EFER, cpu::msr_oku(cpu::MSR_EFER) | bsp_yaz.efer);
    cpu::cr4_yaz(bsp_yaz.cr4);
    cpu::cr0_yaz(bsp_yaz.cr0);
    apic::ap_kur();

    c.apic = apic::kimlik();
    yerel::bu().apic = c.apic;
    __asm__ volatile("str %0" : "=r"(c.tr));
    c.gs = yerel::gs_tabani();
    c.apic_taban = apic::kendi_taban();
    c.cr3 = cpu::cr3();
    c.y = oku();
    __atomic_store_n(&yerel::bu().ayakta, true, __ATOMIC_RELEASE);
    __atomic_store_n(&c.ayakta, true, __ATOMIC_RELEASE);

    // Açılış akışı bu çekirdeğin kök görevi ("bosta") olur: halkasına görev
    // konabilir. Zamanlayıcı ondan sonra: tik halkayı işler.
    gorev::ap_kur();
    zaman::ap_kur();
    __asm__ volatile("sti" ::: "memory");
    // Boşta döngüsü: hazır görev varsa ona geçer, yoksa tik ya da dürtme IPI'si
    // gelene kadar hlt. Her uyanışta sınamaların iş yuvasına da bakar.
    for (;;) {
        if (Is is = __atomic_load_n(&isler[no], __ATOMIC_ACQUIRE)) {
            __atomic_store_n(&isler[no], nullptr, __ATOMIC_RELAXED);
            is(c.sira);
        }
        gorev::bosta_bekle();
    }
}

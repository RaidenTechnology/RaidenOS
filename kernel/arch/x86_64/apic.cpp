#include "apic.hpp"
#include "cpu.hpp"
#include "io.hpp"
#include "kesme.hpp"
#include "../../bellek/sanal.hpp"
#include "../../cokme.hpp"
#include "../../surucu/seri.hpp"

namespace apic {

namespace {

constexpr uint32_t MSR_APIC_TABANI = 0x1B;
constexpr uint64_t MSR_APIC_ACIK   = 1ULL << 11;

// Yazmaç ofsetleri (Intel SDM Cilt 3, 11.4.1). Her yazmaç 16 bayt aralıklı,
// yalnızca ilk 32 biti anlamlı ve tek seferde 32 bit erişilmeli.
enum : uint32_t {
    KIMLIK          = 0x020,
    SURUM           = 0x030,
    TPR             = 0x080,    // öncelik eşiği: altındaki kesmeler bekletilir
    EOI             = 0x0B0,
    SVR             = 0x0F0,    // sahte kesme vektörü + APIC yazılım açma biti
    ICR_ALT         = 0x300,    // IPI komutu; yazılınca gönderilir
    ICR_UST         = 0x310,    // IPI hedefi (bit 31:24)
    LVT_ZAMANLAYICI = 0x320,
    LVT_HATA        = 0x370,
    ILK_SAYAC       = 0x380,
    GUNCEL_SAYAC    = 0x390,
    BOLEN           = 0x3E0,
};

constexpr uint32_t MASKELI   = 1u << 16;
constexpr uint32_t PERIYODIK = 1u << 17;
constexpr uint32_t SVR_ACIK  = 1u << 8;
constexpr uint32_t BOLEN_16  = 0x3;
constexpr uint32_t ICR_BEKLIYOR = 1u << 12;     // teslim edilmedi
constexpr uint32_t ICR_INIT     = 0x5u << 8 | 1u << 14;     // INIT, seviye: assert
constexpr uint32_t ICR_SIPI     = 0x6u << 8 | 1u << 14;     // başlangıç IPI'si
constexpr uint64_t TABAN_MASKE  = 0x000FFFFFFFFFF000;

uint64_t bsp_taban = 0;

volatile uint32_t* yazmaclar = nullptr;

uint32_t oku(uint32_t ofs) { return yazmaclar[ofs / 4]; }
void yaz(uint32_t ofs, uint32_t deger) { yazmaclar[ofs / 4] = deger; }

// 8259'u yeniden numaralandır (ICW1–4) ve bütün hatlarını maskele. Maskeli
// olsa bile numaralandırmak şart: varsayılan vektörleri (8–15) istisnalarla
// çakışır ve PIC maskeye rağmen sahte IRQ7/15 üretebilir.
void pic_kapat()
{
    io::outb(0x20, 0x11);                               // ICW1: başlat, ICW4 gelecek
    io::outb(0xA0, 0x11);
    io::outb(0x21, kesme::VEKTOR_PIC_TABANI);           // ICW2: vektör tabanı
    io::outb(0xA1, kesme::VEKTOR_PIC_TABANI + 8);
    io::outb(0x21, 0x04);                               // ICW3: köle, efendinin IRQ2'sinde
    io::outb(0xA1, 0x02);
    io::outb(0x21, 0x01);                               // ICW4: 8086 kipi
    io::outb(0xA1, 0x01);
    io::outb(0x21, 0xFF);                               // bütün hatlar maskeli
    io::outb(0xA1, 0xFF);
}

// Sahte kesmelere EOI gönderilmez: denetleyici onları "işlemde" saymaz.
void sahte_kesme(kesme::Cerceve&) {}

} // namespace

void kur()
{
    if (!(cpu::cpuid(1).edx & (1u << 9))) cokme::panik("apic: islemcide yerel APIC yok");

    pic_kapat();
    kesme::isleyici_kaydet(kesme::VEKTOR_PIC_TABANI + 7, sahte_kesme);
    kesme::isleyici_kaydet(kesme::VEKTOR_PIC_TABANI + 15, sahte_kesme);
    kesme::isleyici_kaydet(kesme::VEKTOR_APIC_SAHTE, sahte_kesme);

    const uint64_t msr = cpu::msr_oku(MSR_APIC_TABANI);
    const uint64_t taban = msr & TABAN_MASKE;
    bsp_taban = taban;
    cpu::msr_yaz(MSR_APIC_TABANI, msr | MSR_APIC_ACIK);

    // Aygıt yazmacı: önbelleğe alınırsa okumalar bayat, yazmalar gecikmeli olur.
    vmm::esle(vmm::HHDM_TABAN + taban, taban, 4096, vmm::YAZILIR | vmm::CALISTIRILAMAZ | vmm::ONBELLEKSIZ);
    yazmaclar = vmm::fiz<volatile uint32_t>(taban);

    yaz(TPR, 0);
    yaz(LVT_ZAMANLAYICI, MASKELI);
    yaz(LVT_HATA, MASKELI);
    yaz(SVR, SVR_ACIK | kesme::VEKTOR_APIC_SAHTE);

    seri::yaz("Yerel APIC: kimlik ");
    seri::yaz_sayi(kimlik());
    seri::yaz(", surum ");
    seri::yaz_hex(oku(SURUM) & 0xFF);
    seri::yaz(" @ ");
    seri::yaz_hex(taban);
    seri::yaz("; 8259 PIC kapatildi.\n");
}

void eoi() { yaz(EOI, 0); }

uint32_t kimlik() { return oku(KIMLIK) >> 24; }

uint64_t taban() { return bsp_taban; }
uint64_t kendi_taban() { return cpu::msr_oku(MSR_APIC_TABANI) & TABAN_MASKE; }

void ap_kur()
{
    cpu::msr_yaz(MSR_APIC_TABANI, cpu::msr_oku(MSR_APIC_TABANI) | MSR_APIC_ACIK);
    yaz(TPR, 0);
    yaz(LVT_ZAMANLAYICI, MASKELI);
    yaz(LVT_HATA, MASKELI);
    yaz(SVR, SVR_ACIK | kesme::VEKTOR_APIC_SAHTE);
}

namespace {

// ICR iki yazmaç: araya kesme girip başka bir IPI hedefi yazarsa yanlış
// çekirdeğe giderdi. Kesmesiz bölge yeter: aynı adreste her çekirdek kendi
// APIC'ini (ve kendi ICR'ını) görür, çekirdekler birbirinin ICR'ını ezemez.
void ipi(uint8_t hedef, uint32_t komut)
{
    cpu::KesmesizBolge bolge;
    yaz(ICR_UST, static_cast<uint32_t>(hedef) << 24);
    yaz(ICR_ALT, komut);
    while (oku(ICR_ALT) & ICR_BEKLIYOR) __asm__ volatile("pause");
}

} // namespace

void init_gonder(uint8_t hedef) { ipi(hedef, ICR_INIT); }
void sipi_gonder(uint8_t hedef, uint8_t sayfa) { ipi(hedef, ICR_SIPI | sayfa); }
// Kısaltma 11 (bit 19:18): hedef alanı yok sayılır. INIT bekleyen (uyandırılmamış)
// çekirdekler sabit teslimli IPI'yi yok sayar.
void ipi_digerlerine(uint8_t vektor) { ipi(0, 0x3u << 18 | 1u << 14 | vektor); }
void ipi_gonder(uint8_t hedef, uint8_t vektor) { ipi(hedef, 1u << 14 | vektor); }

void zamanlayici_maskele(bool maskeli)
{
    const uint32_t lvt = oku(LVT_ZAMANLAYICI);
    yaz(LVT_ZAMANLAYICI, maskeli ? lvt | MASKELI : lvt & ~MASKELI);
}

void sayac_tek_atis(uint32_t baslangic)
{
    yaz(BOLEN, BOLEN_16);
    yaz(LVT_ZAMANLAYICI, MASKELI);      // sayar ama kesme üretmez
    yaz(ILK_SAYAC, baslangic);
}

uint32_t sayac_oku() { return oku(GUNCEL_SAYAC); }

void periyodik_baslat(uint8_t vektor, uint32_t baslangic)
{
    yaz(BOLEN, BOLEN_16);
    yaz(LVT_ZAMANLAYICI, vektor | PERIYODIK);
    yaz(ILK_SAYAC, baslangic);
}

} // namespace apic

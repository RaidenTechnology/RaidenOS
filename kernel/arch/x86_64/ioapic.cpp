#include "ioapic.hpp"
#include "apic.hpp"
#include "cpu.hpp"
#include "io.hpp"
#include "kesme.hpp"
#include "../../acpi.hpp"
#include "../../bellek/sanal.hpp"
#include "../../cokme.hpp"
#include "../../surucu/seri.hpp"
#include "../../zaman.hpp"

namespace ioapic {

namespace {

// Dolaylı yazmaç indeksleri (82093AA Tablo 3-1).
enum : uint8_t {
    SURUM = 0x01,           // bit 23:16 = son girdi indeksi (girdi sayısı - 1)
    TABLO = 0x10,           // girdi n: düşük yarı 0x10 + 2n, yüksek yarı 0x11 + 2n
};

// Yönlendirme girdisinin düşük yarısı (82093AA §3.2.4).
constexpr uint32_t ALCAKTA_ETKIN = 1u << 13;
constexpr uint32_t SEVIYE        = 1u << 15;
constexpr uint32_t MASKELI       = 1u << 16;

struct Denetleyici {
    volatile uint32_t* yazmac;  // [0] = IOREGSEL (+0x00), [4] = IOWIN (+0x10)
    uint32_t gsi_tabani;
    uint32_t girdi_sayisi;
};

Denetleyici denetleyiciler[acpi::IOAPIC_AZAMI];
int adet = 0;

// İndeks ile veri ayrı yazmaçlarda: arada bir kesme işleyicisi de I/O
// APIC'e dokunursa indeks değişir. İkisi tek kesmesiz bölgede.
uint32_t oku(Denetleyici& d, uint8_t indeks)
{
    cpu::KesmesizBolge bolge;
    d.yazmac[0] = indeks;
    return d.yazmac[4];
}

void yaz(Denetleyici& d, uint8_t indeks, uint32_t deger)
{
    cpu::KesmesizBolge bolge;
    d.yazmac[0] = indeks;
    d.yazmac[4] = deger;
}

// ISO bayrağı (MPS INTI, ACPI 6.4 Tablo 5.26) → yönlendirme girdisinin
// kutup (bit 13) ve tetik (bit 15) bitleri.
//   bit 1:0 kutup: 00 veri yoluna uygun, 01 yüksekte etkin, 10 ayrılmış, 11 alçakta etkin
//   bit 3:2 tetik: 00 veri yoluna uygun, 01 kenar,          10 ayrılmış, 11 seviye
// ISA'da "veri yoluna uygun" = yüksekte etkin, kenar tetikli; yani 00 ile
// 01 aynı sonucu verir. Ayrılmış değer firmware hatasıdır: tahminle açılan
// bir hat ya hiç gelmez ya da durmadan tetiklenir, o yüzden panik.
uint32_t kutup_tetik_bitleri(uint16_t bayrak)
{
    const uint16_t kutup = bayrak & 0x3, tetik = (bayrak >> 2) & 0x3;
    if (kutup == 0x2 || tetik == 0x2) cokme::panik("ioapic: ISO bayraginda ayrilmis kutup/tetik degeri");
    return (kutup == 0x3 ? ALCAKTA_ETKIN : 0) | (tetik == 0x3 ? SEVIYE : 0);
}

struct Yon {
    Denetleyici* d;
    uint32_t girdi;         // denetleyicideki girdi indeksi
    uint32_t bitler;        // kutup + tetik
};

Yon isa_coz(uint8_t irq)
{
    uint32_t gsi = irq;
    uint16_t bayrak = 0;
    const acpi::Madt& m = acpi::madt();
    for (int i = 0; i < m.iso_sayisi; i++)
        if (m.iso[i].kaynak == irq) {
            gsi = m.iso[i].gsi;
            bayrak = m.iso[i].bayrak;
        }
    for (int i = 0; i < adet; i++) {
        Denetleyici& d = denetleyiciler[i];
        if (gsi >= d.gsi_tabani && gsi < d.gsi_tabani + d.girdi_sayisi)
            return {&d, gsi - d.gsi_tabani, kutup_tetik_bitleri(bayrak)};
    }
    cokme::panik("ioapic: GSI'yi tasiyan I/O APIC yok");
}

// Önce yüksek yarı (hedef), sonra düşük yarı: maske düşük yarıda, girdi
// ancak hedefi yazıldıktan sonra açılmış olur.
void girdi_yaz(Denetleyici& d, uint32_t girdi, uint32_t dusuk, uint8_t hedef_apic)
{
    yaz(d, static_cast<uint8_t>(TABLO + 2 * girdi + 1), static_cast<uint32_t>(hedef_apic) << 24);
    yaz(d, static_cast<uint8_t>(TABLO + 2 * girdi), dusuk);
}

} // namespace

void kur()
{
    const acpi::Madt& m = acpi::madt();
    uint32_t toplam = 0;
    for (int i = 0; i < m.ioapic_sayisi; i++) {
        const uint64_t taban = m.ioapic[i].adres;
        if (taban & 0xFFF) cokme::panik("ioapic: MMIO adresi sayfa hizali degil");
        vmm::esle(vmm::HHDM_TABAN + taban, taban, 4096, vmm::YAZILIR | vmm::CALISTIRILAMAZ | vmm::ONBELLEKSIZ);
        Denetleyici& d = denetleyiciler[adet++];
        d.yazmac = vmm::fiz<volatile uint32_t>(taban);
        d.gsi_tabani = m.ioapic[i].gsi_tabani;
        d.girdi_sayisi = ((oku(d, SURUM) >> 16) & 0xFF) + 1;
        // Firmware bir şeyi açık bırakmış olabilir: hepsi maskeli başlar.
        for (uint32_t g = 0; g < d.girdi_sayisi; g++) girdi_yaz(d, g, MASKELI, 0);
        toplam += d.girdi_sayisi;
    }

    seri::yaz("I/O APIC  : ");
    seri::yaz_sayi(adet);
    seri::yaz(" denetleyici, ");
    seri::yaz_sayi(toplam);
    seri::yaz(" giris (GSI ");
    seri::yaz_sayi(denetleyiciler[0].gsi_tabani);
    seri::yaz("-");
    seri::yaz_sayi(denetleyiciler[0].gsi_tabani + denetleyiciler[0].girdi_sayisi - 1);
    seri::yaz(") @ ");
    seri::yaz_hex(m.ioapic[0].adres);
    seri::yaz("; hepsi maskeli\n");
}

void isa_ac(uint8_t irq)
{
    const Yon y = isa_coz(irq);
    const uint32_t vektor = kesme::VEKTOR_ISA_TABANI + irq;
    girdi_yaz(*y.d, y.girdi, vektor | y.bitler, static_cast<uint8_t>(apic::kimlik()));
}

void isa_maskele(uint8_t irq)
{
    const Yon y = isa_coz(irq);
    girdi_yaz(*y.d, y.girdi, MASKELI, 0);
}

namespace {

constexpr uint8_t PIT_IRQ = 0;
volatile uint64_t pit_kesmesi = 0;
volatile uint64_t pit_kesme_tsc = 0;

void pit_isleyici(kesme::Cerceve&)
{
    pit_kesmesi = pit_kesmesi + 1;
    pit_kesme_tsc = cpu::tsc();
    apic::eoi();
}

// PIT kanal 0, kip 0: sayaç sıfıra varınca çıkış yükselir → IRQ0'da tek
// bir yükselen kenar. Kip yazılınca çıkış düşer; her çağrı yeni bir kenar.
void pit0_tek_atis(uint32_t mikrosaniye)
{
    const uint32_t sayac = static_cast<uint32_t>(1193182ULL * mikrosaniye / 1000000);
    io::outb(0x43, 0x30);                               // kanal 0, düşük+yüksek bayt, kip 0
    io::outb(0x40, static_cast<uint8_t>(sayac));
    io::outb(0x40, static_cast<uint8_t>(sayac >> 8));
}

// En çok 100 ms içinde PIT kesmesi geldi mi?
bool pit_bekle(uint64_t once)
{
    for (int i = 0; i < 20 && pit_kesmesi == once; i++) zaman::bekle_ms(5);
    return pit_kesmesi != once;
}

} // namespace

void oz_sinama()
{
    if (!cpu::kesmeler_acik()) cokme::panik("ioapic oz sinama: kesmeler kapali");

    // 1. Bayrak çözümü: QEMU'nun yayınladığı 0x0D (seviye, yüksekte) dahil.
    struct { uint16_t bayrak; uint32_t beklenen; } const ornek[] = {
        {0x0, 0},                               // ISA varsayılanı: yüksekte, kenar
        {0x5, 0},                               // açıkça yüksekte, kenar
        {0xD, SEVIYE},                          // QEMU IRQ 5/9/10/11
        {0x7, ALCAKTA_ETKIN},
        {0xF, ALCAKTA_ETKIN | SEVIYE},
        {0xC, SEVIYE},                          // kutup veri yoluna uygun, tetik seviye
    };
    for (const auto& o : ornek)
        if (kutup_tetik_bitleri(o.bayrak) != o.beklenen) cokme::panik("ioapic oz sinama: ISO bayragi yanlis cozuldu");

    // 2. PIT kanal 0 → ISA IRQ0 → (QEMU'da GSI 2) → vektör 0x40.
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + PIT_IRQ, pit_isleyici);
    // Önce PIT, sonra giriş: firmware kanal 0'ı periyodik bırakmış olabilir;
    // kip yazmak onu durdurur, açılan girişe yalnızca bizim kenarımız düşer.
    const Yon y = isa_coz(PIT_IRQ);
    uint64_t once = pit_kesmesi;
    const uint64_t basla = cpu::tsc();
    pit0_tek_atis(10000);
    isa_ac(PIT_IRQ);
    if (!pit_bekle(once)) cokme::panik("ioapic oz sinama: PIT kesmesi I/O APIC'ten gelmedi");
    const uint64_t gecikme_us = (pit_kesme_tsc - basla) * 1000000 / zaman::tsc_hz();
    if (pit_kesmesi - once != 1) cokme::panik("ioapic oz sinama: tek atista birden cok kesme geldi");

    // 3. Maskeliyken aynı kenar gelmemeli.
    isa_maskele(PIT_IRQ);
    once = pit_kesmesi;
    pit0_tek_atis(10000);
    if (pit_bekle(once)) cokme::panik("ioapic oz sinama: maskeli giris kesme uretti");
    kesme::isleyici_kaydet(kesme::VEKTOR_ISA_TABANI + PIT_IRQ, nullptr);

    seri::yaz("ioapic oz sinama: ISO bayraklari dogru cozuldu; PIT IRQ0 -> GSI ");
    seri::yaz_sayi(y.d->gsi_tabani + y.girdi);
    seri::yaz(" -> vektor ");
    seri::yaz_hex(kesme::VEKTOR_ISA_TABANI + PIT_IRQ);
    seri::yaz(", 10 ms'lik tek atis ");
    seri::yaz_sayi(gecikme_us / 1000);
    seri::yaz(".");
    seri::yaz_sayi(gecikme_us / 100 % 10);
    seri::yaz(" ms'de geldi; maskeliyken gelmedi.\n");
}

} // namespace ioapic

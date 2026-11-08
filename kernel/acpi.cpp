#include "acpi.hpp"
#include "bellek/sanal.hpp"
#include "cokme.hpp"
#include "surucu/seri.hpp"

namespace acpi {

namespace {

constexpr uint64_t SAYFA = 4096;
struct [[gnu::packed]] Rsdp {
    char imza[8];
    uint8_t toplam;
    char oem[6];
    uint8_t surum;
    uint32_t rsdt;
    uint32_t uzunluk;
    uint64_t xsdt;
    uint8_t uzun_toplam;
    uint8_t _ayrilmis[3];
};
static_assert(sizeof(Rsdp) == 36);

struct [[gnu::packed]] Baslik {
    char imza[4];
    uint32_t uzunluk;
    uint8_t surum;
    uint8_t toplam;
    char oem[6];
    char oem_tablo[8];
    uint32_t oem_surum;
    uint32_t yaratici;
    uint32_t yaratici_surum;
};
static_assert(sizeof(Baslik) == 36);

enum : uint8_t {
    YEREL_APIC        = 0,
    G_IOAPIC          = 1,
    KAYNAK_YENIDEN    = 2,
    YEREL_APIC_ADRESI = 5,
};
Madt bilgi;
template <typename T>
const T* goster(uint64_t fiziksel, uint64_t boyut)
{
    for (uint64_t s = fiziksel & ~(SAYFA - 1); s < fiziksel + boyut; s += SAYFA) {
        uint64_t f, b;
        if (!vmm::cevir(vmm::HHDM_TABAN + s, f, b)) vmm::esle(vmm::HHDM_TABAN + s, s, SAYFA, vmm::CALISTIRILAMAZ);
    }
    return vmm::fiz<const T>(fiziksel);
}
bool toplam_dogru(const void* p, uint64_t boyut)
{
    uint8_t t = 0;
    for (uint64_t i = 0; i < boyut; i++) t += static_cast<const uint8_t*>(p)[i];
    return t == 0;
}
bool imza_mi(const char* a, const char* b, int n)
{
    for (int i = 0; i < n; i++)
        if (a[i] != b[i]) return false;
    return true;
}
const Baslik* tablo_ac(uint64_t fiziksel)
{
    const Baslik* b = goster<Baslik>(fiziksel, sizeof(Baslik));
    if (b->uzunluk < sizeof(Baslik)) cokme::panik("acpi: tablo uzunlugu basliktan kisa");
    b = goster<Baslik>(fiziksel, b->uzunluk);
    if (!toplam_dogru(b, b->uzunluk)) cokme::panik("acpi: tablo saglama toplami hatali");
    return b;
}
const Baslik* tablo_bul(const Baslik* kok, int girdi_boyu, const char* imza)
{
    const uint64_t adet = (kok->uzunluk - sizeof(Baslik)) / girdi_boyu;
    const auto* girdiler = reinterpret_cast<const uint8_t*>(kok) + sizeof(Baslik);
    for (uint64_t i = 0; i < adet; i++) {
        uint64_t adres = 0;
        __builtin_memcpy(&adres, girdiler + i * girdi_boyu, girdi_boyu);
        const Baslik* b = goster<Baslik>(adres, sizeof(Baslik));
        if (imza_mi(b->imza, imza, 4)) return tablo_ac(adres);
    }
    return nullptr;
}
void madt_oku(const Baslik* t)
{
    const auto* p = reinterpret_cast<const uint8_t*>(t);
    uint32_t yerel_apic = 0, bayraklar = 0;
    __builtin_memcpy(&yerel_apic, p + 36, 4);
    __builtin_memcpy(&bayraklar, p + 40, 4);
    bilgi.yerel_apic = yerel_apic;
    bilgi.cift_8259 = bayraklar & 1;
    for (uint32_t ofs = 44; ofs + 2 <= t->uzunluk;) {
        const uint8_t tur = p[ofs], boy = p[ofs + 1];
        if (boy < 2 || ofs + boy > t->uzunluk) cokme::panik("acpi: MADT girdisi bozuk");
        const uint8_t* g = p + ofs;
        switch (tur) {
        case YEREL_APIC: {
            uint32_t bayrak = 0;
            __builtin_memcpy(&bayrak, g + 4, 4);
            if (!(bayrak & 1)) break;
            if (bilgi.cekirdek_sayisi < CEKIRDEK_AZAMI) bilgi.apic_kimlik[bilgi.cekirdek_sayisi] = g[3];
            bilgi.cekirdek_sayisi++;
            break;
        }
        case G_IOAPIC: {
            if (bilgi.ioapic_sayisi == IOAPIC_AZAMI) cokme::panik("acpi: I/O APIC sayisi IOAPIC_AZAMI'yi asti");
            IoApic& io = bilgi.ioapic[bilgi.ioapic_sayisi++];
            uint32_t adres = 0;
            io.kimlik = g[2];
            __builtin_memcpy(&adres, g + 4, 4);
            __builtin_memcpy(&io.gsi_tabani, g + 8, 4);
            io.adres = adres;
            break;
        }
        case KAYNAK_YENIDEN: {
            if (g[2] != 0) break;
            if (bilgi.iso_sayisi == ISO_AZAMI) cokme::panik("acpi: ISO sayisi ISO_AZAMI'yi asti");
            Iso& iso = bilgi.iso[bilgi.iso_sayisi++];
            iso.kaynak = g[3];
            __builtin_memcpy(&iso.gsi, g + 4, 4);
            __builtin_memcpy(&iso.bayrak, g + 8, 2);
            break;
        }
        case YEREL_APIC_ADRESI:
            __builtin_memcpy(&bilgi.yerel_apic, g + 4, 8);
            break;
        default:
            break;
        }
        ofs += boy;
    }
}

}

void kur(uint64_t rsdp_fiziksel)
{
    if (!rsdp_fiziksel) cokme::panik("acpi: yukleyici RSDP vermedi");
    const Rsdp* r = goster<Rsdp>(rsdp_fiziksel, 20);
    if (!imza_mi(r->imza, "RSD PTR ", 8) || !toplam_dogru(r, 20)) cokme::panik("acpi: RSDP imzasi ya da saglamasi hatali");
    const Baslik* kok;
    int girdi_boyu;
    if (r->surum >= 2) {
        r = goster<Rsdp>(rsdp_fiziksel, sizeof(Rsdp));
        if (!toplam_dogru(r, sizeof(Rsdp))) cokme::panik("acpi: RSDP uzun saglamasi hatali");
    }
    if (r->surum >= 2 && r->xsdt) {
        kok = tablo_ac(r->xsdt);
        girdi_boyu = 8;
        if (!imza_mi(kok->imza, "XSDT", 4)) cokme::panik("acpi: XSDT imzasi hatali");
    } else {
        kok = tablo_ac(r->rsdt);
        girdi_boyu = 4;
        if (!imza_mi(kok->imza, "RSDT", 4)) cokme::panik("acpi: RSDT imzasi hatali");
    }
    const Baslik* m = tablo_bul(kok, girdi_boyu, "APIC");
    if (!m) cokme::panik("acpi: MADT bulunamadi");
    madt_oku(m);
    if (!bilgi.ioapic_sayisi) cokme::panik("acpi: MADT'de I/O APIC yok");
    seri::yaz("ACPI      : ");
    seri::yaz(girdi_boyu == 8 ? "XSDT" : "RSDT");
    seri::yaz(", MADT: ");
    seri::yaz_sayi(bilgi.cekirdek_sayisi);
    seri::yaz(" cekirdek, ");
    seri::yaz_sayi(bilgi.ioapic_sayisi);
    seri::yaz(" I/O APIC, ");
    seri::yaz_sayi(bilgi.iso_sayisi);
    seri::yaz(" ISA yeniden eslemesi");
    if (bilgi.cekirdek_sayisi > CEKIRDEK_AZAMI) seri::yaz(" (UYARI: CEKIRDEK_AZAMI'dan fazlasi kaydedilmedi)");
    seri::yaz("\n");
    for (int i = 0; i < bilgi.iso_sayisi; i++) {
        seri::yaz("  ISA IRQ ");
        seri::yaz_sayi(bilgi.iso[i].kaynak);
        seri::yaz(" -> GSI ");
        seri::yaz_sayi(bilgi.iso[i].gsi);
        seri::yaz(", bayrak ");
        seri::yaz_hex(bilgi.iso[i].bayrak);
        seri::yaz("\n");
    }
}
const Madt& madt() { return bilgi; }

}

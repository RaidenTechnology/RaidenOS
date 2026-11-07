#pragma once

#include <stdint.h>

// ACPI tabloları: firmware'in donanımı tarif ettiği bellek içi listeler.
//
// Zincir: RSDP (yükleyici verir) → XSDT (ya da eski RSDT) → imzasıyla
// bulunan tablolar. Şimdilik yalnızca MADT ("APIC") okunur: işlemcilerin
// yerel APIC kimlikleri, I/O APIC'ler ve ISA kesmelerinin GSI'ye yeniden
// eşlemeleri (Interrupt Source Override). Kaynak: ACPI 6.4 §5.2.5–5.2.12.
//
// Tablolar ACPI_RECLAIM belleğinde; okunanlar buraya kopyalanır, böylece
// o bellek ileride pmm'e verilebilir.
namespace acpi {

constexpr int CEKIRDEK_AZAMI = 8;   // fazlası kaydedilmez ve uyandırılmaz, yalnızca sayılır
constexpr int IOAPIC_AZAMI   = 4;
constexpr int ISO_AZAMI      = 16;

struct IoApic {
    uint8_t kimlik;
    uint64_t adres;         // fiziksel MMIO tabanı
    uint32_t gsi_tabani;    // ilk girdisinin genel sistem kesmesi numarası
};

// "ISA kaynak IRQ'su artık şu GSI'de, şu kutup/tetikle."
struct Iso {
    uint8_t kaynak;         // ISA IRQ (0–15)
    uint32_t gsi;
    uint16_t bayrak;        // MPS INTI: bit 1:0 kutup, bit 3:2 tetik
};

struct Madt {
    uint64_t yerel_apic;    // yerel APIC fiziksel adresi
    bool cift_8259;         // PCAT_COMPAT: makinede 8259 da var
    int cekirdek_sayisi;    // açık (enabled) işlemciler, CEKIRDEK_AZAMI'yı aşabilir
    uint8_t apic_kimlik[CEKIRDEK_AZAMI];
    int ioapic_sayisi;
    IoApic ioapic[IOAPIC_AZAMI];
    int iso_sayisi;
    Iso iso[ISO_AZAMI];
};

// RSDP'den MADT'ye kadar okur, sağlama toplamlarını denetler; tablo yoksa
// ya da bozuksa panik. vmm::kur()'dan sonra (tablolar HHDM'den okunur).
void kur(uint64_t rsdp_fiziksel);

const Madt& madt();

} // namespace acpi

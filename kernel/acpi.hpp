#pragma once
#include <stdint.h>

namespace acpi {

constexpr int CEKIRDEK_AZAMI = 8;
constexpr int IOAPIC_AZAMI   = 4;
constexpr int ISO_AZAMI      = 16;
struct IoApic {
    uint8_t kimlik;
    uint64_t adres;
    uint32_t gsi_tabani;
};
struct Iso {
    uint8_t kaynak;
    uint32_t gsi;
    uint16_t bayrak;
};
struct Madt {
    uint64_t yerel_apic;
    bool cift_8259;
    int cekirdek_sayisi;
    uint8_t apic_kimlik[CEKIRDEK_AZAMI];
    int ioapic_sayisi;
    IoApic ioapic[IOAPIC_AZAMI];
    int iso_sayisi;
    Iso iso[ISO_AZAMI];
};
void kur(uint64_t rsdp_fiziksel);
const Madt& madt();

}

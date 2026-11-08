#pragma once
#include <stdint.h>

namespace apic {

void kur();
void eoi();
uint32_t kimlik();
uint64_t taban();
uint64_t kendi_taban();
void ap_kur();
void init_gonder(uint8_t hedef);
void sipi_gonder(uint8_t hedef, uint8_t sayfa);
void ipi_digerlerine(uint8_t vektor);
void ipi_gonder(uint8_t hedef, uint8_t vektor);
void zamanlayici_maskele(bool maskeli);
void sayac_tek_atis(uint32_t baslangic);
uint32_t sayac_oku();
void periyodik_baslat(uint8_t vektor, uint32_t baslangic);

}

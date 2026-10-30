#pragma once

#include <stdint.h>

// Yerel APIC: her çekirdeğin kendi kesme denetleyicisi ve zamanlayıcısı.
//
// Eski 8259 PIC'in yerini alır. kur() PIC'i yeniden numaralandırıp bütün
// hatlarını maskeler, APIC'i açar ve yazmaçlarını önbelleksiz (UC) eşler.
// Aygıt kesmelerini APIC'e yönlendiren I/O APIC ayrı bir adım (ACPI MADT).
namespace apic {

void kur();

// Kesmenin işlendiğini bildirir; çağrılmazsa aynı ve daha düşük öncelikli
// kesmeler bir daha gelmez.
void eoi();

uint32_t kimlik();

// Zamanlayıcı sayacı bölen 16 ile çalışır. Frekansı makineye göre değişir,
// bu yüzden zaman.cpp onu önce tek atışla PIT'e karşı ölçer.
void sayac_tek_atis(uint32_t baslangic);
uint32_t sayac_oku();
void periyodik_baslat(uint8_t vektor, uint32_t baslangic);

} // namespace apic

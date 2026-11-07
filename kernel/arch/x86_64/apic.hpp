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

// Yazmaçların fiziksel tabanı: kur()'da BSP'nin MSR'ından okunan / bu
// çekirdeğin MSR'ında yazan (AP öz sınaması ikisini karşılaştırır).
uint64_t taban();
uint64_t kendi_taban();

// AP'de: kendi APIC'ini açar (MSR + SVR), zamanlayıcı ve hata LVT'leri maskeli.
// Yazmaç eşlemesi BSP'ninki: her çekirdek aynı fiziksel adreste kendi APIC'ini görür.
void ap_kur();

// İşlemciler arası kesme (IPI), Intel SDM Cilt 3, 10.6.1. Teslim edilene kadar bekler.
void init_gonder(uint8_t hedef);                  // INIT: hedef bekleme (wait-for-SIPI) kipine
void sipi_gonder(uint8_t hedef, uint8_t sayfa);   // başlangıç: CS:IP = sayfa*0x100:0
void ipi_digerlerine(uint8_t vektor);              // sabit teslim, "kendim hariç herkes" kısaltması
void ipi_gonder(uint8_t hedef, uint8_t vektor);    // sabit teslim, tek çekirdeğe (fiziksel hedef)

// Bu çekirdeğin periyodik zamanlayıcısı sayar ama kesme vermez (true) ya da
// yeniden verir (false). Sınamalar için: hlt'i yalnızca IPI bitirsin.
void zamanlayici_maskele(bool maskeli);

// Zamanlayıcı sayacı bölen 16 ile çalışır. Frekansı makineye göre değişir,
// bu yüzden zaman.cpp onu önce tek atışla PIT'e karşı ölçer.
void sayac_tek_atis(uint32_t baslangic);
uint32_t sayac_oku();
void periyodik_baslat(uint8_t vektor, uint32_t baslangic);

} // namespace apic

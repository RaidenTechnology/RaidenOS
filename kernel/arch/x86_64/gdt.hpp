#pragma once
#include <stdint.h>

namespace gdt {

constexpr uint16_t CEKIRDEK_KOD   = 0x08;
constexpr uint16_t CEKIRDEK_VERI  = 0x10;
constexpr uint16_t KULLANICI_VERI = 0x18 | 3;
constexpr uint16_t KULLANICI_KOD  = 0x20 | 3;
constexpr uint16_t TSS            = 0x28;
constexpr uint8_t IST_CIFT_HATA = 1;
void kur();
void cekirdek_yigini_kur(uint64_t ust);

}

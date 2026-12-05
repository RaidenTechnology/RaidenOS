#pragma once
#include <stdint.h>

namespace kart {

void kur();
bool var();
bool ac(uint64_t sahip);
void kapat(uint64_t sahip);
bool sahip_mi(uint64_t sahip);
uint32_t al(uint8_t* hedef, uint32_t azami, uint64_t& tasan);
uint32_t gonder(const uint8_t* veri, uint32_t boy, uint64_t bitis_tsc);
struct Durum {
    bool var, acik;
    uint64_t alinan, gonderilen, halkada, tasan, donanim;
};
Durum durum();
void oz_sinama();

}

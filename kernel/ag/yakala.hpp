#pragma once
#include <stdint.h>

namespace yakala {

constexpr uint32_t CERCEVE_AZAMI = 1514;
struct Cerceve {
    uint64_t zaman_ms;
    uint16_t boy;
    bool giden;
    uint32_t onceki_kayip;
    uint8_t veri[CERCEVE_AZAMI];
};
bool ac(uint64_t sahip);
void kapat(uint64_t sahip);
bool sahip_mi(uint64_t sahip);
void ekle(bool giden, const uint8_t* cerceve, uint32_t boy);
bool al(uint64_t sahip, Cerceve& c, uint32_t& kayip);
void oz_sinama();

}

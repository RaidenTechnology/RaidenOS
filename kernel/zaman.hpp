#pragma once
#include <stdint.h>

namespace zaman {

constexpr uint32_t HZ = 1000;
void kur();
uint64_t tik();
uint64_t tsc_hz();
void ap_kur();
uint64_t ms();
void bekle_ms(uint64_t sure);
void oz_sinama();

#if defined(RAIDEN_TEST_KESMEPANIK)
void kesmede_panik_kur();
#endif

}

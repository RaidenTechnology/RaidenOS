#pragma once
#include <stdint.h>

namespace rastgele {

enum class Kaynak : uint8_t { Zayif = 0, Rdrand = 1, Rdseed = 2 };
void kur();
void doldur(void* hedef, uint64_t boy);
uint32_t u32();
Kaynak kaynak();
void olay(uint64_t deger);
void oz_sinama();

}

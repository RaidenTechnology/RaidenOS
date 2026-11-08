#pragma once
#include <stddef.h>
#include <stdint.h>

namespace obek {

constexpr uint64_t TABAN = 0xFFFFC00000000000;
constexpr uint64_t SON   = 0xFFFFE00000000000;
void* ayir(size_t boyut);
void birak(void* p);
uint64_t eslenen_sayfa();
void oz_sinama();

}

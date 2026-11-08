#pragma once
#include <stdint.h>

namespace yigin {

constexpr uint64_t TABAN       = 0xFFFFE00000000000;
constexpr uint64_t YUVA        = 64 * 1024;
constexpr uint64_t YUVA_SAYISI = 4096;
constexpr uint64_t SON         = TABAN + YUVA * YUVA_SAYISI;
constexpr uint64_t VARSAYILAN  = 16 * 1024;
constexpr uint64_t AZAMI       = YUVA - 4096;
struct Yigin {
    uint64_t alt;
    uint64_t ust;
};
Yigin ayir(uint64_t boyut = VARSAYILAN);
void birak(const Yigin& y);

enum class Konum {
    DISARIDA,
    YIGIN,
    KORUMA,
    BOS_YUVA,
};
Konum konum(uint64_t adres, Yigin& y);
uint64_t verilen();
void oz_sinama();

}

#pragma once
#include <stdint.h>

namespace fare {

enum : uint8_t {
    SOL = 1 << 0,
    SAG = 1 << 1,
    ORTA = 1 << 2,
};
struct Olay {
    int16_t dx;
    int16_t dy;
    int8_t tekerlek;
    uint8_t dugmeler;
};
bool kur();
bool var();
bool oku(Olay& o);
void birikim(int32_t& dx, int32_t& dy);
int32_t tekerlek();
uint8_t dugmeler(uint8_t& basilan);
uint64_t kayip();
void oz_sinama();
void durum_yaz();

}

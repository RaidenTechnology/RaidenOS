#pragma once
#include <stdint.h>

namespace klavye {

enum : uint8_t {
    SHIFT = 1 << 0,
    CTRL  = 1 << 1,
    ALT   = 1 << 2,
    ALTGR = 1 << 3,
    CAPS  = 1 << 4,
};
enum : uint16_t {
    TUS_YUKARI = 0x148,
    TUS_SOL    = 0x14B,
    TUS_SAG    = 0x14D,
    TUS_ASAGI  = 0x150,
    TUS_SIL    = 0x153,
};
struct Olay {
    uint32_t karakter;
    uint16_t tus;
    bool basildi;
    uint8_t degistirici;
};
struct Kilitler {
    bool var, num, caps, kaydirma;
    uint8_t led_onay, led_maske;
    uint32_t olu;
};
bool kur();
Kilitler kilitler();
bool oku(Olay& o);
uint8_t anlik_degistirici();
uint64_t kayip();
uint32_t yazilabilir(uint32_t i);
void oz_sinama();

}

#pragma once
#include <stdint.h>
#include "../../boot/bootinfo.h"

namespace pci {

enum class BarTuru : uint8_t { Yok, GirisCikis, Bellek32, Bellek64 };
struct Bar {
    uint64_t taban;
    uint64_t boyut;
    BarTuru tur;
    bool onbellekli;
};
struct Aygit {
    uint8_t veri_yolu, aygit, islev;
    uint16_t satici, kimlik;
    uint8_t sinif, alt_sinif, arayuz;
    uint16_t komut;
    uint8_t bar_adet;
    Bar bar[6];
};
void kur();
void oz_sinama(const BootFramebuffer& ekran);
uint32_t adet();
const Aygit& aygit(uint32_t i);
uint8_t oku8(const Aygit& a, uint8_t ofs);
uint16_t oku16(const Aygit& a, uint8_t ofs);
uint32_t oku32(const Aygit& a, uint8_t ofs);
void yaz16(const Aygit& a, uint8_t ofs, uint16_t deger);
uint8_t yetenek_bul(const Aygit& a, uint8_t id, uint8_t onceki = 0);
void efendi_ac(const Aygit& a);
volatile uint8_t* bar_esle(const Aygit& a, uint8_t i);

}

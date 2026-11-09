#pragma once
#include <stdint.h>
#include "../arch/x86_64/io.hpp"
#include "../zaman.hpp"

namespace i8042 {

constexpr uint16_t VERI = 0x60;
constexpr uint16_t DURUM = 0x64;
constexpr uint8_t CIKIS_DOLU = 1 << 0;
constexpr uint8_t GIRIS_DOLU = 1 << 1;
constexpr uint8_t IKINCI_PORT = 1 << 5;
constexpr uint8_t YAP_IRQ1 = 1 << 0;
constexpr uint8_t YAP_IRQ12 = 1 << 1;
constexpr uint8_t YAP_PORT1_KAPALI = 1 << 4;
constexpr uint8_t YAP_PORT2_KAPALI = 1 << 5;
constexpr uint8_t YAP_CEVIRI = 1 << 6;
constexpr uint64_t ZAMAN_ASIMI_MS = 50;
constexpr uint64_t SIFIRLAMA_MS = 1000;
inline bool yazilabilir()
{
    const uint64_t son = zaman::ms() + ZAMAN_ASIMI_MS;
    while (io::inb(DURUM) & GIRIS_DOLU)
        if (zaman::ms() > son) return false;
    return true;
}
inline bool komut(uint8_t k)
{
    if (!yazilabilir()) return false;
    io::outb(DURUM, k);
    return true;
}
inline bool veri_yaz(uint8_t b)
{
    if (!yazilabilir()) return false;
    io::outb(VERI, b);
    return true;
}
inline bool veri_oku(uint8_t& b, uint64_t sure_ms = ZAMAN_ASIMI_MS)
{
    const uint64_t son = zaman::ms() + sure_ms;
    while (!(io::inb(DURUM) & CIKIS_DOLU))
        if (zaman::ms() > son) return false;
    b = io::inb(VERI);
    return true;
}
inline bool yapilandirma_yaz(uint8_t y) { return komut(0x60) && veri_yaz(y); }

}

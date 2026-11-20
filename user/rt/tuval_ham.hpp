#pragma once
#include <stdint.h>

namespace tuval {

#include "../../kernel/gosteri/yazi.inc"

struct Tuval {
    uint32_t* p;
    uint32_t g, v, k;
};

inline uint32_t harf_eni(const Tuval& t) { return (YAZI_G + 1) * t.k; }
inline uint32_t satir_boyu(const Tuval& t) { return (YAZI_Y + 2) * t.k; }

inline uint32_t utf8(const char*& s)
{
    const auto b = [&](int i) { return static_cast<uint32_t>(static_cast<uint8_t>(s[i])); };
    const uint32_t c = b(0);
    if (c < 0x80) {
        s++;
        return c;
    }
    uint32_t kod = '?', n = 1;
    if ((c & 0xE0) == 0xC0 && (b(1) & 0xC0) == 0x80) {
        kod = (c & 0x1F) << 6 | (b(1) & 0x3F);
        n = 2;
    } else if ((c & 0xF0) == 0xE0 && (b(1) & 0xC0) == 0x80 && (b(2) & 0xC0) == 0x80) {
        kod = (c & 0x0F) << 12 | (b(1) & 0x3F) << 6 | (b(2) & 0x3F);
        n = 3;
    } else if ((c & 0xF8) == 0xF0 && (b(1) & 0xC0) == 0x80 && (b(2) & 0xC0) == 0x80 && (b(3) & 0xC0) == 0x80) {
        kod = (c & 0x07) << 18 | (b(1) & 0x3F) << 12 | (b(2) & 0x3F) << 6 | (b(3) & 0x3F);
        n = 4;
    }
    s += n;
    return kod;
}

inline const uint8_t* glif(uint32_t kod)
{
    if (kod >= YAZI_ASCII_ILK && kod <= YAZI_ASCII_SON) return YAZI_ASCII[kod - YAZI_ASCII_ILK];
    for (const auto& g : YAZI_EK)
        if (g.kod == kod) return g.satir;
    return YAZI_ASCII['?' - YAZI_ASCII_ILK];
}

inline void kutu(Tuval& t, uint32_t x, uint32_t y, uint32_t g, uint32_t v, uint32_t rgb)
{
    for (uint32_t r = y; r < y + v && r < t.v; r++)
        for (uint32_t c = x; c < x + g && c < t.g; c++) t.p[r * t.g + c] = rgb;
}

inline void harf(Tuval& t, uint32_t x, uint32_t y, uint32_t kod, uint32_t rgb)
{
    const uint8_t* g = glif(kod);
    for (uint32_t r = 0; r < YAZI_Y * t.k; r++) {
        const uint32_t sy = y + t.k + r;
        if (sy >= t.v) break;
        for (uint32_t c = 0; c < YAZI_G * t.k; c++)
            if (x + c < t.g && g[r / t.k] >> (YAZI_G - 1 - c / t.k) & 1) t.p[sy * t.g + x + c] = rgb;
    }
}

inline uint32_t harf_sayisi(const char* s)
{
    uint32_t n = 0;
    while (*s) {
        utf8(s);
        n++;
    }
    return n;
}

inline uint32_t yazi(Tuval& t, uint32_t x, uint32_t y, const char* s, uint32_t rgb, uint32_t sinir)
{
    const uint32_t hg = harf_eni(t), n = harf_sayisi(s), sigan = sinir > x ? (sinir - x) / hg : 0;
    for (uint32_t i = 0; *s && i < sigan; i++) {
        const uint32_t kod = utf8(s);
        harf(t, x, y, i + 1 == sigan && n > sigan ? '~' : kod, rgb);
        x += hg;
    }
    return x;
}

}

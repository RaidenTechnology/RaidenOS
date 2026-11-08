#pragma once
#include <stdint.h>

namespace cozucu {

enum Yazmac { RAX = 0, RDX = 1, RBX = 3, RBP = 6, RSP = 7, R12 = 12, R13, R14, R15, RIP = 16, YAZMAC_ADET };
enum Kod {
    KOD_YIGIN_BITTI = 5,
    KOD_YAKALAYICI_VAR = 6,
    KOD_KUR = 7,
    KOD_DEVAM = 8,
    KOD_HATA = 9,
};
enum Eylem { EYLEM_ARA = 1, EYLEM_TEMIZLE = 2, EYLEM_YAKALAYICI_CERCEVESI = 4 };
struct IstisnaBasligi {
    uint64_t sinif;
    void (*temizle)(int, IstisnaBasligi*);
    uint64_t ozel1, ozel2;
} __attribute__((aligned(16)));
struct Baglam {
    uint64_t y[YAZMAC_ADET];
    uint64_t islev_bas;
    const uint8_t* lsda;
};
using Kisilik = Kod (*)(int surum, int eylem, uint64_t sinif, IstisnaBasligi*, Baglam*);
template <typename T>
inline T ham_oku(const uint8_t*& p)
{
    T d;
    __builtin_memcpy(&d, p, sizeof d);
    p += sizeof d;
    return d;
}
inline uint64_t uleb(const uint8_t*& p)
{
    uint64_t d = 0;
    unsigned kayma = 0;
    uint8_t b;
    do {
        b = *p++;
        if (kayma < 64) d |= static_cast<uint64_t>(b & 0x7F) << kayma;
        kayma += 7;
    } while (b & 0x80);
    return d;
}
inline int64_t sleb(const uint8_t*& p)
{
    int64_t d = 0;
    unsigned kayma = 0;
    uint8_t b;
    do {
        b = *p++;
        if (kayma < 64) d |= static_cast<int64_t>(static_cast<uint64_t>(b & 0x7F) << kayma);
        kayma += 7;
    } while (b & 0x80);
    if (kayma < 64 && (b & 0x40)) d |= -(static_cast<int64_t>(1) << kayma);
    return d;
}

}

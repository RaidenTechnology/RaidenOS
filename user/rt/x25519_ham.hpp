#pragma once
#include "kripto_ortak.hpp"

namespace kripto {

namespace x25519_ic {

using U128 = unsigned __int128;
constexpr uint64_t M51 = (1ull << 51) - 1;

struct Alan {
    uint64_t l[5];
};

inline void yukle(Alan& f, const uint8_t* b)
{
    const uint64_t t0 = oku64(b), t1 = oku64(b + 8), t2 = oku64(b + 16), t3 = oku64(b + 24);
    f.l[0] = t0 & M51;
    f.l[1] = (t0 >> 51 | t1 << 13) & M51;
    f.l[2] = (t1 >> 38 | t2 << 26) & M51;
    f.l[3] = (t2 >> 25 | t3 << 39) & M51;
    f.l[4] = t3 >> 12 & M51;
}

inline void topla(Alan& h, const Alan& f, const Alan& g)
{
    for (int i = 0; i < 5; i++) h.l[i] = f.l[i] + g.l[i];
}

inline void cikar(Alan& h, const Alan& f, const Alan& g)
{
    h.l[0] = f.l[0] + 0x1FFFFFFFFFFFB4 - g.l[0];
    for (int i = 1; i < 5; i++) h.l[i] = f.l[i] + 0x1FFFFFFFFFFFFC - g.l[i];
}

inline void tasi(Alan& h, U128 r0, U128 r1, U128 r2, U128 r3, U128 r4)
{
    r1 += r0 >> 51;
    r2 += r1 >> 51;
    r3 += r2 >> 51;
    r4 += r3 >> 51;
    const U128 t0 = (r0 & M51) + (r4 >> 51) * 19;
    h.l[0] = static_cast<uint64_t>(t0) & M51;
    h.l[1] = (static_cast<uint64_t>(r1) & M51) + static_cast<uint64_t>(t0 >> 51);
    h.l[2] = static_cast<uint64_t>(r2) & M51;
    h.l[3] = static_cast<uint64_t>(r3) & M51;
    h.l[4] = static_cast<uint64_t>(r4) & M51;
}

inline void carp(Alan& h, const Alan& f, const Alan& g)
{
    const uint64_t f0 = f.l[0], f1 = f.l[1], f2 = f.l[2], f3 = f.l[3], f4 = f.l[4];
    const uint64_t g0 = g.l[0], g1 = g.l[1], g2 = g.l[2], g3 = g.l[3], g4 = g.l[4];
    const uint64_t g1_19 = g1 * 19, g2_19 = g2 * 19, g3_19 = g3 * 19, g4_19 = g4 * 19;
    const U128 r0 = static_cast<U128>(f0) * g0 + static_cast<U128>(f1) * g4_19 + static_cast<U128>(f2) * g3_19 + static_cast<U128>(f3) * g2_19 + static_cast<U128>(f4) * g1_19;
    const U128 r1 = static_cast<U128>(f0) * g1 + static_cast<U128>(f1) * g0 + static_cast<U128>(f2) * g4_19 + static_cast<U128>(f3) * g3_19 + static_cast<U128>(f4) * g2_19;
    const U128 r2 = static_cast<U128>(f0) * g2 + static_cast<U128>(f1) * g1 + static_cast<U128>(f2) * g0 + static_cast<U128>(f3) * g4_19 + static_cast<U128>(f4) * g3_19;
    const U128 r3 = static_cast<U128>(f0) * g3 + static_cast<U128>(f1) * g2 + static_cast<U128>(f2) * g1 + static_cast<U128>(f3) * g0 + static_cast<U128>(f4) * g4_19;
    const U128 r4 = static_cast<U128>(f0) * g4 + static_cast<U128>(f1) * g3 + static_cast<U128>(f2) * g2 + static_cast<U128>(f3) * g1 + static_cast<U128>(f4) * g0;
    tasi(h, r0, r1, r2, r3, r4);
}

inline void kare(Alan& h, const Alan& f, int kez = 1)
{
    h = f;
    while (kez-- > 0) carp(h, h, h);
}

inline void kucuk_carp(Alan& h, const Alan& f, uint64_t k)
{
    tasi(h, static_cast<U128>(f.l[0]) * k, static_cast<U128>(f.l[1]) * k, static_cast<U128>(f.l[2]) * k, static_cast<U128>(f.l[3]) * k, static_cast<U128>(f.l[4]) * k);
}

inline void tersi(Alan& cikti, const Alan& z)
{
    Alan z2, z9, z11, a, b, c, t;
    kare(z2, z);
    kare(t, z2, 2);
    carp(z9, t, z);
    carp(z11, z9, z2);
    kare(t, z11);
    carp(a, t, z9);
    kare(t, a, 5);
    carp(a, t, a);
    kare(t, a, 10);
    carp(b, t, a);
    kare(t, b, 20);
    carp(t, t, b);
    kare(t, t, 10);
    carp(b, t, a);
    kare(t, b, 50);
    carp(c, t, b);
    kare(t, c, 100);
    carp(t, t, c);
    kare(t, t, 50);
    carp(t, t, b);
    kare(t, t, 5);
    carp(cikti, t, z11);
}

inline void bayta(uint8_t* b, const Alan& f)
{
    uint64_t t[5] = {f.l[0], f.l[1], f.l[2], f.l[3], f.l[4]};
    const auto dongu = [&t](bool sar) {
        for (int i = 0; i < 4; i++) {
            t[i + 1] += t[i] >> 51;
            t[i] &= M51;
        }
        if (sar) {
            t[0] += 19 * (t[4] >> 51);
            t[4] &= M51;
        }
    };
    dongu(true);
    dongu(true);
    t[0] += 19;
    dongu(true);
    t[0] += (1ull << 51) - 19;
    for (int i = 1; i < 5; i++) t[i] += (1ull << 51) - 1;
    dongu(false);
    t[4] &= M51;
    yaz64(b, t[0] | t[1] << 51);
    yaz64(b + 8, t[1] >> 13 | t[2] << 38);
    yaz64(b + 16, t[2] >> 26 | t[3] << 25);
    yaz64(b + 24, t[3] >> 39 | t[4] << 12);
    sil(t, sizeof t);
}

inline void takas(Alan& a, Alan& b, uint64_t bit)
{
    const uint64_t maske = 0 - bit;
    for (int i = 0; i < 5; i++) {
        const uint64_t x = maske & (a.l[i] ^ b.l[i]);
        a.l[i] ^= x;
        b.l[i] ^= x;
    }
}

}

constexpr uint32_t X25519_BOY = 32;

inline bool x25519(uint8_t* cikti, const uint8_t* gizli, const uint8_t* nokta)
{
    using namespace x25519_ic;
    uint8_t k[32];
    for (int i = 0; i < 32; i++) k[i] = gizli[i];
    k[0] &= 248;
    k[31] &= 127;
    k[31] |= 64;
    Alan x1, x2 = {{1, 0, 0, 0, 0}}, z2 = {{0, 0, 0, 0, 0}}, x3, z3 = {{1, 0, 0, 0, 0}};
    yukle(x1, nokta);
    x3 = x1;
    uint64_t takas_biti = 0;
    Alan a, aa, b, bb, e, c, d, da, cb;
    for (int t = 254; t >= 0; t--) {
        const uint64_t bit = k[t >> 3] >> (t & 7) & 1;
        takas_biti ^= bit;
        takas(x2, x3, takas_biti);
        takas(z2, z3, takas_biti);
        takas_biti = bit;
        topla(a, x2, z2);
        kare(aa, a);
        cikar(b, x2, z2);
        kare(bb, b);
        cikar(e, aa, bb);
        topla(c, x3, z3);
        cikar(d, x3, z3);
        carp(da, d, a);
        carp(cb, c, b);
        topla(x3, da, cb);
        kare(x3, x3);
        cikar(z3, da, cb);
        kare(z3, z3);
        carp(z3, z3, x1);
        carp(x2, aa, bb);
        kucuk_carp(z2, e, 121665);
        topla(z2, z2, aa);
        carp(z2, z2, e);
    }
    takas(x2, x3, takas_biti);
    takas(z2, z3, takas_biti);
    tersi(z2, z2);
    carp(x2, x2, z2);
    bayta(cikti, x2);
    uint8_t fark = 0;
    for (int i = 0; i < 32; i++) fark |= cikti[i];
    sil(k, sizeof k);
    sil(&x2, sizeof x2);
    sil(&z2, sizeof z2);
    sil(&x3, sizeof x3);
    sil(&z3, sizeof z3);
    sil(&a, sizeof a);
    sil(&aa, sizeof aa);
    sil(&b, sizeof b);
    sil(&bb, sizeof bb);
    sil(&e, sizeof e);
    sil(&c, sizeof c);
    sil(&d, sizeof d);
    sil(&da, sizeof da);
    sil(&cb, sizeof cb);
    return fark != 0;
}

inline bool x25519_acik(uint8_t* acik, const uint8_t* gizli)
{
    static constexpr uint8_t TABAN[32] = {9};
    return x25519(acik, gizli, TABAN);
}

}

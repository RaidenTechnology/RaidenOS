#pragma once
#include "hmac_ham.hpp"

namespace kripto {

namespace p256_ic {

using U128 = unsigned __int128;

struct Mod {
    uint64_t m[4];
    uint64_t ters;
    uint64_t bir[4];
    uint64_t r2[4];
};

constexpr uint64_t ekle_tas(uint64_t a, uint64_t b, uint64_t& c)
{
    const U128 t = static_cast<U128>(a) + b + c;
    c = static_cast<uint64_t>(t >> 64);
    return static_cast<uint64_t>(t);
}

constexpr uint64_t cikar_odunc(uint64_t a, uint64_t b, uint64_t& o)
{
    const U128 t = static_cast<U128>(a) - b - o;
    o = static_cast<uint64_t>(t >> 64) & 1;
    return static_cast<uint64_t>(t);
}

constexpr void sec(uint64_t* h, const uint64_t* a, const uint64_t* b, uint64_t maske)
{
    for (int i = 0; i < 4; i++) h[i] = (a[i] & maske) | (b[i] & ~maske);
}

constexpr void topla(uint64_t* h, const uint64_t* a, const uint64_t* b, const Mod& M)
{
    uint64_t t[4] = {}, u[4] = {}, c = 0, o = 0;
    for (int i = 0; i < 4; i++) t[i] = ekle_tas(a[i], b[i], c);
    for (int i = 0; i < 4; i++) u[i] = cikar_odunc(t[i], M.m[i], o);
    sec(h, u, t, 0 - (c | (o ^ 1)));
}

constexpr void cikar(uint64_t* h, const uint64_t* a, const uint64_t* b, const Mod& M)
{
    uint64_t t[4] = {}, u[4] = {}, o = 0, c = 0;
    for (int i = 0; i < 4; i++) t[i] = cikar_odunc(a[i], b[i], o);
    for (int i = 0; i < 4; i++) u[i] = ekle_tas(t[i], M.m[i], c);
    sec(h, u, t, 0 - o);
}

constexpr void carp(uint64_t* h, const uint64_t* a, const uint64_t* b, const Mod& M)
{
    uint64_t t[6] = {};
    for (int i = 0; i < 4; i++) {
        uint64_t c = 0;
        for (int j = 0; j < 4; j++) {
            const U128 x = static_cast<U128>(a[j]) * b[i] + t[j] + c;
            t[j] = static_cast<uint64_t>(x);
            c = static_cast<uint64_t>(x >> 64);
        }
        U128 x = static_cast<U128>(t[4]) + c;
        t[4] = static_cast<uint64_t>(x);
        t[5] = static_cast<uint64_t>(x >> 64);
        const uint64_t k = t[0] * M.ters;
        x = static_cast<U128>(k) * M.m[0] + t[0];
        c = static_cast<uint64_t>(x >> 64);
        for (int j = 1; j < 4; j++) {
            x = static_cast<U128>(k) * M.m[j] + t[j] + c;
            t[j - 1] = static_cast<uint64_t>(x);
            c = static_cast<uint64_t>(x >> 64);
        }
        x = static_cast<U128>(t[4]) + c;
        t[3] = static_cast<uint64_t>(x);
        t[4] = t[5] + static_cast<uint64_t>(x >> 64);
    }
    uint64_t u[4] = {}, o = 0;
    for (int i = 0; i < 4; i++) u[i] = cikar_odunc(t[i], M.m[i], o);
    sec(h, u, t, 0 - (t[4] | (o ^ 1)));
}

constexpr Mod kur(uint64_t m0, uint64_t m1, uint64_t m2, uint64_t m3)
{
    Mod M{{m0, m1, m2, m3}, 0, {}, {}};
    uint64_t t = 1;
    for (int i = 0; i < 6; i++) t *= 2 - m0 * t;
    M.ters = 0 - t;
    const uint64_t sifir[4] = {};
    uint64_t o = 0;
    for (int i = 0; i < 4; i++) M.bir[i] = cikar_odunc(sifir[i], M.m[i], o);
    uint64_t r[4] = {M.bir[0], M.bir[1], M.bir[2], M.bir[3]};
    for (int i = 0; i < 256; i++) topla(r, r, r, M);
    for (int i = 0; i < 4; i++) M.r2[i] = r[i];
    return M;
}

inline constexpr Mod ALAN = kur(0xFFFFFFFFFFFFFFFF, 0x00000000FFFFFFFF, 0x0000000000000000, 0xFFFFFFFF00000001);
inline constexpr Mod SAYI = kur(0xF3B9CAC2FC632551, 0xBCE6FAADA7179E84, 0xFFFFFFFFFFFFFFFF, 0xFFFFFFFF00000000);

struct Egri {
    uint64_t gx[4], gy[4], b[4];
};

constexpr Egri egri_kur()
{
    Egri e{{0xF4A13945D898C296, 0x77037D812DEB33A0, 0xF8BCE6E563A440F2, 0x6B17D1F2E12C4247},
           {0xCBB6406837BF51F5, 0x2BCE33576B315ECE, 0x8EE7EB4A7C0F9E16, 0x4FE342E2FE1A7F9B},
           {0x3BCE3C3E27D2604B, 0x651D06B0CC53B0F6, 0xB3EBBD55769886BC, 0x5AC635D8AA3A93E7}};
    carp(e.gx, e.gx, ALAN.r2, ALAN);
    carp(e.gy, e.gy, ALAN.r2, ALAN);
    carp(e.b, e.b, ALAN.r2, ALAN);
    return e;
}

inline constexpr Egri EGRI = egri_kur();

inline void oku_be(uint64_t* h, const uint8_t* b)
{
    for (int i = 0; i < 4; i++) {
        uint64_t v = 0;
        for (int j = 0; j < 8; j++) v = v << 8 | b[8 * (3 - i) + j];
        h[i] = v;
    }
}

inline void yaz_be(uint8_t* b, const uint64_t* h)
{
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 8; j++) b[8 * (3 - i) + j] = static_cast<uint8_t>(h[i] >> (56 - 8 * j));
}

inline uint64_t kucuk(const uint64_t* a, const uint64_t* m)
{
    uint64_t o = 0;
    for (int i = 0; i < 4; i++) cikar_odunc(a[i], m[i], o);
    return o;
}

inline uint64_t sifir_mi(const uint64_t* a)
{
    const uint64_t v = a[0] | a[1] | a[2] | a[3];
    return ((v | (0 - v)) >> 63) ^ 1;
}

inline void indirge(uint64_t* a, const Mod& M)
{
    uint64_t u[4], o = 0;
    for (int i = 0; i < 4; i++) u[i] = cikar_odunc(a[i], M.m[i], o);
    sec(a, u, a, 0 - (o ^ 1));
}

inline bool gecerli(const uint64_t* d) { return (kucuk(d, SAYI.m) & (sifir_mi(d) ^ 1)) != 0; }

inline void ters(uint64_t* h, const uint64_t* a, const Mod& M)
{
    const uint64_t e[4] = {M.m[0] - 2, M.m[1], M.m[2], M.m[3]};
    uint64_t t[4] = {M.bir[0], M.bir[1], M.bir[2], M.bir[3]};
    for (int i = 255; i >= 0; i--) {
        carp(t, t, t, M);
        if (e[i >> 6] >> (i & 63) & 1) carp(t, t, a, M);
    }
    for (int i = 0; i < 4; i++) h[i] = t[i];
    sil(t, sizeof t);
}

struct Nokta {
    uint64_t x[4], y[4], z[4];
};

inline void ekle(Nokta& r, const Nokta& p, const Nokta& q)
{
    const auto C = [](uint64_t* h, const uint64_t* a, const uint64_t* b) { carp(h, a, b, ALAN); };
    const auto T = [](uint64_t* h, const uint64_t* a, const uint64_t* b) { topla(h, a, b, ALAN); };
    const auto E = [](uint64_t* h, const uint64_t* a, const uint64_t* b) { cikar(h, a, b, ALAN); };
    uint64_t t0[4], t1[4], t2[4], t3[4], t4[4], x3[4], y3[4], z3[4];
    C(t0, p.x, q.x);
    C(t1, p.y, q.y);
    C(t2, p.z, q.z);
    T(t3, p.x, p.y);
    T(t4, q.x, q.y);
    C(t3, t3, t4);
    T(t4, t0, t1);
    E(t3, t3, t4);
    T(t4, p.y, p.z);
    T(x3, q.y, q.z);
    C(t4, t4, x3);
    T(x3, t1, t2);
    E(t4, t4, x3);
    T(x3, p.x, p.z);
    T(y3, q.x, q.z);
    C(x3, x3, y3);
    T(y3, t0, t2);
    E(y3, x3, y3);
    C(z3, EGRI.b, t2);
    E(x3, y3, z3);
    T(z3, x3, x3);
    T(x3, x3, z3);
    E(z3, t1, x3);
    T(x3, t1, x3);
    C(y3, EGRI.b, y3);
    T(t1, t2, t2);
    T(t2, t1, t2);
    E(y3, y3, t2);
    E(y3, y3, t0);
    T(t1, y3, y3);
    T(y3, t1, y3);
    T(t1, t0, t0);
    T(t0, t1, t0);
    E(t0, t0, t2);
    C(t1, t4, y3);
    C(t2, t0, y3);
    C(y3, x3, z3);
    T(y3, y3, t2);
    C(x3, t3, x3);
    E(x3, x3, t1);
    C(z3, t4, z3);
    C(t1, t3, t0);
    T(z3, z3, t1);
    for (int i = 0; i < 4; i++) {
        r.x[i] = x3[i];
        r.y[i] = y3[i];
        r.z[i] = z3[i];
    }
}

inline void takas(Nokta& a, Nokta& b, uint64_t bit)
{
    const uint64_t maske = 0 - bit;
    uint64_t* pa = &a.x[0];
    uint64_t* pb = &b.x[0];
    for (int i = 0; i < 12; i++) {
        const uint64_t x = maske & (pa[i] ^ pb[i]);
        pa[i] ^= x;
        pb[i] ^= x;
    }
}

inline void taban_carp(uint64_t* x, uint64_t* y, const uint64_t* k)
{
    Nokta r0{{}, {ALAN.bir[0], ALAN.bir[1], ALAN.bir[2], ALAN.bir[3]}, {}};
    Nokta r1{{EGRI.gx[0], EGRI.gx[1], EGRI.gx[2], EGRI.gx[3]}, {EGRI.gy[0], EGRI.gy[1], EGRI.gy[2], EGRI.gy[3]}, {ALAN.bir[0], ALAN.bir[1], ALAN.bir[2], ALAN.bir[3]}};
    for (int i = 255; i >= 0; i--) {
        const uint64_t bit = k[i >> 6] >> (i & 63) & 1;
        takas(r0, r1, bit);
        ekle(r1, r0, r1);
        ekle(r0, r0, r0);
        takas(r0, r1, bit);
    }
    uint64_t zt[4];
    ters(zt, r0.z, ALAN);
    carp(x, r0.x, zt, ALAN);
    carp(y, r0.y, zt, ALAN);
    const uint64_t bir[4] = {1, 0, 0, 0};
    carp(x, x, bir, ALAN);
    carp(y, y, bir, ALAN);
    sil(&r0, sizeof r0);
    sil(&r1, sizeof r1);
    sil(zt, sizeof zt);
}

inline bool imza_dene(uint8_t* imza, const uint64_t* d, const uint64_t* z, const uint64_t* k)
{
    uint64_t r[4], y[4], s[4], t[4], u[4];
    taban_carp(r, y, k);
    indirge(r, SAYI);
    bool iyi = !sifir_mi(r);
    carp(t, r, SAYI.r2, SAYI);
    carp(u, d, SAYI.r2, SAYI);
    carp(t, t, u, SAYI);
    carp(u, z, SAYI.r2, SAYI);
    topla(t, t, u, SAYI);
    carp(u, k, SAYI.r2, SAYI);
    ters(u, u, SAYI);
    carp(s, u, t, SAYI);
    const uint64_t bir[4] = {1, 0, 0, 0};
    carp(s, s, bir, SAYI);
    iyi = iyi && !sifir_mi(s);
    if (iyi) {
        yaz_be(imza, r);
        yaz_be(imza + 32, s);
    }
    sil(y, sizeof y);
    sil(s, sizeof s);
    sil(t, sizeof t);
    sil(u, sizeof u);
    return iyi;
}

inline void hmac_v(uint8_t* cikti, const uint8_t* K, const uint8_t* V, int ayrac, const uint8_t* x, const uint8_t* h)
{
    Hmac m(K, 32);
    m.ekle(V, 32);
    if (ayrac >= 0) {
        const uint8_t a = static_cast<uint8_t>(ayrac);
        m.ekle(&a, 1);
    }
    if (x) {
        m.ekle(x, 32);
        m.ekle(h, 32);
    }
    m.bitir(cikti);
}

}

constexpr uint32_t P256_GIZLI_BOY = 32, P256_ACIK_BOY = 65, P256_IMZA_BOY = 64;

inline bool p256_acik(uint8_t* acik, const uint8_t* gizli)
{
    using namespace p256_ic;
    uint64_t d[4], x[4], y[4];
    oku_be(d, gizli);
    const bool iyi = gecerli(d);
    if (iyi) {
        taban_carp(x, y, d);
        acik[0] = 4;
        yaz_be(acik + 1, x);
        yaz_be(acik + 33, y);
    }
    sil(d, sizeof d);
    return iyi;
}

inline bool p256_imzala(uint8_t* imza, const uint8_t* gizli, const uint8_t* ozet)
{
    using namespace p256_ic;
    uint64_t d[4], z[4], k[4];
    oku_be(d, gizli);
    if (!gecerli(d)) {
        sil(d, sizeof d);
        return false;
    }
    oku_be(z, ozet);
    indirge(z, SAYI);
    uint8_t h1[32], K[32] = {}, V[32];
    yaz_be(h1, z);
    for (int i = 0; i < 32; i++) V[i] = 1;
    hmac_v(K, K, V, 0, gizli, h1);
    hmac_v(V, K, V, -1, nullptr, nullptr);
    hmac_v(K, K, V, 1, gizli, h1);
    hmac_v(V, K, V, -1, nullptr, nullptr);
    for (;;) {
        hmac_v(V, K, V, -1, nullptr, nullptr);
        oku_be(k, V);
        if (gecerli(k) && imza_dene(imza, d, z, k)) break;
        hmac_v(K, K, V, 0, nullptr, nullptr);
        hmac_v(V, K, V, -1, nullptr, nullptr);
    }
    sil(d, sizeof d);
    sil(k, sizeof k);
    sil(K, sizeof K);
    sil(V, sizeof V);
    return true;
}

inline bool p256_dogrula(const uint8_t* imza, const uint8_t* acik, const uint8_t* ozet)
{
    using namespace p256_ic;
    if (acik[0] != 4) return false;
    uint64_t qx[4], qy[4], r[4], s[4];
    oku_be(qx, acik + 1);
    oku_be(qy, acik + 33);
    oku_be(r, imza);
    oku_be(s, imza + 32);
    if (!kucuk(qx, ALAN.m) || !kucuk(qy, ALAN.m) || !gecerli(r) || !gecerli(s)) return false;
    carp(qx, qx, ALAN.r2, ALAN);
    carp(qy, qy, ALAN.r2, ALAN);
    uint64_t sol[4], sag[4], t[4];
    carp(sol, qy, qy, ALAN);
    carp(sag, qx, qx, ALAN);
    carp(sag, sag, qx, ALAN);
    topla(t, qx, qx, ALAN);
    topla(t, t, qx, ALAN);
    cikar(sag, sag, t, ALAN);
    topla(sag, sag, EGRI.b, ALAN);
    if ((sol[0] ^ sag[0]) | (sol[1] ^ sag[1]) | (sol[2] ^ sag[2]) | (sol[3] ^ sag[3])) return false;
    uint64_t z[4], w[4], u1[4], u2[4];
    oku_be(z, ozet);
    indirge(z, SAYI);
    carp(w, s, SAYI.r2, SAYI);
    ters(w, w, SAYI);
    carp(u1, z, w, SAYI);
    carp(u2, r, w, SAYI);
    const Nokta G{{EGRI.gx[0], EGRI.gx[1], EGRI.gx[2], EGRI.gx[3]}, {EGRI.gy[0], EGRI.gy[1], EGRI.gy[2], EGRI.gy[3]}, {ALAN.bir[0], ALAN.bir[1], ALAN.bir[2], ALAN.bir[3]}};
    const Nokta Q{{qx[0], qx[1], qx[2], qx[3]}, {qy[0], qy[1], qy[2], qy[3]}, {ALAN.bir[0], ALAN.bir[1], ALAN.bir[2], ALAN.bir[3]}};
    Nokta GQ, R{{}, {ALAN.bir[0], ALAN.bir[1], ALAN.bir[2], ALAN.bir[3]}, {}};
    ekle(GQ, G, Q);
    for (int i = 255; i >= 0; i--) {
        ekle(R, R, R);
        const uint64_t a = u1[i >> 6] >> (i & 63) & 1, b = u2[i >> 6] >> (i & 63) & 1;
        if (a && b) ekle(R, R, GQ);
        else if (a) ekle(R, R, G);
        else if (b) ekle(R, R, Q);
    }
    if (sifir_mi(R.z)) return false;
    uint64_t zt[4], x[4];
    ters(zt, R.z, ALAN);
    carp(x, R.x, zt, ALAN);
    const uint64_t bir[4] = {1, 0, 0, 0};
    carp(x, x, bir, ALAN);
    indirge(x, SAYI);
    return !((x[0] ^ r[0]) | (x[1] ^ r[1]) | (x[2] ^ r[2]) | (x[3] ^ r[3]));
}

}

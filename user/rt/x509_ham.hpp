#pragma once
#include "p256_ham.hpp"

namespace kripto {

enum X509Sonuc : uint8_t { X509_TAMAM = 0, X509_BOZUK = 1, X509_ANAHTAR = 2 };

struct X509 {
    uint8_t acik[P256_ACIK_BOY];
    uint64_t bas, son;
};

namespace x509_ic {

struct Oku {
    const uint8_t* p;
    uint32_t n;
    uint32_t i = 0;

    bool al(uint8_t etiket, const uint8_t*& v, uint32_t& boy)
    {
        if (i + 2 > n || p[i] != etiket || (etiket & 0x1F) == 0x1F) return false;
        uint32_t l = p[i + 1], j = i + 2;
        if (l & 0x80) {
            const uint32_t k = l & 0x7F;
            if (!k || k > 3 || j + k > n || !p[j]) return false;
            l = 0;
            for (uint32_t m = 0; m < k; m++) l = l << 8 | p[j + m];
            j += k;
            if (l < 0x80) return false;
        }
        if (l > n - j) return false;
        v = p + j;
        boy = l;
        i = j + l;
        return true;
    }
    bool bak(uint8_t etiket) const { return i < n && p[i] == etiket; }
    bool atla()
    {
        const uint8_t* v;
        uint32_t b;
        return i < n && al(p[i], v, b);
    }
    bool bitti() const { return i == n; }
};

inline uint64_t gunler(uint64_t y, uint32_t a, uint32_t g)
{
    y -= a <= 2;
    const uint64_t donem = y / 400, yd = y - donem * 400;
    const uint64_t yg = (153 * (a > 2 ? a - 3 : a + 9) + 2) / 5 + g - 1;
    return donem * 146097 + yd * 365 + yd / 4 - yd / 100 + yg - 719468;
}

inline bool zaman_coz(uint8_t etiket, const uint8_t* v, uint32_t boy, uint64_t& t)
{
    if (!((etiket == 0x17 && boy == 13) || (etiket == 0x18 && boy == 15)) || v[boy - 1] != 'Z') return false;
    uint32_t h[7] = {};
    for (uint32_t i = 0; i + 1 < boy; i++)
        if (v[i] < '0' || v[i] > '9') return false;
    const auto iki = [&](uint32_t i) { return static_cast<uint32_t>(v[i] - '0') * 10 + static_cast<uint32_t>(v[i + 1] - '0'); };
    uint32_t i = 0;
    if (etiket == 0x17) {
        h[0] = iki(0);
        h[0] += h[0] < 50 ? 2000 : 1900;
        i = 2;
    } else {
        h[0] = iki(0) * 100 + iki(2);
        i = 4;
    }
    for (uint32_t k = 1; k < 6; k++, i += 2) h[k] = iki(i);
    const uint32_t yil = h[0], ay = h[1], gun = h[2];
    static constexpr uint8_t AY[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (yil < 1970 || ay < 1 || ay > 12 || gun < 1) return false;
    const bool art = (yil % 4 == 0 && yil % 100 != 0) || yil % 400 == 0;
    if (gun > AY[ay - 1] + (ay == 2 && art ? 1u : 0u) || h[3] > 23 || h[4] > 59 || h[5] > 59) return false;
    t = gunler(yil, ay, gun) * 86400 + h[3] * 3600 + h[4] * 60 + h[5];
    return true;
}

}

inline uint8_t x509_coz(X509& c, const uint8_t* der, uint32_t boy)
{
    using namespace x509_ic;
    static constexpr uint8_t EC_P256[] = {0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07};
    const uint8_t* v;
    uint32_t n;
    Oku d{der, boy};
    if (!d.al(0x30, v, n) || !d.bitti()) return X509_BOZUK;
    Oku s{v, n};
    const uint8_t* tv;
    uint32_t tn;
    if (!s.al(0x30, tv, tn) || !s.al(0x30, v, n) || !s.al(0x03, v, n) || !s.bitti()) return X509_BOZUK;
    Oku t{tv, tn};
    if (t.bak(0xA0) && !t.atla()) return X509_BOZUK;
    const uint8_t* gv;
    uint32_t gn;
    if (!t.al(0x02, v, n) || !t.al(0x30, v, n) || !t.al(0x30, v, n) || !t.al(0x30, gv, gn)) return X509_BOZUK;
    Oku g{gv, gn};
    uint64_t* const zl[2] = {&c.bas, &c.son};
    for (uint64_t* z : zl) {
        if (g.bitti()) return X509_BOZUK;
        const uint8_t e = g.p[g.i];
        if (!g.al(e, v, n) || !zaman_coz(e, v, n, *z)) return X509_BOZUK;
    }
    const uint8_t* kv;
    uint32_t kn;
    if (!g.bitti() || !t.al(0x30, v, n) || !t.al(0x30, kv, kn)) return X509_BOZUK;
    while (!t.bitti())
        if (!t.atla()) return X509_BOZUK;
    Oku k{kv, kn};
    const uint8_t* av;
    uint32_t an;
    if (!k.al(0x30, av, an) || !k.al(0x03, v, n) || !k.bitti()) return X509_BOZUK;
    bool p256 = an == sizeof EC_P256;
    for (uint32_t i = 0; p256 && i < an; i++) p256 = av[i] == EC_P256[i];
    if (!p256 || n != P256_ACIK_BOY + 1 || v[0] != 0 || v[1] != 4) return X509_ANAHTAR;
    for (uint32_t i = 0; i < P256_ACIK_BOY; i++) c.acik[i] = v[1 + i];
    return X509_TAMAM;
}

}

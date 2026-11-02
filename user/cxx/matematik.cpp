// Matematik: x87 komutlarıyla. 64 bit mantis çift duyarlıklıya inerken yuvarlanır,
// sonuç neredeyse her zaman en yakın double olur (kesin yuvarlama garantisi yok).
// Üç terimli pi/2 dışında işlemciye güvenilmez: fsin'in içindeki pi yalnızca 66 bit,
// sin(pi) o yüzden gerçek işlemcide 12. hanede yanlış çıkar.
#include <stdint.h>

namespace {

constexpr double SONSUZ = __builtin_inf(), NAN_D = __builtin_nan("");

// pi/2'nin parçaları: P1 33 bit, 2^31'in altındaki q ile çarpımı tam; P1 + P2 + P3 ~157 bit.
constexpr long double P1 = 0x1.921FB544p0L;
constexpr long double P2 = 0x0.0000000042D18469898CC517p0L;
constexpr long double P3 = 0x0.00000000000000000000000001B839A252049C11p0L;

long double yuvarla_tam(long double x)
{
    __asm__ volatile("frndint" : "+t"(x));
    return x;
}

// x = q * pi/2 + r, |r| <= pi/4. |x| >= 2^30'da doğruluk düşer (Payne-Hanek yok):
// fprem1'in pi'si 66 bit, sonuç yalnızca kaba.
long double indirge(long double x, int& q)
{
    if (__builtin_fabsl(x) >= 1073741824.0L) {
        long double sonuc;
        __asm__ volatile(
            "fldpi\n\t"
            "fadd %%st(0), %%st(0)\n\t"
            "fxch %%st(1)\n"
            "1:\n\t"
            "fprem1\n\t"
            "fnstsw %%ax\n\t"
            "testb $4, %%ah\n\t"
            "jnz 1b\n\t"
            "fstp %%st(1)"
            : "=t"(sonuc)
            : "0"(x)
            : "ax", "cc");
        x = sonuc;
    }
    constexpr long double IKI_BOLU_PI = 0x0.A2F9836E4E44152ap0L;
    const long double n = yuvarla_tam(x * IKI_BOLU_PI);
    q = static_cast<int>(static_cast<int64_t>(n) & 3);
    return x - n * P1 - n * P2 - n * P3;
}

long double x87_sin(long double r)
{
    __asm__ volatile("fsin" : "+t"(r));
    return r;
}

long double x87_cos(long double r)
{
    __asm__ volatile("fcos" : "+t"(r));
    return r;
}

long double x87_tan(long double r)
{
    // fptan sonucu st(1)'e yazar, st(0)'a 1 iter.
    __asm__ volatile("fptan\n\tfstp %%st(0)" : "+t"(r) : : "cc");
    return r;
}

// 2^x, x herhangi: f2xm1 |x| <= 1 ister, tam kısmı fscale ekler.
long double iki_uzeri(long double x)
{
    long double sonuc;
    __asm__ volatile(
        "fld %%st(0)\n\t"
        "frndint\n\t"
        "fsubr %%st(0), %%st(1)\n\t"
        "fxch %%st(1)\n\t"
        "f2xm1\n\t"
        "fld1\n\t"
        "faddp\n\t"
        "fscale\n\t"
        "fstp %%st(1)"
        : "=t"(sonuc)
        : "0"(x)
        : "cc");
    return sonuc;
}

// log2(x) * y
long double y_log2(long double x, long double y)
{
    long double sonuc;
    __asm__ volatile("fyl2x" : "=t"(sonuc) : "0"(x), "u"(y) : "st(1)", "cc");
    return sonuc;
}

bool tam_mi(double y, bool& tek)
{
    if (__builtin_fabs(y) >= 9007199254740992.0) {
        tek = false;
        return true;
    }
    const auto t = static_cast<int64_t>(y);
    tek = t & 1;
    return static_cast<double>(t) == y;
}

} // namespace

extern "C" double fabs(double x) { return __builtin_fabs(x); }

extern "C" double sqrt(double x)
{
    double s;
    __asm__ volatile("sqrtsd %1, %0" : "=x"(s) : "x"(x));
    return s;
}

extern "C" double floor(double x)
{
    if (!(__builtin_fabs(x) < 4503599627370496.0)) return x;
    const auto t = static_cast<double>(static_cast<int64_t>(x));
    const double s = t > x ? t - 1 : t;
    return s == 0 && __builtin_signbit(x) ? -0.0 : s;
}

extern "C" double ceil(double x)
{
    if (!(__builtin_fabs(x) < 4503599627370496.0)) return x;
    const auto t = static_cast<double>(static_cast<int64_t>(x));
    const double s = t < x ? t + 1 : t;
    return s == 0 && __builtin_signbit(x) ? -0.0 : s;
}

extern "C" double fmod(double x, double y)
{
    if (__builtin_isnan(x) || __builtin_isnan(y) || __builtin_isinf(x) || y == 0) return NAN_D;
    if (__builtin_isinf(y)) return x;
    long double s = x;
    __asm__ volatile(
        "1:\n\t"
        "fprem\n\t"
        "fnstsw %%ax\n\t"
        "testb $4, %%ah\n\t"
        "jnz 1b"
        : "+t"(s)
        : "u"(static_cast<long double>(y))
        : "ax", "cc");
    return static_cast<double>(s);
}

extern "C" double sin(double x)
{
    if (__builtin_isnan(x) || __builtin_isinf(x)) return NAN_D;
    if (x == 0) return x;   // -0 korunur; indirge'nin çıkarması onu +0 yapardı
    int q;
    const long double r = indirge(x, q);
    const long double s = q & 1 ? x87_cos(r) : x87_sin(r);
    return static_cast<double>(q & 2 ? -s : s);
}

extern "C" double cos(double x)
{
    if (__builtin_isnan(x) || __builtin_isinf(x)) return NAN_D;
    int q;
    const long double r = indirge(x, q);
    const long double s = q & 1 ? x87_sin(r) : x87_cos(r);
    return static_cast<double>((q + 1) & 2 ? -s : s);
}

extern "C" double tan(double x)
{
    if (__builtin_isnan(x) || __builtin_isinf(x)) return NAN_D;
    if (x == 0) return x;
    int q;
    const long double r = indirge(x, q);
    const long double s = x87_tan(r);
    return static_cast<double>(q & 1 ? -1 / s : s);
}

extern "C" double atan(double x)
{
    if (__builtin_isnan(x)) return x;
    long double s = x;
    __asm__ volatile("fld1\n\tfpatan" : "+t"(s) : : "cc");
    return static_cast<double>(s);
}

extern "C" double atan2(double y, double x)
{
    long double s;
    __asm__ volatile("fpatan" : "=t"(s) : "0"(static_cast<long double>(x)), "u"(static_cast<long double>(y)) : "st(1)", "cc");
    return static_cast<double>(s);
}

extern "C" double exp(double x)
{
    if (__builtin_isnan(x)) return x;
    if (x > 710) return SONSUZ;
    if (x < -746) return 0;
    long double log2_e;
    __asm__ volatile("fldl2e" : "=t"(log2_e));
    return static_cast<double>(iki_uzeri(static_cast<long double>(x) * log2_e));
}

extern "C" double log(double x)
{
    if (__builtin_isnan(x)) return x;
    if (x < 0) return NAN_D;
    if (x == 0) return -SONSUZ;
    if (__builtin_isinf(x)) return x;
    long double ln2;
    __asm__ volatile("fldln2" : "=t"(ln2));
    return static_cast<double>(y_log2(x, ln2));
}

extern "C" double pow(double x, double y)
{
    // Özel durumlar: C99 F.9.4.4.
    if (y == 0 || x == 1) return 1;
    if (__builtin_isnan(x) || __builtin_isnan(y)) return NAN_D;
    bool tek = false;
    const bool tam = tam_mi(y, tek);
    if (x == 0) {
        const bool negatif = tek && __builtin_signbit(x);
        if (y > 0) return negatif ? -0.0 : 0.0;
        return negatif ? -SONSUZ : SONSUZ;
    }
    if (__builtin_isinf(y)) {
        const double m = __builtin_fabs(x);
        if (m == 1) return 1;
        return (m > 1) == (y > 0) ? SONSUZ : 0;
    }
    if (__builtin_isinf(x)) {
        const bool negatif = tek && x < 0;
        if (y > 0) return negatif ? -SONSUZ : SONSUZ;
        return negatif ? -0.0 : 0.0;
    }
    if (x < 0 && !tam) return NAN_D;

    // Küçük tam üs: ardışık kareleme, 64 bit mantisle kaybı en aza indirir (10^15 tam çıkar).
    if (tam && __builtin_fabs(y) <= 1024) {
        auto e = static_cast<int64_t>(__builtin_fabs(y));
        long double taban = x, sonuc = 1;
        while (e) {
            if (e & 1) sonuc *= taban;
            taban *= taban;
            e >>= 1;
        }
        return static_cast<double>(y < 0 ? 1 / sonuc : sonuc);
    }
    const long double r = iki_uzeri(y_log2(__builtin_fabs(x), y));
    return static_cast<double>(x < 0 && tek ? -r : r);
}

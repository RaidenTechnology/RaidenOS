#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

char satir[2048];
const char* const volatile ISARET = "UZUNISARETSOZCUGU_0123456789_abcdefgh";
[[gnu::noinline]] void cok_A() { *reinterpret_cast<volatile char*>(0x11) = 0; }
[[gnu::noinline]] void cok_B() { *reinterpret_cast<volatile char*>(0x19) = 0; }
[[gnu::noinline]] void cok_C() { *reinterpret_cast<volatile char*>(0x21) = 0; }
bool esit(const char* a, long n, const char* b)
{
    long i = 0;
    for (; b[i]; i++)
        if (i >= n || a[i] != b[i]) return false;
    return i == n;
}

}

extern "C" long ana(long, char**)
{
    long toplam = 0;
    long sayi = 0;
    bool ilk = true;
    for (;;) {
        const long n = satir_oku(satir, sizeof satir);
        if (n <= 0) {
            if (ilk) for (volatile long d = 0;; d = d + 1) {}
            return sayi;
        }
        ilk = false;
        sayi = sayi + 1;
        const long boy = satir[n - 1] == '\n' ? n - 1 : n;
        toplam += n;
        if (toplam > 1300) cok_C();
        const unsigned char c0 = boy > 0 ? static_cast<unsigned char>(satir[0]) : 0x20;
        if (c0 < 0x20 || c0 >= 0x7F) cok_A();
        if (esit(satir, boy, ISARET)) cok_B();
    }
}

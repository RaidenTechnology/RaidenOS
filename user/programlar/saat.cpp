#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

uint32_t iki(char* h, uint32_t n, uint32_t d, char ayrac)
{
    if (ayrac) h[n++] = ayrac;
    h[n++] = static_cast<char>('0' + d / 10 % 10);
    h[n++] = static_cast<char>('0' + d % 10);
    return n;
}

}

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: saat\n");
        return 2;
    }
    const uint64_t sn = tarih();
    if (!sn) {
        yaz("saat: RTC okunamadi\n");
        return 1;
    }
    const Takvim t = takvim_coz(sn);
    char b[32] = "saat: ";
    uint32_t k = iki(b, 6, t.yil / 100, 0);
    k = iki(b, k, t.yil, 0);
    k = iki(b, k, t.ay, '-');
    k = iki(b, k, t.gun, '-');
    k = iki(b, k, t.saat, ' ');
    k = iki(b, k, t.dakika, ':');
    k = iki(b, k, t.saniye, ':');
    b[k++] = '\n';
    yaz(b, k);
    return 0;
}

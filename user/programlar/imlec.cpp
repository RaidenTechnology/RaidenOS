#include "../rt/raiden.hpp"

using namespace raiden;

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: imlec\n");
        return 2;
    }
    AygitDurumu d;
    if (aygit_oku(AYGIT_IMLEC, &d) < 0) {
        yaz("imlec: okunamadi\n");
        return 1;
    }
    if (!d.var) {
        yaz("imlec: kapali\n");
        return 0;
    }
    Metin m;
    m.ek("imlec: ").sayi(static_cast<uint64_t>(d.x)).ek(" ").sayi(static_cast<uint64_t>(d.y)).ek("\n").bas();
    return 0;
}

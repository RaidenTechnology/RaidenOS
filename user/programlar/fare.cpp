#include "../rt/raiden.hpp"

using namespace raiden;

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: fare\n");
        return 2;
    }
    AygitDurumu d;
    if (aygit_oku(AYGIT_FARE, &d) < 0) {
        yaz("fare: okunamadi\n");
        return 1;
    }
    if (!d.var) {
        yaz("fare: yok\n");
        return 0;
    }
    Metin m;
    m.ek("fare: ").sayi(d.adet).ek(" olay, dx ").isaretli(d.x).ek(", dy ").isaretli(d.y);
    m.ek(", tekerlek ").isaretli(d.tekerlek).ek(", dugmeler ").sayi(d.dugmeler).ek(", kayip ").sayi(d.kayip).ek("\n").bas();
    return 0;
}

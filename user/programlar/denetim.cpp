#include "../rt/raiden.hpp"

using namespace raiden;

char tampon[DENETIM_AZAMI];

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: denetim\n");
        return 2;
    }
    const long r = denetim_oku(tampon, sizeof tampon);
    if (r == HATA_IZIN) {
        yaz("denetim: root ister: once root yazin\n");
        return 3;
    }
    if (r < 0) {
        yaz("denetim: okunamadi\n");
        return 1;
    }
    for (long i = 0; i < r; i += GIRIS_CIKIS_AZAMI) yaz(tampon + i, r - i < static_cast<long>(GIRIS_CIKIS_AZAMI) ? r - i : GIRIS_CIKIS_AZAMI);
    return 0;
}

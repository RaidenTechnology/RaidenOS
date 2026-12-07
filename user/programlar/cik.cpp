#include "../rt/raiden.hpp"

using namespace raiden;

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: cik\n");
        return 2;
    }
    const long r = root_birak();
    if (r == HATA_IZIN) {
        yaz("cik: izin yok; +oturum gerekli\n");
        return 3;
    }
    if (r < 0) {
        yaz("cik: root oturumu yok\n");
        return 1;
    }
    yaz("root oturumu kapandi\n");
    return 0;
}

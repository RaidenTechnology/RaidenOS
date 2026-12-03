#include "../rt/raiden.hpp"

using namespace raiden;

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: diller\n");
        return 2;
    }
    KatalogGirdisi d;
    for (uint64_t sira = 0;; sira++) {
        const long r = katalog_oku(KATALOG_DIL, sira, &d);
        if (r < 0) {
            yaz("diller: katalog okunamadi\n");
            return 1;
        }
        if (!r) return 0;
        yaz("  ");
        yaz_sayi(sira + 1);
        yaz(". ");
        yaz(d.ad);
        yaz("  ");
        yaz(d.uzantilar);
        if (d.varsayilan) yaz("  varsayilan, on kurulu");
        if (d.calistirici[0]) {
            yaz("; calistirici ");
            yaz(d.calistirici);
        } else yaz("; RaidenIDE'de duzenlenir, sistem icinde calistirici yok");
        if (d.durum[0]) {
            yaz("; ");
            yaz(d.durum);
        }
        yaz("\n");
    }
}

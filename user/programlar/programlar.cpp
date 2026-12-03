#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

bool listele(uint64_t tur, const char* baslik)
{
    yaz(baslik);
    KatalogGirdisi g;
    for (uint64_t sira = 0;; sira++) {
        const long r = katalog_oku(tur, sira, &g);
        if (r < 0) return false;
        if (!r) return true;
        yaz(sira % 4 ? "  " : "\n  ");
        yaz(g.ad);
    }
}

}

extern "C" long ana(long n, char**)
{
    if (n != 1) {
        yaz("kullanim: programlar\n");
        return 2;
    }
    KatalogGirdisi d;
    uint64_t sira = 0;
    long r;
    while ((r = katalog_oku(KATALOG_DIL, sira, &d)) > 0 && !d.varsayilan) sira++;
    if (r <= 0) {
        yaz("programlar: katalog okunamadi\n");
        return 1;
    }
    yaz("  ");
    yaz(d.ad);
    yaz(" (varsayilan, on kurulu): ");
    yaz(d.calistirici);
    yaz(" <dosya");
    yaz(d.uzantilar);
    yaz(">; /bin:");
    const uint64_t uz = uzunluk(d.uzantilar);
    int sutun = 0;
    DizinGirdisi g;
    for (uint64_t s = 0; s < 256 && dizin_oku("/bin", 4, s, &g) == 1; s++) {
        g.ad[sizeof g.ad - 1] = 0;
        const uint64_t boy = uzunluk(g.ad);
        if (g.dizin || boy < uz || !ayni(g.ad + boy - uz, d.uzantilar)) continue;
        g.ad[boy - uz] = 0;
        yaz(sutun++ % 8 ? "  " : "\n  ");
        yaz(g.ad);
    }
    if (!listele(KATALOG_ELF, "\n  C++:") || !listele(KATALOG_SINAMA, "\n  sinama:")) {
        yaz("\nprogramlar: katalog okunamadi\n");
        return 1;
    }
    yaz("\n");
    return 0;
}

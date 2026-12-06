#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

bool calisiyor(const char* ad)
{
    SurecBilgisi b;
    for (uint64_t sira = 0; sira < 64 && surec_oku(sira, &b) > 0; sira++) {
        b.ad[sizeof b.ad - 1] = 0;
        if (b.durum == SUREC_CALISIYOR && ayni(b.ad, ad)) return true;
    }
    return false;
}

}

extern "C" long ana(long n, char** s)
{
    uint32_t ms;
    if ((n != 2 && n != 3) || !sayi_coz(s[1], ms) || ms > 60000) {
        yaz("kullanim: bekle <ms: en cok 60000> [ad]\n");
        return 2;
    }
    if (n == 2) {
        uyu(ms);
        return 0;
    }
    const uint64_t son = saat_ms() + ms;
    while (calisiyor(s[2])) {
        const uint64_t simdi = saat_ms();
        if (simdi >= son) {
            yaz("bekle: surec henuz bitmedi\n");
            return 1;
        }
        uyu(son - simdi < 10 ? son - simdi : 10);
    }
    return 0;
}

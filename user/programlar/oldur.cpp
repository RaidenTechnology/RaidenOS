#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

bool sayi(const char* s, uint64_t& v)
{
    if (!*s) return false;
    v = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9') return false;
        v = v * 10 + static_cast<uint64_t>(*s - '0');
        if (v > 0xFFFFFFFF) return false;
    }
    return true;
}
bool calisiyor(uint64_t kimlik, const char* ad, uint64_t& bulunan)
{
    SurecBilgisi b;
    for (uint64_t sira = 0; sira < 64 && surec_oku(sira, &b) > 0; sira++) {
        if (b.durum != SUREC_CALISIYOR) continue;
        b.ad[sizeof b.ad - 1] = 0;
        if (ad ? ayni(b.ad, ad) : b.kimlik == kimlik) {
            bulunan = b.kimlik;
            return true;
        }
    }
    return false;
}

}

extern "C" long ana(long n, char** a)
{
    if (n != 2) {
        yaz("kullanim: oldur <kimlik|ad>\n");
        return 2;
    }
    uint64_t k = 0;
    if (!sayi(a[1], k)) {
        k = 0;
        calisiyor(0, a[1], k);
    }
    if (!k || surec_oldur(k) < 0) {
        yaz("oldur: boyle calisan bir surec yok\n");
        return 1;
    }
    for (int i = 0; i < 100; i++) {
        uint64_t b;
        if (!calisiyor(k, nullptr, b)) return 0;
        uyu(10);
    }
    yaz("oldur: surec henuz bitmedi\n");
    return 1;
}

#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

struct YetenekAdi {
    unsigned bit;
    const char* ad;
};
constexpr YetenekAdi YETENEKLER[] = {{YET_AG, " +ag"},       {YET_TARA, " +tara"},       {YET_YAZ, " +yaz"},
                                     {YET_YAKALA, " +yakala"}, {YET_SINA, " +sina"},       {YET_DENETIM, " +denetim"},
                                     {YET_EKRAN, " +ekran"},   {YET_DINLE, " +dinle"},     {YET_KART, " +kart"},
                                     {YET_OLDUR, " +oldur"},   {YET_OTURUM, " +oturum"}};

}

extern "C" long ana(long, char**)
{
    yaz("  KIMLIK  DURUM\n");
    SurecBilgisi b;
    for (uint64_t sira = 0; sira < 64; sira++) {
        const long r = surec_oku(sira, &b);
        if (r < 0) {
            yaz("ps: surec tablosu okunamadi\n");
            return 1;
        }
        if (!r) break;
        b.ad[sizeof b.ad - 1] = 0;
        b.olum[sizeof b.olum - 1] = 0;
        yaz("  ");
        yaz_sayi(b.kimlik);
        yaz("  ");
        yaz(b.ad);
        for (const auto& y : YETENEKLER)
            if (b.yetenek & y.bit) yaz(y.ad);
        if (b.sinanan) yaz(" (sinanan)");
        if (b.toplanacak) yaz(" (toplanacak)");
        if (b.durum == SUREC_CALISIYOR) {
            yaz(b.oluyor ? ": oluyor\n" : ": calisiyor\n");
        } else if (b.durum == SUREC_BITTI) {
            yaz(": bitti, cikis ");
            yaz_sayi(b.cikis_kodu);
            yaz("\n");
        } else if (b.durum == SUREC_OLDURULDU) {
            yaz(": olduruldu\n");
        } else {
            yaz(": coktu, ");
            yaz(b.olum);
            yaz("\n");
        }
    }
    return 0;
}

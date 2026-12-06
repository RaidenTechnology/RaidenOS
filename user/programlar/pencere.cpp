#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

bool tam_coz(const char* s, int32_t& v)
{
    const bool eksi = *s == '-';
    uint32_t u;
    if (!sayi_coz(s + eksi, u) || u > PENCERE_KONUM_AZAMI) return false;
    v = eksi ? -static_cast<int32_t>(u) : static_cast<int32_t>(u);
    return true;
}
void tam_ek(Metin& m, int32_t v)
{
    if (v < 0) m.ek("-");
    m.sayi(static_cast<uint64_t>(v < 0 ? -static_cast<int64_t>(v) : v));
}
void satir(const PencereBilgisi& b)
{
    Metin m;
    m.ek("pencere ").sayi(b.no).ek(": ").ek(b.baslik).ek(" ");
    tam_ek(m, b.x);
    m.ek(",");
    tam_ek(m, b.y);
    m.ek(" ").sayi(b.g).ek("x").sayi(b.v);
    if (b.durum & PD_KALICI) m.ek(" kalici");
    if (b.durum & PD_BOYUTLANIR) m.ek(" boyutlanir");
    if (b.durum & PD_BUYUK) m.ek(" buyuk");
    if (b.durum & PD_GIZLI) m.ek(" gizli");
    if (b.sahip) m.ek(" surec ").sayi(b.sahip);
    m.ek(b.durum & PD_ODAK ? " odak\n" : "\n").bas();
}
void no_yaz(const char* on, uint32_t no, const char* son)
{
    Metin m;
    m.ek(on).sayi(no).ek(son).bas();
}

}

extern "C" long ana(long n, char** s)
{
    PencereBilgisi liste[PENCERE_LISTE_AZAMI];
    long adet = pencere_liste(liste, PENCERE_LISTE_AZAMI);
    if (adet == HATA_IZIN) {
        yaz("pencere: izin yok; calistir +ekran pencere ile baslatin\n");
        return 3;
    }
    if (adet == HATA_AYGIT) {
        yaz("pencere: birlestirici kapali\n");
        return 1;
    }
    uint32_t no = 0;
    int32_t x, y;
    long r = 0;
    if (n == 2 && ayni(s[1], "ac")) {
        r = pencere_yonet(YONET_AC, 0);
        if (r < 0) {
            no_yaz("pencere: acilamadi (en cok ", PENCERE_LISTE_AZAMI, " pencere)\n");
            return 1;
        }
        no = static_cast<uint32_t>(r);
        r = 0;
    } else if (n == 3 && ayni(s[1], "kapat") && sayi_coz(s[2], no)) {
        r = pencere_yonet(YONET_KAPAT, no);
        if (!r) {
            no_yaz("pencere ", no, " kapandi\n");
            return 0;
        }
    } else if (n == 5 && ayni(s[1], "tasi") && sayi_coz(s[2], no) && tam_coz(s[3], x) && tam_coz(s[4], y)) {
        r = pencere_yonet(YONET_TASI, no, x, y);
    } else if (n == 3 && ayni(s[1], "one") && sayi_coz(s[2], no)) {
        r = pencere_yonet(YONET_ONE, no);
    } else if (n == 3 && ayni(s[1], "kucult") && sayi_coz(s[2], no)) {
        r = pencere_yonet(YONET_KUCULT, no);
    } else if (n == 3 && ayni(s[1], "buyut") && sayi_coz(s[2], no)) {
        if (pencere_yonet(YONET_BUYUT, no)) {
            no_yaz("pencere: ", no, " yok ya da boyutlanamaz\n");
            return 1;
        }
    } else if (n != 1) {
        yaz("kullanim: pencere [ac | kapat <no> | tasi <no> <x> <y> | one <no> | kucult <no> | buyut <no>]\n");
        return 2;
    }
    adet = pencere_liste(liste, PENCERE_LISTE_AZAMI);
    if (adet < 0) {
        yaz("pencere: okunamadi\n");
        return 1;
    }
    if (r) {
        bool kalici = false;
        for (long i = 0; i < adet; i++) kalici |= liste[i].no == no && (liste[i].durum & PD_KALICI);
        no_yaz("pencere: ", no, kalici ? " kapatilamaz\n" : " yok\n");
        return 1;
    }
    if (n == 1 && !adet) yaz("pencere: acik pencere yok\n");
    for (long i = 0; i < adet; i++)
        if (n == 1 || liste[i].no == no) satir(liste[i]);
    return 0;
}

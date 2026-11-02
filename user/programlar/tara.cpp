// Yarı açık port tarayıcı: calistir +tara tara <ip> [bas-son]
// Yalnızca kendi ağın ve izinli olduğun sistemler içindir; çekirdek hedefi yerel
// ağla sınırlar, bu program sınırı bilmez, reddi kullanıcıya anlatır.
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

// Çekirdek aynı anda bu kadar port yoklar; parça parça istemek sonuçları
// tarama sürerken gösterir.
constexpr uint32_t PARCA = 32;

// "80" ya da "1-1024".
bool aralik_coz(const char* s, uint32_t& bas, uint32_t& son)
{
    char sol[12];
    uint32_t i = 0;
    for (; s[i] && s[i] != '-'; i++) {
        if (i + 1 >= sizeof sol) return false;
        sol[i] = s[i];
    }
    sol[i] = 0;
    if (!sayi_coz(sol, bas)) return false;
    if (!s[i]) son = bas;
    else if (!sayi_coz(s + i + 1, son)) return false;
    return bas >= 1 && son <= 65535 && bas <= son && son - bas < TARA_AZAMI_PORT;
}

} // namespace

extern "C" long ana(long argc, char** argv)
{
    uint32_t ip = 0, bas = 1, son = TARA_AZAMI_PORT;
    if (argc < 2 || argc > 3 || !ip_coz(argv[1], ip) || (argc == 3 && !aralik_coz(argv[2], bas, son))) {
        yaz("kullanim: tara <ip> [bas-son] (en cok 1024 port)\n");
        return 2;
    }
    if (!(yetenekler() & YET_TARA)) {
        yaz("tara: izin yok; calistir +tara tara <ip> ile baslatin\n");
        return 3;
    }

    yaz("TARA ");
    yaz(argv[1]);
    yaz(" ");
    yaz_sayi(bas);
    yaz("-");
    yaz_sayi(son);
    yaz("\n");

    const uint64_t baslama = saat_ms();
    uint64_t acik = 0, kapali = 0, suzgecli = 0;
    for (uint32_t p = bas; p <= son;) {
        const uint32_t e = son - p < PARCA - 1 ? son : p + PARCA - 1;
        uint8_t durum[PARCA] = {};
        const long r = tara(ip, p, e, durum);
        if (r < 0) {
            yaz(r == HATA_IZIN ? "tara: yalnizca yerel ag (10.0.2.0/24) taranir" : "tara: ");
            if (r != HATA_IZIN) yaz(hata_metni(r));
            yaz("\n");
            return 1;
        }
        for (uint32_t i = 0; i <= e - p; i++) {
            if (durum[i] == PORT_ACIK) {
                acik++;
                yaz("  ");
                yaz_sayi(p + i);
                yaz(" acik\n");
            } else if (durum[i] == PORT_KAPALI) {
                kapali++;
            } else {
                suzgecli++;
            }
        }
        p = e + 1;
    }

    yaz("--- ");
    yaz_sayi(acik);
    yaz(" acik, ");
    yaz_sayi(kapali);
    yaz(" kapali, ");
    yaz_sayi(suzgecli);
    yaz(" suzgecli; ");
    yaz_sayi(saat_ms() - baslama);
    yaz(" ms\n");
    return 0;
}

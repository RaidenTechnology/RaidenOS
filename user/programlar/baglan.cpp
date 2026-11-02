// TCP istemcisi: calistir +ag baglan <ip> <port> [metin]
// Önce karşının selamını bekler, metni sonra yollar, geleni yazar. Kaçış dizilerini
// çekirdek ayıklar: karşıdan ne gelirse gelsin terminali bozamaz.
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr uint64_t AZAMI_BAYT = 4096, BEKLE_MS = 2000;

char tampon[512];
char giden[130];        // kabuk satırı 128 baytı geçmez: sözcük + CRLF sığar

} // namespace

extern "C" long ana(long argc, char** argv)
{
    uint32_t ip = 0, port = 0;
    if (argc < 3 || argc > 4 || !ip_coz(argv[1], ip) || !sayi_coz(argv[2], port) || !port || port > 65535) {
        yaz("kullanim: baglan <ip> <port> [metin]\n");
        return 2;
    }
    if (!(yetenekler() & YET_AG)) {
        yaz("baglan: izin yok; calistir +ag baglan <ip> <port> ile baslatin\n");
        return 3;
    }

    const long t = tcp_bagla(ip, port);
    if (t < 0) {
        yaz("baglan: ");
        yaz(hata_metni(t));
        yaz("\n");
        return 1;
    }
    yaz("baglandi: ");
    yaz(argv[1]);
    yaz(":");
    yaz_sayi(port);
    yaz("\n");

    uint64_t toplam = 0;
    bool yollandi = argc < 4;
    for (;;) {
        const long k = tcp_oku(t, tampon, sizeof tampon, BEKLE_MS);
        if (k > 0) {
            yaz(tampon, static_cast<uint64_t>(k));
            toplam += static_cast<uint64_t>(k);
            if (toplam >= AZAMI_BAYT) {
                yaz("\n[sinira gelindi, kapatiliyor]\n");
                break;
            }
        } else if (!k) {
            yaz("[karsi taraf kapatti]\n");
            break;
        } else if (k != HATA_ZAMAN_ASIMI) {
            yaz("[baglanti koptu]\n");
            break;
        }

        if (!yollandi) {
            uint64_t boy = uzunluk(argv[3]);
            if (boy > sizeof giden - 2) boy = sizeof giden - 2;
            for (uint64_t i = 0; i < boy; i++) giden[i] = argv[3][i];
            giden[boy++] = '\r';
            giden[boy++] = '\n';
            yollandi = true;
            const long g = tcp_gonder(t, giden, boy);
            if (g < 0) {
                yaz("gonderilemedi: ");
                yaz(hata_metni(g));
                yaz("\n");
                break;
            }
        } else if (k == HATA_ZAMAN_ASIMI) {
            yaz("[cevap yok, kapatiliyor]\n");
            break;
        }
    }
    tcp_kapat(t);
    yaz("baglan: ");
    yaz_sayi(toplam);
    yaz(" bayt alindi\n");
    return 0;
}

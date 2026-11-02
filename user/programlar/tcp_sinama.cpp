// TCP çağrılarının gerçek ağda sınaması (tum-testler "yetenek" senaryosu).
//   tcp_sinama <ip> <port> [son]   bağlan, selamı oku, yolla, cevabı oku, kapat
//   tcp_sinama <ip> <port> tut     bağlan ve bekle: öldürülünce bağlantı dönmeli
//   tcp_sinama yabanci             başka süreçlerin tanıtıcıları reddedilmeli
//   tcp_sinama <ip> 1 tara_kes     tek çağrıda uzun tarama: oldur hemen kesmeli
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

const char salt[16] = "degismemeli";
uint8_t tampon[GIRIS_CIKIS_AZAMI + 1];

constexpr uint64_t CEKIRDEK = 0xFFFFFFFF80000000;

long yabanci()
{
    for (long t = 0; t < 4; t++) {
        if (tcp_gonder(t, tampon, 1) != HATA_TANITICI) return 20;
        if (tcp_oku(t, tampon, 1, 0) != HATA_TANITICI) return 21;
        if (tcp_kapat(t) != HATA_TANITICI) return 22;
    }
    yaz("tcp_sinama: 4 yabanci tanitici reddedildi\n");
    return 0;
}

// Metin görülene ya da karşı kapatana dek okur.
bool bekle(long t, const char* metin)
{
    const uint64_t uzun = uzunluk(metin), bitis = saat_ms() + 15000;
    uint64_t n = 0;
    while (saat_ms() < bitis && n < sizeof tampon) {
        const long k = tcp_oku(t, tampon + n, sizeof tampon - n > 512 ? 512 : sizeof tampon - n, 500);
        if (k == HATA_ZAMAN_ASIMI) continue;
        if (k <= 0) return false;
        n += static_cast<uint64_t>(k);
        for (uint64_t i = 0; i + uzun <= n; i++) {
            uint64_t j = 0;
            while (j < uzun && tampon[i + j] == metin[j]) j++;
            if (j == uzun) {
                yaz(tampon, n);
                return true;
            }
        }
    }
    return false;
}

} // namespace

extern "C" long ana(long argc, char** argv)
{
    if (argc == 2 && ayni(argv[1], "yabanci")) return yabanci();

    uint32_t ip, port;
    if (argc < 3 || !ip_coz(argv[1], ip) || !sayi_coz(argv[2], port)) return 1;
    const bool tut = argc == 4 && ayni(argv[3], "tut");
    const bool son = argc == 4 && ayni(argv[3], "son");
    if (argc == 4 && ayni(argv[3], "tara_kes")) {
        yaz("tcp_sinama: uzun tarama basliyor\n");
        tara(ip, port, port + TARA_AZAMI_PORT - 1, tampon);
        return 15;
    }

    const long t = tcp_bagla(ip, port);
    if (t < 0) {
        yaz("tcp_sinama: ");
        yaz(hata_metni(t));
        yaz("\n");
        return 2;
    }
    if (tut) {
        yaz("tcp_sinama: baglanti tutuluyor\n");
        uyu(60000);
        return 3;
    }

    // Çekirdeğe kendi salt okunur belleğini ya da çekirdeği yazdıramaz, okutamaz.
    if (tcp_oku(t, const_cast<char*>(salt), 8, 0) != HATA_ADRES) return 4;
    if (tcp_oku(t, reinterpret_cast<void*>(&yabanci), 8, 0) != HATA_ADRES) return 5;
    if (tcp_oku(t, reinterpret_cast<void*>(CEKIRDEK), 8, 0) != HATA_ADRES) return 6;
    if (tcp_gonder(t, reinterpret_cast<const void*>(CEKIRDEK), 8) != HATA_ADRES) return 7;
    if (tcp_gonder(t, tampon, GIRIS_CIKIS_AZAMI + 1) != HATA_DEGER) return 8;
    if (tcp_oku(t, tampon, GIRIS_CIKIS_AZAMI + 1, 0) != HATA_DEGER) return 9;

    if (!bekle(t, "RAIDEN-TEST-220")) return 10;
    if (tcp_gonder(t, "selam\r\n", 7) != 7) return 11;
    if (!bekle(t, "YANKI:selam")) return 12;
    if (tcp_kapat(t)) return 13;
    if (tcp_oku(t, tampon, 1, 0) != HATA_TANITICI) return 14;       // kapanan artık onun değil

    yaz(son ? "tcp_sinama: son baglanti tamam\n" : "tcp_sinama: tamam\n");
    return 0;
}

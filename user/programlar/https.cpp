#include "../rt/raiden.hpp"
#include "../rt/tls_istemci.hpp"

using namespace raiden;

namespace {

constexpr uint64_t AZAMI_BAYT = 1u << 20;
constexpr uint32_t BEKLE_MS = 10000, YOL_AZAMI = 256;
kripto::TlsIstemci tls;
uint8_t pin[kripto::OZET_BOY];
char istek[YOL_AZAMI + 400];
char tampon[4096];

bool pin_coz(const char* s)
{
    uint32_t n = 0;
    for (; *s; s++) {
        const char c = *s;
        if (c == ':') continue;
        uint32_t d;
        if (c >= '0' && c <= '9') d = static_cast<uint32_t>(c - '0');
        else if (c >= 'a' && c <= 'f') d = static_cast<uint32_t>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = static_cast<uint32_t>(c - 'A' + 10);
        else return false;
        if (n >= 2 * kripto::OZET_BOY) return false;
        pin[n / 2] = static_cast<uint8_t>(n & 1 ? pin[n / 2] | d : d << 4);
        n++;
    }
    return n == 2 * kripto::OZET_BOY;
}

bool yol_gecerli(const char* y)
{
    if (*y != '/') return false;
    uint32_t n = 0;
    for (; y[n]; n++)
        if (n >= YOL_AZAMI || y[n] <= 0x20 || y[n] >= 0x7F) return false;
    return true;
}

void iz_yaz(const uint8_t* oz)
{
    static constexpr char H[] = "0123456789ABCDEF";
    char m[3 * kripto::OZET_BOY];
    for (uint32_t i = 0; i < kripto::OZET_BOY; i++) {
        m[3 * i] = H[oz[i] >> 4];
        m[3 * i + 1] = H[oz[i] & 15];
        m[3 * i + 2] = ':';
    }
    yaz(m, sizeof m - 1);
}

void iki(uint64_t v, char ayrac)
{
    const char m[3] = {static_cast<char>('0' + v / 10 % 10), static_cast<char>('0' + v % 10), ayrac};
    yaz(m, ayrac ? 3 : 2);
}

void tarih_yaz(uint64_t t)
{
    const uint64_t g = t / 86400 + 719468, s = t % 86400;
    const uint64_t donem = g / 146097, gd = g - donem * 146097;
    const uint64_t yd = (gd - gd / 1460 + gd / 36524 - gd / 146096) / 365;
    const uint64_t yg = gd - (365 * yd + yd / 4 - yd / 100), ak = (5 * yg + 2) / 153;
    const uint64_t gun = yg - (153 * ak + 2) / 5 + 1, ay = ak < 10 ? ak + 3 : ak - 9;
    yaz_sayi(yd + donem * 400 + (ay <= 2));
    yaz("-");
    iki(ay, '-');
    iki(gun, ' ');
    iki(s / 3600, ':');
    iki(s / 60 % 60, ':');
    iki(s % 60, 0);
}

void uyari_yaz(const char* on, uint8_t kod)
{
    yaz(on);
    yaz_sayi(kod);
    yaz("\n");
}

long reddedildi(uint64_t simdi)
{
    yaz("https: ");
    switch (tls.neden) {
    case kripto::NEDEN_UYARI: uyari_yaz("sunucu uyari gonderdi: ", tls.gelen); return 1;
    case kripto::NEDEN_PROTOKOL: uyari_yaz("protokol hatasi, gonderilen uyari ", tls.uyari); return 1;
    case kripto::NEDEN_HRR: yaz("sunucu X25519 disinda grup istedi (HelloRetryRequest desteklenmiyor)\n"); return 1;
    case kripto::NEDEN_SERTIFIKA: yaz("sertifika cozulemedi\n"); return 1;
    case kripto::NEDEN_ANAHTAR: yaz("sertifika anahtari ECDSA P-256 degil\n"); return 1;
    case kripto::NEDEN_IMZA: yaz("sertifika dogrulama imzasi gecersiz\n"); return 1;
    case kripto::NEDEN_BITTI: yaz("sunucu Finished tutmadi\n"); return 1;
    case kripto::NEDEN_IZ_YOK:
        yaz("sunucu dogrulanmadi; parmak izini baska yoldan denetleyip -p <iz> ile yeniden baglanin\n");
        return 4;
    case kripto::NEDEN_IZ_FARKLI:
        yaz("parmak izi tutmadi, beklenen ");
        iz_yaz(pin);
        yaz("\n");
        return 4;
    case kripto::NEDEN_SURE:
        yaz("sertifika gecerlilik disi: ");
        tarih_yaz(tls.sert_bas);
        yaz(" - ");
        tarih_yaz(tls.sert_son);
        yaz(", saat ");
        tarih_yaz(simdi);
        yaz("\n");
        return 4;
    case kripto::NEDEN_AG: yaz(tls.kopuk ? "sunucu baglantiyi kapatti\n" : "zaman asimi ya da baglanti hatasi\n"); return 1;
    default: yaz("ic hata\n"); return 1;
    }
}

uint32_t ekle(uint32_t n, const char* s)
{
    while (*s && n < sizeof istek) istek[n++] = *s++;
    return n;
}

}

extern "C" long ana(long argc, char** argv)
{
    char* ad = nullptr;
    const char* pin_metni = nullptr;
    long i = 1;
    bool hatali = false;
    while (i + 1 < argc && argv[i][0] == '-' && !hatali) {
        if (ayni(argv[i], "-p") && !pin_metni) pin_metni = argv[i + 1];
        else if (ayni(argv[i], "-a") && !ad) ad = argv[i + 1];
        else hatali = true;
        i += 2;
    }
    if (ad)
        for (char* p = ad; *p; p++)
            if (*p >= 'A' && *p <= 'Z') *p = static_cast<char>(*p + 32);
    uint32_t ip = 0, port = 0;
    const long kalan = argc - i;
    if (hatali || kalan < 2 || kalan > 3 || !ip_coz(argv[i], ip) || !sayi_coz(argv[i + 1], port) || !port || port > 65535 ||
        (pin_metni && !pin_coz(pin_metni)) || (ad && !kripto::tls_ist_ic::ad_boyu(ad)) || (kalan == 3 && !yol_gecerli(argv[i + 2]))) {
        yaz("kullanim: https [-p <parmak izi>] [-a <ad>] <ip> <port> [yol]\n");
        return 2;
    }
    if (!(yetenekler() & YET_AG)) {
        yaz("https: izin yok; calistir +ag https ... ile baslatin\n");
        return 3;
    }
    const char* yol = kalan == 3 ? argv[i + 2] : "/";
    const long t = tcp_bagla(ip, port);
    if (t < 0) {
        yaz("https: ");
        yaz(hata_metni(t));
        yaz("\n");
        return 1;
    }
    const uint64_t simdi = tarih();
    const bool iyi = kripto::tls_baglan(tls, t, ad, pin_metni ? pin : nullptr, simdi, BEKLE_MS);
    if (tls.iz_var) {
        yaz("https: parmak izi ");
        iz_yaz(tls.iz);
        yaz("\n");
    }
    if (!iyi) {
        const long kod = reddedildi(simdi);
        tcp_kapat(t);
        return kod;
    }
    yaz("https: TLS 1.3 CHACHA20-POLY1305 X25519, ECDSA P-256, parmak izi dogrulandi\n");
    if (!simdi) yaz("https: saat bilinmiyor, sertifika tarihi denetlenmedi\n");
    uint32_t n = ekle(0, "GET ");
    n = ekle(n, yol);
    n = ekle(n, " HTTP/1.0\r\nHost: ");
    n = ekle(n, ad ? ad : argv[i]);
    if (port != 443) {
        n = ekle(n, ":");
        n = ekle(n, argv[i + 1]);
    }
    n = ekle(n, "\r\nUser-Agent: RaidenOS-https\r\nConnection: close\r\n\r\n");
    long kod = 0;
    uint64_t toplam = 0;
    char son = '\n';
    const char* sonuc = nullptr;
    if (!kripto::tls_yaz(tls, istek, n)) sonuc = "istek gonderilemedi";
    while (!sonuc) {
        const long k = kripto::tls_oku(tls, tampon, sizeof tampon, BEKLE_MS);
        if (k > 0) {
            yaz(tampon, static_cast<uint64_t>(k));
            son = tampon[k - 1];
            toplam += static_cast<uint64_t>(k);
            if (toplam >= AZAMI_BAYT) sonuc = "sinira gelindi";
        } else if (!k) {
            sonuc = "sunucu duzgun kapatti";
        } else {
            kod = 1;
            sonuc = tls.kopuk ? "close_notify gelmeden kesildi" : tls.neden == kripto::NEDEN_UYARI ? "sunucu uyari gonderdi" : tls.uyari ? "protokol hatasi" : "zaman asimi";
        }
    }
    if (son != '\n') yaz("\n");
    yaz("https: ");
    yaz_sayi(toplam);
    yaz(" bayt, ");
    yaz(sonuc);
    if (tls.uyari || tls.gelen) {
        yaz(", uyari ");
        yaz_sayi(tls.uyari ? tls.uyari : tls.gelen);
    }
    yaz("\n");
    kripto::tls_bitir(tls);
    tcp_kapat(t);
    return kod;
}

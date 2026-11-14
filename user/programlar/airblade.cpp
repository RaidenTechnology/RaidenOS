#include "../rt/raiden.hpp"
#include "../rt/airblade_logo.hpp"
#include "../rt/esleme_ham.hpp"
#include "../rt/http_ham.hpp"
#include "../rt/tls_sunucu.hpp"

using namespace raiden;

namespace {

constexpr char STIL[] =
    ":root{color-scheme:dark}*{box-sizing:border-box}"
    "body{margin:0;min-height:100vh;display:grid;place-items:center;background:radial-gradient(circle at 50% 30%,#241f40,#0a0913 70%);color:#e6eefa;font:16px/1.5 system-ui,sans-serif}"
    "main{width:min(420px,calc(100% - 32px));padding:32px;border:1px solid #2f2950;border-radius:20px;background:#13112299;text-align:center}"
    "img{display:block;margin:0 auto 8px}h1{margin:0 0 8px;font-size:28px;letter-spacing:.04em}"
    "input{width:100%;padding:12px;margin:12px 0;border:1px solid #57527e;border-radius:10px;background:#0a0913;color:#e6eefa;font:600 28px/1 ui-monospace,monospace;letter-spacing:.4em;text-align:center}"
    "button{width:100%;padding:12px;border:0;border-radius:10px;background:#ff2d4b;color:#fff;font:600 17px system-ui,sans-serif;cursor:pointer}"
    ".uyari{color:#ff8a9a}.tamam{color:#7ff5ff}.iz{margin-top:20px;font:12px/1.7 ui-monospace,monospace;color:#8699ba}"
    "dl{display:grid;grid-template-columns:auto 1fr;gap:6px 16px;text-align:left}dt{color:#8699ba}dd{margin:0}";

constexpr char BAS[] =
    "<!doctype html><html lang=\"tr\"><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>AirBlade</title><link rel=\"icon\" href=\"/logo.svg\"><link rel=\"stylesheet\" href=\"/stil.css\"></head>"
    "<body><main><img src=\"/logo.svg\" alt=\"\" width=\"96\" height=\"96\"><h1>AirBlade</h1>";
constexpr char SON[] = "</main></body></html>";
constexpr char FORM[] =
    "<p>RaidenOS ekranındaki 6 haneli eşleme kodunu gir.</p>"
    "<form method=\"post\" action=\"/esle\"><input name=\"kod\" inputmode=\"numeric\" autocomplete=\"one-time-code\" pattern=\"[0-9]{6}\" maxlength=\"6\" required autofocus>"
    "<button>Eşle</button></form>";
constexpr char HTML[] = "text/html; charset=utf-8";
constexpr char METIN[] = "text/plain; charset=utf-8";
constexpr char JSON[] = "application/json";

kripto::TlsSunucu sun;
esleme::Durum es;
http::Istek istek;
uint8_t gizli[kripto::P256_GIZLI_BOY];
uint8_t sert[512];
uint32_t sert_boy;
char iz[3 * kripto::OZET_BOY];
char ham[http::BASLIK_AZAMI + http::GOVDE_AZAMI];
char sayfa[4096];
char cikti[8192];
uint64_t baslangic, istek_sayisi;

bool anahtar_kur()
{
    uint8_t acik[kripto::P256_ACIK_BOY], seri[16];
    bool iyi = false;
    for (int i = 0; i < 8 && !iyi; i++) {
        if (rastgele(gizli, sizeof gizli) != sizeof gizli) return false;
        iyi = kripto::p256_acik(acik, gizli);
    }
    if (!iyi || rastgele(seri, sizeof seri) != sizeof seri) return false;
    sert_boy = kripto::tls_sertifika(sert, sizeof sert, gizli, seri, "airblade", "260101000000Z", "361231235959Z", nullptr);
    if (!sert_boy) return false;
    uint8_t oz[kripto::OZET_BOY];
    kripto::ozet(sert, sert_boy, oz);
    static constexpr char H[] = "0123456789ABCDEF";
    for (uint32_t i = 0; i < kripto::OZET_BOY; i++) {
        iz[3 * i] = H[oz[i] >> 4];
        iz[3 * i + 1] = H[oz[i] & 15];
        iz[3 * i + 2] = ':';
    }
    iz[3 * kripto::OZET_BOY - 1] = 0;
    return true;
}

bool kod_yenile()
{
    uint8_t r[4];
    for (int i = 0; i < 16; i++) {
        if (rastgele(r, sizeof r) != sizeof r) break;
        if (esleme::kod_kur(es, r)) {
            yaz("airblade: esleme kodu ");
            yaz(es.kod);
            yaz("\n");
            return true;
        }
    }
    es.kilitli = true;
    return false;
}

uint16_t yolla(uint16_t kod, const char* tur, const char* govde, uint32_t boy, const char* ek = nullptr)
{
    const uint32_t n = http::cevap(cikti, sizeof cikti, kod, tur, govde, boy, ek);
    if (n) kripto::tls_yaz(sun, cikti, n);
    return kod;
}

uint16_t metin(uint16_t kod, const char* ek = nullptr)
{
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    y.sayi(kod);
    y.ekle(" ");
    y.ekle(http::gerekce(kod));
    y.ekle("\n");
    return yolla(kod, METIN, sayfa, y.n, ek);
}

uint16_t html(uint16_t kod, http::Yazici& y)
{
    y.ekle(SON);
    return y.tasti ? metin(500) : yolla(kod, HTML, sayfa, y.n);
}

uint16_t esleme_sayfasi(uint16_t kod, const char* uyari)
{
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    y.ekle(BAS);
    if (es.kilitli) {
        y.ekle("<p class=\"uyari\">Eşleme kilitlendi. RaidenOS'ta AirBlade'i yeniden başlat.</p>");
    } else if (es.eslendi) {
        y.ekle("<p class=\"uyari\">Bu AirBlade başka bir cihazla eşlendi.</p>");
    } else {
        y.ekle(FORM);
        if (uyari) {
            y.ekle("<p class=\"uyari\">");
            y.ekle(uyari);
            y.ekle("</p>");
        }
    }
    y.ekle("<p class=\"iz\">Sertifika parmak izi (SHA-256)<br>");
    for (uint32_t i = 0; iz[i]; i++) {
        y.ekle(iz + i, 1);
        if (iz[i] == ':') y.ekle("<wbr>");
    }
    y.ekle("</p>");
    return html(kod, y);
}

uint16_t pano()
{
    const uint64_t sn = (saat_ms() - baslangic) / 1000;
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    y.ekle(BAS);
    y.ekle("<p class=\"tamam\">Bu cihaz eşlendi.</p><dl><dt>Çalışma süresi</dt><dd>");
    y.sayi(static_cast<uint32_t>(sn / 60));
    y.ekle(" dk ");
    y.sayi(static_cast<uint32_t>(sn % 60));
    y.ekle(" sn</dd><dt>İstek</dt><dd>");
    y.sayi(static_cast<uint32_t>(istek_sayisi));
    y.ekle("</dd><dt>Bağlantı</dt><dd>TLS 1.3, ChaCha20-Poly1305, X25519</dd></dl>");
    return html(200, y);
}

uint16_t durum(bool yetkili)
{
    if (!yetkili) return yolla(401, JSON, "{\"eslendi\":false}", 17);
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    y.ekle("{\"eslendi\":true,\"sure_ms\":");
    y.sayi(static_cast<uint32_t>(saat_ms() - baslangic));
    y.ekle(",\"istek\":");
    y.sayi(static_cast<uint32_t>(istek_sayisi));
    y.ekle("}");
    return yolla(200, JSON, sayfa, y.n);
}

bool koken_dogru()
{
    if (!istek.koken_var) return false;
    const char* k = istek.koken;
    for (const char* p = "https://"; *p; p++, k++)
        if (*k != *p) return false;
    return ayni(k, istek.makine);
}

uint16_t esle(int32_t s)
{
    if (!koken_dogru()) return metin(403);
    char kod[8];
    if (!http::form_al(ham + s, istek.govde_boy, "kod", kod, sizeof kod)) kod[0] = 0;
    switch (esleme::dene(es, kod)) {
    case esleme::SONUC_TAMAM: {
        if (rastgele(es.belirtec, sizeof es.belirtec) != sizeof es.belirtec) {
            es.eslendi = false;
            es.kilitli = true;
            return metin(500);
        }
        char ek[160];
        http::Yazici y{ek, 0, sizeof ek, false};
        y.ekle("Set-Cookie: ");
        y.ekle(http::CEREZ_ADI);
        y.ekle("=");
        char h[2 * esleme::BELIRTEC_BOY + 1];
        esleme::onaltili(es.belirtec, esleme::BELIRTEC_BOY, h);
        y.ekle(h);
        kripto::sil(h, sizeof h);
        y.ekle("; Path=/; Secure; HttpOnly; SameSite=Strict\r\nLocation: /\r\n");
        y.ekle("", 1);
        yaz("airblade: cihaz eslendi\n");
        const uint16_t r = y.tasti ? metin(500) : yolla(303, nullptr, "", 0, ek);
        kripto::sil(ek, sizeof ek);
        return r;
    }
    case esleme::SONUC_YANLIS:
        yaz("airblade: yanlis kod\n");
        uyu(1000);
        return esleme_sayfasi(403, "Kod yanlış.");
    case esleme::SONUC_YENI_KOD:
        yaz("airblade: yanlis kod, kod yenilendi\n");
        uyu(1000);
        kod_yenile();
        return esleme_sayfasi(403, "Kod üç kez yanlış girildi; ekrandaki yeni kodu gir.");
    case esleme::SONUC_KILITLI:
        yaz("airblade: esleme kilitli\n");
        return esleme_sayfasi(423, nullptr);
    case esleme::SONUC_ESLENMIS:
        break;
    }
    return metin(409);
}

uint16_t isle(int32_t s)
{
    if (s < 0) return metin(static_cast<uint16_t>(-s));
    for (char* p = istek.yol; *p; p++) {
        if (*p == '?') {
            *p = 0;
            break;
        }
    }
    const bool get = istek.yontem == http::YONTEM_GET;
    const bool yetkili = istek.cerez[0] && esleme::belirtec_dogru(es, istek.cerez);
    const char* yol = istek.yol;
    if (ayni(yol, "/esle")) return get ? metin(405, "Allow: POST\r\n") : esle(s);
    const bool bilinen = ayni(yol, "/") || ayni(yol, "/logo.svg") || ayni(yol, "/stil.css") || ayni(yol, "/durum");
    if (!bilinen) return metin(404);
    if (!get) return metin(405, "Allow: GET\r\n");
    if (ayni(yol, "/logo.svg")) return yolla(200, "image/svg+xml", airblade::LOGO, sizeof airblade::LOGO - 1);
    if (ayni(yol, "/stil.css")) return yolla(200, "text/css; charset=utf-8", STIL, sizeof STIL - 1);
    if (ayni(yol, "/durum")) return durum(yetkili);
    if (yetkili) return pano();
    return esleme_sayfasi(es.kilitli ? 423 : es.eslendi ? 403 : 200, nullptr);
}

int32_t istek_oku()
{
    uint32_t dolu = 0;
    const uint64_t bitis = saat_ms() + 5000;
    for (;;) {
        const int32_t s = http::coz(ham, dolu, istek);
        if (s < 0) return s;
        if (s > 0 && dolu >= static_cast<uint32_t>(s) + istek.govde_boy) return s;
        const uint64_t simdi = saat_ms();
        if (simdi >= bitis) return -408;
        const long k = kripto::tls_oku(sun, ham + dolu, sizeof ham - dolu, static_cast<uint32_t>(bitis - simdi));
        if (k == 0) return 0;
        if (k < 0) return sun.kapandi || saat_ms() + 100 < bitis ? 0 : -408;
        dolu += static_cast<uint32_t>(k);
    }
}

void hizmet(long t)
{
    if (!kripto::tls_kabul(sun, t, gizli, sert, sert_boy, 10000)) {
        yaz("airblade: el sikisma reddedildi\n");
        return;
    }
    const int32_t s = istek_oku();
    if (!s) return;
    istek_sayisi++;
    const uint16_t kod = isle(s);
    yaz("airblade: istek ");
    yaz_sayi(istek_sayisi);
    if (s > 0) {
        yaz(istek.yontem == http::YONTEM_GET ? " GET " : " POST ");
        yaz(istek.yol);
    } else {
        yaz(" bozuk");
    }
    yaz(" -> ");
    yaz_sayi(kod);
    yaz("\n");
}

}

extern "C" long ana(long argc, char** argv)
{
    long adet = -1;
    if (argc == 2) {
        adet = 0;
        for (const char* p = argv[1]; *p; p++) {
            if (*p < '0' || *p > '9' || adet > 1000) return 1;
            adet = adet * 10 + (*p - '0');
        }
        if (!adet) return 1;
    } else if (argc != 1) {
        return 1;
    }
    const long d = tcp_dinle(8443);
    if (d == HATA_IZIN) {
        yaz("airblade: +dinle izni gerekli\n");
        return 1;
    }
    if (d < 0) {
        yaz("airblade: 8443 acilamadi: ");
        yaz(hata_metni(d));
        yaz("\n");
        return 3;
    }
    if (!anahtar_kur() || !kod_yenile()) return 2;
    yaz("airblade: parmak izi ");
    yaz(iz);
    yaz("\nairblade: 8443 dinleniyor\n");
    baslangic = saat_ms();
    for (long i = 0; adet < 0 || i < adet;) {
        const long t = tcp_kabul(d, 60000);
        if (t == HATA_ZAMAN_ASIMI) continue;
        if (t < 0) return 4;
        i++;
        hizmet(t);
        kripto::tls_bitir(sun);
        tcp_kapat(t);
    }
    tcp_dinle_kapat(d);
    kripto::sil(&es, sizeof es);
    kripto::sil(gizli, sizeof gizli);
    yaz("airblade: bitti\n");
    return 0;
}

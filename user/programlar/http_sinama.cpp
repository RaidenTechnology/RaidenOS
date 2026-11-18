#include "../rt/raiden.hpp"
#include "../rt/aktarim_ham.hpp"
#include "../rt/cihaz_ham.hpp"
#include "../rt/esleme_ham.hpp"
#include "../rt/ozellik_ham.hpp"

using namespace raiden;

namespace {

int durum = 0;
const char* ilk_hata = nullptr;
http::Istek r;
char tampon[6000];

void dene(bool iyi, const char* ad)
{
    durum++;
    if (!iyi && !ilk_hata) ilk_hata = ad;
}

int32_t c(const char* s) { return http::coz(s, static_cast<uint32_t>(uzunluk(s)), r); }

uint32_t ekle(uint32_t n, const char* s)
{
    while (*s) tampon[n++] = *s++;
    return n;
}

uint32_t doldur(uint32_t n, char v, uint32_t k)
{
    for (uint32_t i = 0; i < k; i++) tampon[n++] = v;
    return n;
}

int32_t yol_dene(uint32_t boy)
{
    uint32_t n = ekle(0, "GET /");
    n = doldur(n, 'a', boy - 1);
    n = ekle(n, " HTTP/1.1\r\nHost: a\r\n\r\n");
    return http::coz(tampon, n, r);
}

int32_t alan_dene(uint32_t adet)
{
    uint32_t n = ekle(0, "GET / HTTP/1.1\r\nHost: a\r\n");
    for (uint32_t i = 1; i < adet; i++) n = ekle(n, "X: y\r\n");
    n = ekle(n, "\r\n");
    return http::coz(tampon, n, r);
}

int32_t boy_dene(uint32_t toplam)
{
    uint32_t n = ekle(0, "GET / HTTP/1.1\r\nHost: a\r\nX: ");
    n = doldur(n, 'b', toplam - n - 4);
    n = ekle(n, "\r\n\r\n");
    return http::coz(tampon, n, r);
}

void coz_sina()
{
    const char* g = "GET /durum?x=1 HTTP/1.1\r\nHost:   10.0.2.15:8443  \r\nCookie: a=b; __Host-ab=abc; c=d\r\nOrigin: https://x\r\n\r\n";
    const int32_t gn = static_cast<int32_t>(uzunluk(g));
    dene(c(g) == gn && r.yontem == http::YONTEM_GET && !r.surum10 && ayni(r.yol, "/durum?x=1") && ayni(r.makine, "10.0.2.15:8443") && ayni(r.cerez, "abc") && r.koken_var && ayni(r.koken, "https://x") && r.baslik_boy == static_cast<uint32_t>(gn), "get");
    dene(http::coz(g, static_cast<uint32_t>(gn - 1), r) == 0, "yarim");
    dene(http::coz(g, 0, r) == 0, "bos");
    dene(c("POST /esle HTTP/1.1\r\nhost: a\r\nCONTENT-LENGTH: 10\r\n\r\n") > 0 && r.govde_boy == 10 && r.yontem == http::YONTEM_POST && !r.koken_var && !r.cerez[0], "post");
    dene(c("POST /esle HTTP/1.1\r\nHost: a\r\n\r\n") == -411, "uzunluksuz");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1\r\nContent-Length: 1\r\n\r\n") == -400, "cift uzunluk");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1025\r\n\r\n") == -413, "buyuk govde");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1024\r\n\r\n") > 0 && r.govde_boy == 1024, "sinir govde");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 99999999999999999999\r\n\r\n") == -413, "tasan uzunluk");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 4294967296\r\n\r\n") == -413, "sarmal uzunluk");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 1x\r\n\r\n") == -400, "harfli uzunluk");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length: +1\r\n\r\n") == -400, "isaretli uzunluk");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nContent-Length:\r\n\r\n") == -400, "bos uzunluk");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nContent-Length: 0\r\n\r\n") > 0 && !r.govde_boy, "get sifir govde");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nContent-Length: 2\r\n\r\n") == -400, "get govde");
    dene(c("POST / HTTP/1.1\r\nHost: a\r\nTransfer-Encoding: chunked\r\nContent-Length: 1\r\n\r\n") == -501, "parcali");
    dene(c("BREW / HTTP/1.1\r\nHost: a\r\n\r\n") == -501, "yontem");
    dene(c("get / HTTP/1.1\r\nHost: a\r\n\r\n") == -501, "kucuk yontem");
    dene(c(" / HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "bos yontem");
    dene(c("G(T / HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "bozuk yontem");
    dene(c("GET\r\nHost: a\r\n\r\n") == -400, "yalniz yontem");
    dene(c("GET / HTTP/2.0\r\nHost: a\r\n\r\n") == -505, "surum");
    dene(c("GET / HTTP/1.1 \r\nHost: a\r\n\r\n") == -400, "surum bosluk");
    dene(c("GET / HTTX/1.1\r\nHost: a\r\n\r\n") == -400, "surum ad");
    dene(c("GET / HTTP/1.x\r\nHost: a\r\n\r\n") == -400, "surum harf");
    dene(c("GET /\r\nHost: a\r\n\r\n") == -400, "surumsuz");
    dene(c("GET / HTTP/1.0\r\n\r\n") > 0 && r.surum10 && !r.makine[0], "1.0 makinesiz");
    dene(c("GET / HTTP/1.1\r\n\r\n") == -400, "makinesiz");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nHost: b\r\n\r\n") == -400, "cift makine");
    dene(c("GET / HTTP/1.1\r\nHost:\r\n\r\n") == -400, "bos makine");
    dene(c("GET x HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "yol slash");
    dene(c("GET http://a/ HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "mutlak yol");
    dene(c("GET  / HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "cift bosluk");
    dene(c("GET /\x7f HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "yol del");
    dene(c("GET /\xc3\xa7 HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "yol ascii disi");
    dene(yol_dene(http::YOL_AZAMI - 1) > 0 && uzunluk(r.yol) == http::YOL_AZAMI - 1, "yol sinir");
    dene(yol_dene(http::YOL_AZAMI) == -414, "yol uzun");
    dene(c("GET / HTTP/1.1\nHost: a\n\n") == -400, "ciplak lf");
    dene(c("\nGET / HTTP/1.1\r\nHost: a\r\n\r\n") == -400, "bastaki lf");
    dene(c("GET / HTTP/1.1\r\nHost: a\rb\r\n\r\n") == -400, "ciplak cr");
    dene(c("GET / HTTP/1.0\rXHost: a\r\n\r\n") == -400, "surumde ciplak cr");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\n X: y\r\n\r\n") == -400, "katlama");
    dene(c("GET / HTTP/1.1\r\nHost : a\r\n\r\n") == -400, "ad bosluk");
    dene(c("GET / HTTP/1.1\r\n: a\r\nHost: a\r\n\r\n") == -400, "bos ad");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nBozuk\r\n\r\n") == -400, "iki noktasiz");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nX-A: b\x01\r\n\r\n") == -400, "denetim karakteri");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nX-A: b\x7f\r\n\r\n") == -400, "del karakteri");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nX-A: \xc3\xa7\r\n\r\n") == -400, "ascii disi");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nX-A: \tb c \t\r\n\r\n") > 0, "sekmeli deger");
    dene(alan_dene(32) > 0, "alan sinir");
    dene(alan_dene(33) == -431, "alan fazla");
    dene(boy_dene(4096) == 4096, "baslik sinir");
    dene(boy_dene(4097) == -431, "baslik uzun");
    uint32_t n = ekle(0, "GET / HTTP/1.1\r\nHost: a\r\nX: ");
    n = doldur(n, 'c', 4100 - n);
    dene(http::coz(tampon, n, r) == -431 && http::coz(tampon, 4095, r) == 0, "sonsuz baslik");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nCookie: a=1\r\nCookie: b=2\r\n\r\n") == -400, "cift cerez alani");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nCookie: __Host-ab=1; __Host-ab=2\r\n\r\n") > 0 && !r.cerez[0], "cift cerez");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nCookie: ab=1; x__Host-ab=2; __Host-abc=3\r\n\r\n") > 0 && !r.cerez[0], "benzer cerez");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nCookie: __Host-ab=\r\n\r\n") > 0 && !r.cerez[0], "bos cerez");
    n = ekle(0, "GET / HTTP/1.1\r\nHost: a\r\nCookie: __Host-ab=");
    n = doldur(n, 'd', 64);
    n = ekle(n, "\r\n\r\n");
    dene(http::coz(tampon, n, r) > 0 && uzunluk(r.cerez) == 64, "cerez sinir");
    n = ekle(0, "GET / HTTP/1.1\r\nHost: a\r\nCookie: __Host-ab=");
    n = doldur(n, 'd', 65);
    n = ekle(n, "\r\n\r\n");
    dene(http::coz(tampon, n, r) > 0 && !r.cerez[0], "cerez uzun");
    dene(c("GET / HTTP/1.1\r\nHost: a\r\nOrigin: x\r\nOrigin: y\r\n\r\n") == -400, "cift koken");
    n = ekle(0, "POST / HTTP/1.1\r\nHost: a\r\nContent-Length: 0\r\nOrigin: https://");
    n = doldur(n, 'e', 100);
    n = ekle(n, "\r\n\r\n");
    dene(http::coz(tampon, n, r) > 0 && r.koken_var && !r.koken[0], "koken uzun");
    n = ekle(0, "GET / HTTP/1.1\r\nHost: ");
    n = doldur(n, 'f', 96);
    n = ekle(n, "\r\n\r\n");
    dene(http::coz(tampon, n, r) == -400, "makine uzun");
    const char* boru = "GET / HTTP/1.1\r\nHost: a\r\n\r\nGET /x HTTP/1.1\r\nHost: a\r\n\r\n";
    dene(c(boru) == 27 && ayni(r.yol, "/"), "ardisik istek");
}

void form_sina()
{
    char d[7];
    dene(http::form_al("kod=123456", 10, "kod", d, sizeof d) && ayni(d, "123456"), "form tek");
    dene(http::form_al("a=1&kod=12&b=2", 14, "kod", d, sizeof d) && ayni(d, "12"), "form orta");
    dene(!http::form_al("kodx=1", 6, "kod", d, sizeof d), "form benzer");
    dene(!http::form_al("xkod=1", 6, "kod", d, sizeof d), "form onek");
    dene(!http::form_al("kod=1&kod=2", 11, "kod", d, sizeof d), "form cift");
    dene(http::form_al("kod=", 4, "kod", d, sizeof d) && !d[0], "form bos");
    dene(!http::form_al("kod=1234567", 11, "kod", d, sizeof d), "form uzun");
    dene(!http::form_al("", 0, "kod", d, sizeof d), "form yok");
    dene(!http::form_al("kod", 3, "kod", d, sizeof d), "form esitsiz");
    dene(http::form_al("kod=99&", 7, "kod", d, sizeof d) && ayni(d, "99"), "form son ve");
    dene(http::form_al("kod=12345678", 6, "kod", d, sizeof d) && ayni(d, "12"), "form boy");
}

bool icerir(const char* s, uint32_t n, const char* a)
{
    const uint64_t k = uzunluk(a);
    for (uint32_t i = 0; i + k <= n; i++) {
        uint64_t j = 0;
        while (j < k && s[i + j] == a[j]) j++;
        if (j == k) return true;
    }
    return false;
}

void cevap_sina()
{
    const uint32_t n = http::cevap(tampon, sizeof tampon, 404, "text/plain", "xyz", 3);
    const char* bas = "HTTP/1.1 404 Not Found\r\n";
    bool basta = n > 24;
    for (uint32_t i = 0; basta && i < 24; i++) basta = tampon[i] == bas[i];
    dene(basta, "cevap satiri");
    dene(icerir(tampon, n, "\r\nContent-Length: 3\r\nConnection: close\r\n\r\nxyz") && tampon[n - 1] == 'z', "cevap govde");
    dene(icerir(tampon, n, http::GUVENLIK) && icerir(tampon, n, "Content-Type: text/plain\r\n"), "cevap guvenlik");
    dene(http::cevap(tampon, n, 404, "text/plain", "xyz", 3) == n && !http::cevap(tampon, n - 1, 404, "text/plain", "xyz", 3), "cevap sigma");
    const uint32_t m = http::cevap(tampon, sizeof tampon, 303, nullptr, "", 0, "Location: /\r\n");
    dene(icerir(tampon, m, "Content-Length: 0\r\nConnection: close\r\nLocation: /\r\n\r\n") && !icerir(tampon, m, "\r\nContent-Type:") && icerir(tampon, m, "303 See Other"), "cevap ek");
    dene(icerir(tampon, http::cevap(tampon, sizeof tampon, 599, nullptr, "", 0), "599 Internal Server Error"), "cevap bilinmeyen");
    const uint32_t b = http::cevap(tampon, sizeof tampon, 201, "application/octet-stream", nullptr, 70000);
    dene(b && icerir(tampon, b, "201 Created\r\n") && icerir(tampon, b, "Content-Length: 70000\r\n") && tampon[b - 1] == '\n' && tampon[b - 3] == '\n', "cevap yalniz baslik");
    dene(icerir(tampon, http::cevap(tampon, sizeof tampon, 507, nullptr, "", 0), "507 Insufficient Storage"), "cevap 507");
    http::Yazici y{tampon, 0, 20, false};
    y.sayi(0);
    y.sayi(4294967295u);
    dene(y.n == 11 && tampon[0] == '0' && tampon[1] == '4' && tampon[10] == '5' && !y.tasti, "sayi");
    y.ekle("0123456789");
    dene(y.tasti && y.n == 11, "yazici tasma");
}

void esleme_sina()
{
    esleme::Durum d{};
    const uint8_t sifir[4] = {0, 0, 0, 0}, ust[4] = {0xFF, 0xF1, 0x3D, 0x80}, alt[4] = {0xFF, 0xF1, 0x3D, 0x7F};
    const uint8_t dokuz[4] = {0x00, 0x0F, 0x42, 0x3F}, milyon[4] = {0x00, 0x0F, 0x42, 0x40}, karisik[4] = {0x12, 0x34, 0x56, 0x78};
    dene(esleme::dene(d, "000000") == esleme::SONUC_KILITLI, "kodsuz");
    dene(!esleme::kod_kur(d, ust) && !d.kodlu, "kod red");
    dene(esleme::kod_kur(d, alt) && ayni(d.kod, "999999"), "kod ust sinir");
    dene(esleme::kod_kur(d, dokuz) && ayni(d.kod, "999999"), "kod dokuz");
    dene(esleme::kod_kur(d, milyon) && ayni(d.kod, "000000"), "kod milyon");
    dene(esleme::kod_kur(d, karisik) && ayni(d.kod, "419896"), "kod karisik");
    dene(esleme::kod_kur(d, sifir) && ayni(d.kod, "000000") && d.kodlu, "kod sifir");
    dene(esleme::dene(d, "00000") == esleme::SONUC_YANLIS, "kisa kod");
    dene(esleme::dene(d, "0000000") == esleme::SONUC_YANLIS, "uzun kod");
    dene(esleme::dene(d, "000001") == esleme::SONUC_YENI_KOD && !d.kodlu && d.toplam_hata == 3, "uc hata");
    bool silindi = true;
    for (char k : d.kod) silindi = silindi && !k;
    dene(silindi, "kod silindi");
    dene(esleme::dene(d, "000000") == esleme::SONUC_KILITLI && d.toplam_hata == 3, "yeni kodsuz");
    esleme::kod_kur(d, karisik);
    dene(d.kod_hata == 0 && esleme::dene(d, "") == esleme::SONUC_YANLIS && d.kod_hata == 1, "hata sifirlandi");
    dene(esleme::dene(d, "419897") == esleme::SONUC_YANLIS, "dorduncu");
    dene(esleme::dene(d, "419898") == esleme::SONUC_YENI_KOD && d.toplam_hata == 6, "altinci");
    esleme::kod_kur(d, milyon);
    dene(esleme::dene(d, "1") == esleme::SONUC_YANLIS && esleme::dene(d, "2") == esleme::SONUC_YANLIS, "sekizinci");
    dene(esleme::dene(d, "3") == esleme::SONUC_KILITLI && d.kilitli && !d.kodlu, "dokuzuncu");
    esleme::kod_kur(d, milyon);
    dene(esleme::dene(d, "000000") == esleme::SONUC_KILITLI && !d.eslendi, "kilit kalici");

    esleme::Durum e{};
    esleme::kod_kur(e, karisik);
    dene(!esleme::belirtec_dogru(e, "0000000000000000000000000000000000000000000000000000000000000000"), "belirtec erken");
    dene(esleme::dene(e, "419896") == esleme::SONUC_TAMAM && e.eslendi && !e.kodlu && !e.kod[0], "dogru kod");
    dene(esleme::dene(e, "419896") == esleme::SONUC_ESLENMIS, "eslenmis");
    for (uint32_t i = 0; i < esleme::BELIRTEC_BOY; i++) e.belirtec[i] = static_cast<uint8_t>(i * 7 + 0xA0);
    char h[2 * esleme::BELIRTEC_BOY + 2];
    esleme::onaltili(e.belirtec, esleme::BELIRTEC_BOY, h);
    dene(h[0] == 'a' && h[1] == '0' && h[62] == '7' && h[63] == '9' && !h[64], "onaltili");
    dene(esleme::belirtec_dogru(e, h), "belirtec dogru");
    h[63] = '8';
    dene(!esleme::belirtec_dogru(e, h), "belirtec farkli");
    h[63] = '9';
    h[0] = 'A';
    dene(!esleme::belirtec_dogru(e, h), "belirtec buyuk harf");
    h[0] = 'g';
    dene(!esleme::belirtec_dogru(e, h), "belirtec harf disi");
    h[0] = 'a';
    h[64] = '0';
    h[65] = 0;
    dene(!esleme::belirtec_dogru(e, h), "belirtec uzun");
    h[63] = 0;
    dene(!esleme::belirtec_dogru(e, h), "belirtec kisa");
}

int32_t cz(const char* s, char* h, uint32_t azami) { return aktarim::yuzde_coz(s, static_cast<uint32_t>(uzunluk(s)), h, azami); }

bool ad(const char* s) { return aktarim::ad_dogru(s, static_cast<uint32_t>(uzunluk(s))); }

template <typename F>
bool yazdi(F f, const char* beklenen)
{
    http::Yazici y{tampon, 0, sizeof tampon - 1, false};
    f(y);
    tampon[y.n] = 0;
    return !y.tasti && ayni(tampon, beklenen);
}

void aktarim_sina()
{
    char h[64];
    dene(cz("a%20b", h, sizeof h) == 3 && ayni(h, "a b"), "yuzde bosluk");
    dene(cz("%C4%9f", h, sizeof h) == 2 && ayni(h, "\xC4\x9F"), "yuzde utf8");
    dene(cz("ab%41", h, sizeof h) == 3 && ayni(h, "abA"), "yuzde son");
    dene(cz("a+b", h, sizeof h) == 3 && ayni(h, "a+b"), "yuzde arti");
    dene(cz("%", h, sizeof h) < 0 && cz("%4", h, sizeof h) < 0 && cz("a%4", h, sizeof h) < 0 && aktarim::yuzde_coz("%4A", 2, h, sizeof h) < 0, "yuzde yarim");
    dene(cz("%4g", h, sizeof h) < 0 && cz("%g4", h, sizeof h) < 0, "yuzde harf");
    dene(cz("a%00b", h, sizeof h) < 0, "yuzde sifir");
    dene(cz("abc", h, 4) == 3 && cz("abc", h, 3) < 0, "yuzde sinir");
    dene(cz("", h, sizeof h) == 0 && !h[0], "yuzde bos");

    dene(ad("rapor.txt") && ad("a") && ad("a&b'c (1).txt") && ad("a%b"), "ad dogru");
    dene(ad("T\xC3\xBCrk\xC3\xA7" "e \xC4\x9F\xC3\xBC\xC5\x9F.txt") && ad("\xE2\x82\xAC"), "ad utf8");
    dene(!ad("") && !ad(".") && !ad("..") && !ad(".gizli"), "ad nokta");
    dene(!ad("a.") && !ad(" a") && !ad("a "), "ad uc");
    dene(!ad("a/b") && !ad("a\\b") && !ad("a:b") && !ad("a*b") && !ad("a?b"), "ad yasak 1");
    dene(!ad("a\"b") && !ad("a<b") && !ad("a>b") && !ad("a|b"), "ad yasak 2");
    dene(!ad("a\x01" "b") && !ad("a\x1F" "b") && !ad("a\x7F" "b") && !ad("a\tb"), "ad denetim");
    dene(!ad("\xC0\xAF") && !ad("\xC1\xBF") && !ad("a\xC4") && !ad("\xC4" "a") && !aktarim::ad_dogru("a\xC3\xBC", 2), "ad bozuk iki");
    dene(!ad("\xE0\x80\xAF") && !ad("\xED\xA0\x80") && !ad("a\xE2\x82") && !ad("\xE2\x82" "a") && !ad("\xED\xBF\xBF"), "ad bozuk uc");
    dene(!ad("\xF0\x9F\x98\x80") && !ad("\x80") && !ad("\xFF") && !ad("\xF1\x80\x80" "a") && !ad("\xF4\x8F\xBF" "a"), "ad dort bayt");
    dene(ad("\xED\x9F\xBF") && ad("\xEE\x80\x80") && ad("\xE0\xA0\x80"), "ad uc sinir");
    char uzun[aktarim::AD_AZAMI + 2];
    for (uint32_t i = 0; i <= aktarim::AD_AZAMI; i++) uzun[i] = 'u';
    uzun[aktarim::AD_AZAMI + 1] = 0;
    dene(!ad(uzun), "ad uzun");
    uzun[aktarim::AD_AZAMI] = 0;
    dene(ad(uzun), "ad sinir");

    dene(yazdi([](http::Yazici& y) { aktarim::yuzde_yaz(y, "a b/\xC4\x9F~-._Z9"); }, "a%20b%2F%C4%9F~-._Z9"), "yuzde yaz");
    dene(yazdi([](http::Yazici& y) { aktarim::html_yaz(y, "a&<>\"'b"); }, "a&amp;&lt;&gt;&quot;&#39;b"), "html yaz");
    dene(yazdi([](http::Yazici& y) { aktarim::json_yaz(y, "a\"\\\x01\x1F" "b"); }, "a\\\"\\\\\\u0001\\u001fb"), "json yaz");
    dene(yazdi([](http::Yazici& y) { aktarim::boy_yaz(y, 0); y.ekle("|"); aktarim::boy_yaz(y, 1023); }, "0 B|1023 B"), "boy bayt");
    dene(yazdi([](http::Yazici& y) { aktarim::boy_yaz(y, 1024); y.ekle("|"); aktarim::boy_yaz(y, 1048575); }, "1 KB|1023 KB"), "boy kb");
    dene(yazdi([](http::Yazici& y) { aktarim::boy_yaz(y, 1048576); y.ekle("|"); aktarim::boy_yaz(y, 1572864); }, "1,0 MB|1,5 MB"), "boy mb");

    const char* p = "POST /yukle/a HTTP/1.1\r\nHost: a\r\nContent-Length: 8388608\r\n\r\n";
    dene(c(p) == -413 && http::coz(p, static_cast<uint32_t>(uzunluk(p)), r, 8u << 20) > 0 && r.govde_boy == 8388608, "buyuk govde izni");
    p = "POST /yukle/a HTTP/1.1\r\nHost: a\r\nContent-Length: 8388609\r\n\r\n";
    dene(http::coz(p, static_cast<uint32_t>(uzunluk(p)), r, 8u << 20) == -413, "buyuk govde siniri");
}


constexpr char CIHAZ[] = "tur=telefon&sistem=Android%2014&tarayici=Chrome%20131&dil=tr-TR&saat=Europe%2FIstanbul&en=1080&boy=2400&oran=275&dokunma=5";
constexpr const char* CIHAZ_DEGER[] = {"telefon", "Android%2014", "Chrome%20131", "tr-TR", "Europe%2FIstanbul", "1080", "2400", "275", "5"};
cihaz::Bilgi cb;

bool ch(const char* s)
{
    cb = {};
    return cihaz::coz(s, static_cast<uint32_t>(uzunluk(s)), cb);
}

bool ch_ek(const char* ek)
{
    uint32_t n = ekle(0, CIHAZ);
    n = ekle(n, ek);
    tampon[n] = 0;
    return ch(tampon);
}

bool ch_alan(const char* ad, const char* deger, bool at = false)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < 9; i++) {
        const bool bu = ayni(cihaz::ALANLAR[i], ad);
        if (bu && at) continue;
        if (n) n = ekle(n, "&");
        n = ekle(n, cihaz::ALANLAR[i]);
        n = ekle(n, "=");
        n = ekle(n, bu ? deger : CIHAZ_DEGER[i]);
    }
    tampon[n] = 0;
    return ch(tampon);
}

bool ch_uzun(uint32_t k)
{
    char d[cihaz::METIN_AZAMI + 4];
    for (uint32_t i = 0; i < k; i++) d[i] = 's';
    d[k] = 0;
    return ch_alan("sistem", d);
}

void cihaz_sina()
{
    dene(ch(CIHAZ) && cb.var && cb.tur == cihaz::TUR_TELEFON && ayni(cb.sistem, "Android 14") && ayni(cb.tarayici, "Chrome 131") && ayni(cb.dil, "tr-TR") && ayni(cb.saat, "Europe/Istanbul"), "cihaz dogru");
    dene(cb.en == 1080 && cb.boy == 2400 && cb.oran == 275 && cb.dokunma == 5 && cb.cekirdek == cihaz::YOK && cb.bellek == cihaz::YOK && cb.pil == cihaz::YOK && cb.sarj == cihaz::YOK, "cihaz sayilar");
    dene(ch_ek("&cekirdek=8&bellek=4096&pil=80&sarj=1") && cb.cekirdek == 8 && cb.bellek == 4096 && cb.pil == 80 && cb.sarj == 1, "cihaz tam");
    dene(ch("dokunma=0&oran=100&boy=1&en=1&saat=UTC&dil=tr&tarayici=Chrome&sistem=Linux&tur=bilgisayar") && cb.tur == cihaz::TUR_BILGISAYAR && cb.dokunma == 0 && cb.en == 1, "cihaz sira");
    dene(ch_alan("tur", "tablet") && cb.tur == cihaz::TUR_TABLET && !ch_alan("tur", "telefo") && !ch_alan("tur", "telefonx") && !ch_alan("tur", "Telefon") && !ch_alan("tur", "yok"), "cihaz tur");
    dene(!ch("") && !ch_ek("&") && !ch_alan("dil", "") && !ch(CIHAZ + 1), "cihaz bos");
    dene(!ch_ek("&x=1") && !ch_ek("&=1") && !ch_ek("&en=5") && !ch_ek("&cekirdek") && !ch_ek("&cekirdekx=1") && !ch_ek("&cekirde=1"), "cihaz anahtar");
    bool eksik = false;
    for (uint32_t i = 0; i < 9; i++) eksik |= ch_alan(cihaz::ALANLAR[i], "", true);
    dene(!eksik && ch_alan("yok", ""), "cihaz eksik");
    dene(!ch_ek("&pil=5") && !ch_ek("&sarj=1") && !ch_ek("&pil=5&sarj=2") && !ch_ek("&pil=101&sarj=0"), "cihaz pil yanlis");
    dene(ch_ek("&sarj=0&pil=0") && cb.pil == 0 && cb.sarj == 0 && ch_ek("&pil=100&sarj=1") && cb.pil == 100, "cihaz pil sinir");
    dene(!ch_alan("en", "0") && ch_alan("en", "16384") && !ch_alan("en", "16385") && !ch_alan("en", "01") && !ch_alan("en", "1a") && !ch_alan("en", "-1"), "cihaz sayi");
    dene(!ch_alan("boy", "12345678") && !ch_alan("boy", "4294967297") &&!ch_alan("boy", "%2B1") && !ch_alan("boy", "1%20") && ch_alan("boy", "%31") && cb.boy == 1, "cihaz sayi kodlu");
    dene(!ch_alan("oran", "24") && ch_alan("oran", "25") && ch_alan("oran", "1000") && !ch_alan("oran", "1001") && ch_alan("dokunma", "256") && !ch_alan("dokunma", "257"), "cihaz oran");
    dene(!ch_ek("&cekirdek=0") && ch_ek("&cekirdek=1024") && !ch_ek("&cekirdek=1025") && !ch_ek("&bellek=127") && ch_ek("&bellek=128") && ch_ek("&bellek=1048576") && !ch_ek("&bellek=1048577"), "cihaz istege bagli");
    dene(!ch_alan("sistem", "%3Cb%3E") && !ch_alan("sistem", "a%26b") && !ch_alan("sistem", "a%22b") && !ch_alan("sistem", "a%2Fb") && !ch_alan("sistem", "a%3Ab") &&ch_alan("sistem", "Win%20(x64)_1.2-3") && ayni(cb.sistem, "Win (x64)_1.2-3"), "cihaz metin");
    dene(!ch_alan("sistem", "%20Android") && !ch_alan("sistem", "Android%20") && !ch_alan("sistem", "An%20%20d") && !ch_alan("sistem", "a") && ch_alan("sistem", "ab"), "cihaz bosluk");
    dene(!ch_alan("tarayici", "%C3%BC%C3%BC") && !ch_alan("tarayici", "a%0Ab") && !ch_alan("tarayici", "a%00b") && !ch_alan("tarayici", "a%7Fb") && !ch_alan("tarayici", "a%4"), "cihaz denetim");
    dene(!ch_alan("dil", "tr_TR") && !ch_alan("dil", "tr%20TR") && !ch_alan("dil", "tr.TR") && ch_alan("dil", "zh-Hant-TW"), "cihaz dil");
    dene(ch_alan("saat", "Etc%2FGMT%2B3") && ayni(cb.saat, "Etc/GMT+3") && !ch_alan("saat", "Europe%2FIst%20anbul") && !ch_alan("saat", "a.b") && !ch_alan("saat", "a(b)"), "cihaz saat");
    dene(ch_uzun(cihaz::METIN_AZAMI) && uzunluk(cb.sistem) == cihaz::METIN_AZAMI && !ch_uzun(cihaz::METIN_AZAMI + 1) && !ch_uzun(cihaz::METIN_AZAMI + 2), "cihaz uzun");
    cihaz::Bilgi k{};
    k.var = true;
    k.en = 7;
    dene(!cihaz::coz("en=1", 4, k) && k.var && k.en == 7, "cihaz bozulmaz");
    ch_ek("&cekirdek=8&bellek=4096&pil=80&sarj=1");
    dene(yazdi([](http::Yazici& y) { cihaz::satir_yaz(y, cb); }, "telefon, Android 14, Chrome 131, tr-TR, 1080x2400 @2,75, dokunma 5, 8 cekirdek, 4 GB, pil %80 sarjda, Europe/Istanbul"), "cihaz satir");
    ch("tur=bilgisayar&sistem=Linux&tarayici=Firefox%20133&dil=en&saat=UTC&en=1920&boy=1080&oran=100&dokunma=0&pil=5&sarj=0");
    dene(yazdi([](http::Yazici& y) { cihaz::satir_yaz(y, cb); }, "bilgisayar, Linux, Firefox 133, en, 1920x1080 @1, dokunma 0, pil %5 pilde, UTC"), "cihaz satir kisa");
    dene(yazdi([](http::Yazici& y) { constexpr uint32_t O[] = {100, 125, 250, 205, 210, 1000, 25}; for (uint32_t o : O) { cihaz::oran_yaz(y, o); y.ekle("|"); } }, "1|1,25|2,5|2,05|2,1|10|0,25|"), "cihaz oran yaz");
    dene(yazdi([](http::Yazici& y) { constexpr uint32_t B[] = {256, 1024, 1536, 8192, 1048576}; for (uint32_t b : B) { cihaz::bellek_yaz(y, b); y.ekle("|"); } }, "256 MB|1 GB|1536 MB|8 GB|1024 GB|"), "cihaz bellek yaz");
    dene(ayni(cihaz::tur_adi(cihaz::TUR_TABLET), "tablet") && ayni(cihaz::tur_adi(cihaz::TUR_TELEFON), "telefon") && ayni(cihaz::tur_adi(cihaz::TUR_YOK), "?"), "cihaz tur adi");
}

ozellik::Rapor orp;
ozellik::Durum od;

bool oz(const char* s)
{
    orp = {};
    return ozellik::coz(s, static_cast<uint32_t>(uzunluk(s)), orp);
}

bool oz_ek(const char* ek)
{
    uint32_t n = ekle(0, "fener=0&sessiz=0&rahatsiz=0");
    n = ekle(n, ek);
    tampon[n] = 0;
    return oz(tampon);
}

ozellik::Satir sc(const char* s, uint8_t& ad, bool& ac) { return ozellik::satir_coz(s, static_cast<uint32_t>(uzunluk(s)), ad, ac); }

void ozellik_sina()
{
    using namespace ozellik;
    dene(oz("fener=0&sessiz=1&rahatsiz=x") && orp.deger[O_FENER] == D_KAPALI && orp.deger[O_SESSIZ] == D_ACIK && orp.deger[O_RAHATSIZ] == D_YOK && !orp.sira && orp.sonuc == S_YOK, "ozellik rapor");
    dene(oz("rahatsiz=1&sira=7&fener=1&sonuc=tamam&sessiz=0") && orp.sira == 7 && orp.sonuc == S_TAMAM && orp.deger[O_RAHATSIZ] == D_ACIK && orp.deger[O_FENER] == D_ACIK, "ozellik sira");
    dene(oz_ek("&sira=999999999&sonuc=olmadi") && orp.sira == 999999999 && orp.sonuc == S_OLMADI && oz_ek("&sonuc=reddetti&sira=1") && orp.sonuc == S_REDDETTI && orp.sira == 1, "ozellik sonuc");
    dene(!oz("") && !oz("fener=0&sessiz=0") && !oz_ek("&") && !oz("fener=0&sessiz=0&rahatsiz") && !oz("&fener=0&sessiz=0&rahatsiz=0"), "ozellik eksik");
    dene(!oz_ek("&fener=1") && !oz_ek("&x=1") && !oz_ek("&=1") && !oz("Fener=0&sessiz=0&rahatsiz=0") && !oz("fene=0&sessiz=0&rahatsiz=0") && !oz("fenerr=0&sessiz=0&rahatsiz=0"), "ozellik anahtar");
    dene(!oz("fener=2&sessiz=0&rahatsiz=0") && !oz("fener=&sessiz=0&rahatsiz=0") && !oz("fener=00&sessiz=0&rahatsiz=0") && !oz("fener=X&sessiz=0&rahatsiz=0") && !oz("fener=%31&sessiz=0&rahatsiz=0"), "ozellik deger");
    dene(!oz_ek("&sira=1") && !oz_ek("&sonuc=tamam") && !oz_ek("&sira=0&sonuc=tamam") && !oz_ek("&sira=01&sonuc=tamam") && !oz_ek("&sira=1234567890&sonuc=tamam") && !oz_ek("&sira=1a&sonuc=tamam") && !oz_ek("&sira=&sonuc=tamam"), "ozellik sira yanlis");
    dene(!oz_ek("&sira=1&sonuc=Tamam") && !oz_ek("&sira=1&sonuc=") && !oz_ek("&sira=1&sira=1&sonuc=tamam") && !oz_ek("&sira=1&sonuc=tamam&sonuc=tamam") && !oz_ek("&sira=1&sonuc=olmadi&sonuc=tamam"), "ozellik sonuc yanlis");
    Rapor k{};
    k.sira = 5;
    dene(!coz("fener=1", 7, k) && k.sira == 5, "ozellik bozulmaz");
    dene(iste(od, O_FENER, true) == I_BAGLI_DEGIL && !od.bekliyor && !od.sira, "ozellik bagli degil");
    dene(yazdi([](http::Yazici& y) { liste_yaz(y, od); }, "fener bilinmiyor, sessiz bilinmiyor, rahatsiz bilinmiyor"), "ozellik liste bos");
    oz("fener=0&sessiz=1&rahatsiz=x");
    dene(isle(od, orp) == S_YOK && od.var && od.deger[O_SESSIZ] == D_ACIK && !od.bekliyor, "ozellik ilk rapor");
    dene(yazdi([](http::Yazici& y) { liste_yaz(y, od); }, "fener kapali, sessiz acik, rahatsiz yok"), "ozellik liste");
    dene(iste(od, O_RAHATSIZ, true) == I_DESTEK_YOK && iste(od, O_RAHATSIZ, false) == I_DESTEK_YOK && iste(od, O_SESSIZ, true) == I_ZATEN && iste(od, O_FENER, false) == I_ZATEN && !od.bekliyor && !od.sira, "ozellik ret");
    dene(yazdi([](http::Yazici& y) { cevap_yaz(y, od); }, "{\"sira\":0}"), "ozellik cevap bos");
    dene(iste(od, O_FENER, true) == I_TAMAM && od.bekliyor && od.komut.sira == 1 && od.komut.ad == O_FENER && od.komut.ac, "ozellik istek");
    dene(yazdi([](http::Yazici& y) { cevap_yaz(y, od); }, "{\"sira\":1,\"ad\":\"fener\",\"ac\":true}"), "ozellik cevap");
    dene(iste(od, O_SESSIZ, true) == I_YERINE && od.komut.sira == 2 && od.komut.ad == O_SESSIZ && od.komut.ac, "ozellik bekleyen zaten degil");
    dene(iste(od, O_SESSIZ, false) == I_YERINE && od.komut.sira == 3 && !od.komut.ac, "ozellik yerine");
    dene(yazdi([](http::Yazici& y) { cevap_yaz(y, od); }, "{\"sira\":3,\"ad\":\"sessiz\",\"ac\":false}"), "ozellik cevap kapat");
    oz("fener=1&sessiz=1&rahatsiz=x&sira=2&sonuc=tamam");
    dene(isle(od, orp) == S_ESKI && od.bekliyor && od.deger[O_FENER] == D_ACIK, "ozellik eski onay");
    oz("fener=1&sessiz=1&rahatsiz=x");
    dene(isle(od, orp) == S_YOK && od.bekliyor, "ozellik onaysiz rapor");
    oz("fener=1&sessiz=0&rahatsiz=x&sira=3&sonuc=tamam");
    dene(isle(od, orp) == S_TAMAM && !od.bekliyor && od.deger[O_SESSIZ] == D_KAPALI, "ozellik onay");
    dene(isle(od, orp) == S_ESKI && !od.bekliyor, "ozellik ikinci onay");
    dene(iste(od, O_FENER, false) == I_TAMAM && od.komut.sira == 4, "ozellik sira artar");
    oz("fener=1&sessiz=0&rahatsiz=0&sira=4&sonuc=reddetti");
    dene(isle(od, orp) == S_REDDETTI && !od.bekliyor && od.deger[O_RAHATSIZ] == D_KAPALI, "ozellik reddetti");
    uint8_t ad = 9;
    bool ac = false;
    dene(sc("fener ac\n", ad, ac) == K_DEGISTIR && ad == O_FENER && ac && sc("  rahatsiz   kapat  \n", ad, ac) == K_DEGISTIR && ad == O_RAHATSIZ && !ac, "ozellik satir");
    dene(sc("sessiz ac", ad, ac) == K_DEGISTIR && ad == O_SESSIZ && sc("\n", ad, ac) == K_BOS && sc("   \n", ad, ac) == K_BOS && sc("", ad, ac) == K_BOS, "ozellik satir bos");
    dene(sc("ozellikler\n", ad, ac) == K_LISTE && sc(" cik \n", ad, ac) == K_CIK && sc("ozellik\n", ad, ac) == K_YANLIS && sc("cikk\n", ad, ac) == K_YANLIS, "ozellik satir komut");
    ad = 9;
    dene(sc("fener\n", ad, ac) == K_YANLIS && sc("fener \n", ad, ac) == K_YANLIS && sc("fener a\n", ad, ac) == K_YANLIS && sc("fener acik\n", ad, ac) == K_YANLIS && sc("fener ac x\n", ad, ac) == K_YANLIS && ad == 9, "ozellik satir yanlis");
    dene(sc("wifi ac\n", ad, ac) == K_YANLIS && sc("Fener ac\n", ad, ac) == K_YANLIS && sc("fenerac\n", ad, ac) == K_YANLIS && sc("fener\tac\n", ad, ac) == K_YANLIS && ad == 9, "ozellik satir ad");
}

}

extern "C" long ana(long, char**)
{
    coz_sina();
    form_sina();
    cevap_sina();
    esleme_sina();
    aktarim_sina();
    cihaz_sina();
    ozellik_sina();
    if (ilk_hata) {
        yaz("http_sinama: HATA ");
        yaz(ilk_hata);
        yaz("\n");
        return 1;
    }
    yaz("http_sinama: ");
    yaz_sayi(static_cast<uint64_t>(durum));
    yaz(" durum dogru\n");
    return 0;
}

#include "../rt/raiden.hpp"
#include "../rt/esleme_ham.hpp"
#include "../rt/http_ham.hpp"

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
    dene(yol_dene(127) > 0 && uzunluk(r.yol) == 127, "yol sinir");
    dene(yol_dene(128) == -414, "yol uzun");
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

}

extern "C" long ana(long, char**)
{
    coz_sina();
    form_sina();
    cevap_sina();
    esleme_sina();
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

#include "../rt/raiden.hpp"
#include "../rt/airblade_logo.hpp"
#include "../rt/aktarim_ham.hpp"
#include "../rt/cihaz_ham.hpp"
#include "../rt/esleme_ham.hpp"
#include "../rt/ozellik_ham.hpp"
#include "../rt/tls_sunucu.hpp"
#include "../rt/tuval_ham.hpp"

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
    "dl{display:grid;grid-template-columns:auto 1fr;gap:6px 16px;text-align:left}dt{color:#8699ba}dd{margin:0}"
    "h2{margin:24px 0 8px;font-size:18px;text-align:left}ul{list-style:none;margin:0;padding:0;text-align:left}"
    "li{display:flex;justify-content:space-between;gap:12px;padding:8px 0;border-bottom:1px solid #2f2950}"
    "li a{color:#7ff5ff;overflow-wrap:anywhere}li span{color:#8699ba;white-space:nowrap}.bos{color:#8699ba}"
    "label{display:block;margin-top:16px;padding:12px;border-radius:10px;background:#ff2d4b;color:#fff;font-weight:600;cursor:pointer}";

constexpr char BETIK[] =
    "const g=document.getElementById('gonder'),i=document.getElementById('ileti');"
    "if(g)g.addEventListener('change',async()=>{try{for(const f of g.files){i.textContent=f.name+' gönderiliyor…';"
    "const r=await fetch('/yukle/'+encodeURIComponent(f.name),{method:'POST',body:f});"
    "if(!r.ok){i.textContent=f.name+': '+(await r.text());return}}location.reload()}"
    "catch(e){i.textContent='Bağlantı koptu.'}});"
    "if(!document.getElementById('cihaz'))(async()=>{const n=navigator,u=n.userAgent,k=n.maxTouchPoints|0,"
    "b=(r,a)=>{const m=u.match(r);return m&&a+' '+m[1].replace(/_/g,'.')},"
    "t=(d,r,y)=>{d=String(d||'').replace(r,'').trim().slice(0,40);return d.length>1?d:y},"
    "s=(d,a,z)=>Math.max(a,Math.min(z,Math.round(d)||a)),"
    "mac=/Mac OS X/.test(u)&&!/iP(hone|ad)/.test(u),"
    "v={tur:/iPad|Tablet/.test(u)||/Android/.test(u)&&!/Mobile/.test(u)||mac&&k>1?'tablet':/Mobi|iPhone|Android/.test(u)?'telefon':'bilgisayar',"
    "sistem:t(b(/Android ([\\d.]+)/,'Android')||b(/OS (\\d+)[_\\d]* like Mac/,'iOS')||(/Windows/.test(u)?'Windows':/CrOS/.test(u)?'ChromeOS':mac?(k>1?'iPadOS':'macOS'):/Linux/.test(u)?'Linux':''),/[^A-Za-z0-9 ._()-]/g,'Bilinmiyor'),"
    "tarayici:t(b(/Edg\\w*\\/(\\d+)/,'Edge')||b(/OPR\\/(\\d+)/,'Opera')||b(/SamsungBrowser\\/(\\d+)/,'Samsung')||b(/(?:Firefox|FxiOS)\\/(\\d+)/,'Firefox')||b(/(?:Chrome|CriOS)\\/(\\d+)/,'Chrome')||b(/Version\\/(\\d+).*Safari/,'Safari'),/[^A-Za-z0-9 ._()-]/g,'Bilinmiyor'),"
    "dil:t(n.language,/[^A-Za-z0-9-]/g,'und'),"
    "saat:t(Intl.DateTimeFormat().resolvedOptions().timeZone,/[^A-Za-z0-9_\\/+-]/g,'UTC'),"
    "en:s(screen.width,1,16384),boy:s(screen.height,1,16384),oran:s(devicePixelRatio*100,25,1000),dokunma:Math.min(k,256)};"
    "if(n.hardwareConcurrency>0)v.cekirdek=s(n.hardwareConcurrency,1,1024);"
    "if(n.deviceMemory>0)v.bellek=s(n.deviceMemory*1024,128,1048576);"
    "try{const p=await n.getBattery();v.pil=s(p.level*100,0,100);v.sarj=p.charging?1:0}catch(e){}"
    "try{const r=await fetch('/cihaz',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},"
    "body:Object.entries(v).map(([a,d])=>a+'='+encodeURIComponent(d)).join('&')});if(r.ok)location.reload()}catch(e){}})();";

constexpr char KLASOR[] = "/disk/airblade";
constexpr uint32_t YUKLEME_AZAMI = 8u << 20;
constexpr uint32_t LISTE_AZAMI = 64;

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
uint32_t ham_dolu;
char sayfa[32768];
char cikti[sizeof sayfa + 1024];
char akis[16384];
uint64_t baslangic, istek_sayisi;
bool yazilabilir;
uint64_t uzak;
cihaz::Bilgi bagli;
ozellik::Durum oz;
bool sessiz_istek, terminal = true, cikis_istendi;

constexpr uint32_t PG = 640, PV = 432, OLAY_SATIRI = 4, OLAY_ENI = 64;
constexpr uint32_t P_ZEMIN = 0x12121E, P_KIRMIZI = 0xFF2D4B, P_YAZI = 0xF0E6E6, P_SONUK = 0x8699BA, P_CAMGOBEGI = 0x7FF5FF, P_UYARI = 0xFF8A9A, P_CIZGI = 0x2F2950;
uint32_t ekran[PG * PV];
tuval::Tuval tv{ekran, PG, PV, 2};
long pencere;
bool kirli;
char olaylar[OLAY_SATIRI][OLAY_ENI];
uint32_t olay_bas, olay_adet;
char olay_satiri[OLAY_ENI];
uint32_t olay_n;

void olay_bitir()
{
    static constexpr char ON[] = "airblade: ";
    const char* s = olay_satiri;
    olay_satiri[olay_n] = 0;
    uint32_t i = 0;
    while (ON[i] && s[i] == ON[i]) i++;
    if (!ON[i]) s += i;
    char* hedef = olaylar[(olay_bas + olay_adet) % OLAY_SATIRI];
    if (olay_adet == OLAY_SATIRI) olay_bas = (olay_bas + 1) % OLAY_SATIRI;
    else olay_adet++;
    uint32_t n = 0;
    while (s[n] && n + 1 < OLAY_ENI) {
        hedef[n] = s[n];
        n++;
    }
    hedef[n] = 0;
    olay_n = 0;
    kirli = true;
}

void bildir(const char* s)
{
    yaz(s);
    for (; *s; s++) {
        if (*s == '\n') olay_bitir();
        else if (olay_n + 1 < OLAY_ENI) olay_satiri[olay_n++] = *s;
    }
}

void bildir_sayi(uint64_t d)
{
    char b[24];
    uint32_t i = sizeof b - 1;
    b[i] = 0;
    do {
        b[--i] = static_cast<char>('0' + d % 10);
        d /= 10;
    } while (d);
    bildir(b + i);
}

void kayit(const char* olay, const char* ad = nullptr, int64_t boy = -1)
{
    char m[DENETIM_METIN_AZAMI];
    http::Yazici y{m, 0, sizeof m, false};
    if (uzak) {
        const uint32_t ip = static_cast<uint32_t>(uzak >> 16);
        for (int i = 3; i >= 0; i--) {
            y.sayi(ip >> (i * 8) & 0xFF);
            y.ekle(i ? "." : " ");
        }
    }
    y.ekle(olay);
    if (boy >= 0) {
        y.ekle(" ");
        y.sayi(static_cast<uint32_t>(boy));
    }
    if (ad) {
        y.ekle(" ");
        y.ekle(ad);
    }
    denetim_ekle(m, y.n);
}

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
            bildir("airblade: esleme kodu ");
            bildir(es.kod);
            bildir("\n");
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

uint16_t ileti(uint16_t kod, const char* s)
{
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    y.ekle(s);
    y.ekle("\n");
    return yolla(kod, METIN, sayfa, y.n);
}

uint32_t yol_kur(char* h, const char* ad)
{
    uint32_t n = 0;
    for (const char* p = KLASOR; *p; p++) h[n++] = *p;
    h[n++] = '/';
    for (; *ad; ad++) h[n++] = *ad;
    h[n] = 0;
    return n;
}

template <typename F>
uint32_t dolas(F f)
{
    DizinGirdisi g;
    uint32_t adet = 0;
    for (uint64_t i = 0; adet < LISTE_AZAMI && dizin_oku(KLASOR, sizeof KLASOR - 1, i, &g) == 1; i++) {
        if (g.dizin || !aktarim::ad_dogru(g.ad, static_cast<uint32_t>(uzunluk(g.ad)))) continue;
        f(g);
        adet++;
    }
    return adet;
}

bool diske_yaz(long t, const char* p, uint32_t n)
{
    while (n) {
        const uint32_t k = n < GIRIS_CIKIS_AZAMI ? n : static_cast<uint32_t>(GIRIS_CIKIS_AZAMI);
        if (dosya_yaz(t, p, k) != static_cast<long>(k)) return false;
        p += k;
        n -= k;
    }
    return true;
}

uint32_t diskten_oku(long t, char* p, uint32_t n)
{
    uint32_t dolu = 0;
    while (dolu < n) {
        const uint32_t k = n - dolu < GIRIS_CIKIS_AZAMI ? n - dolu : static_cast<uint32_t>(GIRIS_CIKIS_AZAMI);
        const long r = dosya_oku(t, p + dolu, k);
        if (r <= 0) break;
        dolu += static_cast<uint32_t>(r);
    }
    return dolu;
}

const char* onek(const char* yol, const char* on)
{
    for (; *on; on++, yol++)
        if (*yol != *on) return nullptr;
    return yol;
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

void cihaz_yaz(http::Yazici& y)
{
    y.ekle("<h2>Bu cihaz</h2><dl id=\"cihaz\"><dt>Tür</dt><dd>");
    y.ekle(cihaz::tur_adi(bagli.tur));
    y.ekle("</dd><dt>Sistem</dt><dd>");
    aktarim::html_yaz(y, bagli.sistem);
    y.ekle("</dd><dt>Tarayıcı</dt><dd>");
    aktarim::html_yaz(y, bagli.tarayici);
    y.ekle("</dd><dt>Dil</dt><dd>");
    aktarim::html_yaz(y, bagli.dil);
    y.ekle("</dd><dt>Ekran</dt><dd>");
    y.sayi(bagli.en);
    y.ekle(" × ");
    y.sayi(bagli.boy);
    y.ekle(", ölçek ");
    cihaz::oran_yaz(y, bagli.oran);
    y.ekle("</dd><dt>Dokunma</dt><dd>");
    if (bagli.dokunma) {
        y.sayi(bagli.dokunma);
        y.ekle(" nokta");
    } else {
        y.ekle("yok");
    }
    if (bagli.cekirdek != cihaz::YOK) {
        y.ekle("</dd><dt>Çekirdek</dt><dd>");
        y.sayi(bagli.cekirdek);
    }
    if (bagli.bellek != cihaz::YOK) {
        y.ekle("</dd><dt>Bellek</dt><dd>");
        cihaz::bellek_yaz(y, bagli.bellek);
    }
    if (bagli.pil != cihaz::YOK) {
        y.ekle("</dd><dt>Pil</dt><dd>%");
        y.sayi(bagli.pil);
        y.ekle(bagli.sarj ? ", şarjda" : ", pilde");
    }
    y.ekle("</dd><dt>Saat dilimi</dt><dd>");
    aktarim::html_yaz(y, bagli.saat);
    y.ekle("</dd></dl>");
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
    if (bagli.var) cihaz_yaz(y);
    y.ekle("<h2>Dosyalar</h2><ul>");
    const uint32_t adet = dolas([&](const DizinGirdisi& g) {
        y.ekle("<li><a href=\"/indir/");
        aktarim::yuzde_yaz(y, g.ad);
        y.ekle("\" download>");
        aktarim::html_yaz(y, g.ad);
        y.ekle("</a><span>");
        aktarim::boy_yaz(y, g.boy);
        y.ekle("</span></li>");
    });
    y.ekle("</ul>");
    if (!adet) y.ekle("<p class=\"bos\">/disk/airblade boş.</p>");
    if (yazilabilir) y.ekle("<label>Dosya gönder<input id=\"gonder\" type=\"file\" multiple hidden></label><p id=\"ileti\" class=\"bos\"></p>");
    else y.ekle("<p class=\"bos\">Yükleme kapalı: AirBlade'i +yaz izniyle başlat.</p>");
    y.ekle("<script src=\"/pano.js\"></script>");
    return html(200, y);
}

uint16_t dosyalar()
{
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    y.ekle("{\"yukleme\":");
    y.ekle(yazilabilir ? "true" : "false");
    y.ekle(",\"dosyalar\":[");
    bool ilk = true;
    dolas([&](const DizinGirdisi& g) {
        y.ekle(ilk ? "{\"ad\":\"" : ",{\"ad\":\"");
        ilk = false;
        aktarim::json_yaz(y, g.ad);
        y.ekle("\",\"boy\":");
        y.sayi(static_cast<uint32_t>(g.boy));
        y.ekle("}");
    });
    y.ekle("]}");
    return y.tasti ? metin(500) : yolla(200, JSON, sayfa, y.n);
}

int32_t ad_al(const char* kodlu, char* ad)
{
    const int32_t n = aktarim::yuzde_coz(kodlu, static_cast<uint32_t>(uzunluk(kodlu)), ad, aktarim::AD_AZAMI + 2);
    return n > 0 && aktarim::ad_dogru(ad, static_cast<uint32_t>(n)) ? n : -1;
}

uint16_t indir(const char* kodlu)
{
    char ad[aktarim::AD_AZAMI + 2], yol[sizeof KLASOR + aktarim::AD_AZAMI + 2];
    if (ad_al(kodlu, ad) < 0) return ileti(400, "Dosya adı geçersiz.");
    const uint32_t yn = yol_kur(yol, ad);
    DizinGirdisi g;
    if (dosya_bilgi(yol, yn, &g) != 0 || g.dizin) return ileti(404, "Dosya yok.");
    const long t = dosya_ac(yol, yn, KIP_OKU);
    if (t < 0) return ileti(t == HATA_MESGUL ? 409 : 404, "Dosya açılamadı.");
    char ek[256];
    http::Yazici y{ek, 0, sizeof ek, false};
    y.ekle("Content-Disposition: attachment; filename*=UTF-8''");
    aktarim::yuzde_yaz(y, ad);
    y.ekle("\r\n");
    y.ekle("", 1);
    const uint32_t n = y.tasti ? 0 : http::cevap(cikti, sizeof cikti, 200, "application/octet-stream", nullptr, static_cast<uint32_t>(g.boy), ek);
    if (!n) {
        dosya_kapat(t);
        return metin(500);
    }
    uint64_t kalan = g.boy;
    bool iyi = kripto::tls_yaz(sun, cikti, n);
    while (iyi && kalan) {
        const uint32_t k = diskten_oku(t, akis, kalan < sizeof akis ? static_cast<uint32_t>(kalan) : sizeof akis);
        if (!k) break;
        iyi = kripto::tls_yaz(sun, akis, k);
        kalan -= k;
    }
    dosya_kapat(t);
    kayit(kalan ? "indirme yarida" : "indirildi", ad, kalan ? -1 : static_cast<int64_t>(g.boy));
    bildir(kalan ? "airblade: indirme yarida kaldi " : "airblade: indirildi ");
    bildir(ad);
    bildir("\n");
    return 200;
}

bool koken_dogru();

uint16_t yukle(int32_t s, const char* kodlu)
{
    if (!koken_dogru()) return metin(403);
    if (!yazilabilir) return ileti(403, "Yükleme kapalı: AirBlade'i +yaz izniyle başlat.");
    char ad[aktarim::AD_AZAMI + 2], yol[sizeof KLASOR + aktarim::AD_AZAMI + 2];
    if (ad_al(kodlu, ad) < 0) return ileti(400, "Dosya adı geçersiz.");
    const uint32_t yn = yol_kur(yol, ad);
    DizinGirdisi g;
    if (dosya_bilgi(yol, yn, &g) == 0) return ileti(409, "Bu adla bir dosya zaten var.");
    const long t = dosya_ac(yol, yn, KIP_YAZ);
    if (t < 0) return ileti(t == HATA_YER ? 507 : 500, "Dosya açılamadı.");
    uint32_t kalan = istek.govde_boy;
    uint32_t ilk = ham_dolu - static_cast<uint32_t>(s);
    if (ilk > kalan) ilk = kalan;
    bool iyi = diske_yaz(t, ham + s, ilk);
    kalan -= ilk;
    while (iyi && kalan) {
        const long k = kripto::tls_oku(sun, akis, kalan < sizeof akis ? kalan : sizeof akis, 10000);
        if (k <= 0) break;
        iyi = diske_yaz(t, akis, static_cast<uint32_t>(k));
        kalan -= static_cast<uint32_t>(k);
    }
    dosya_kapat(t);
    if (!iyi || kalan) {
        dosya_sil(yol, yn);
        kayit("yukleme yarida", ad);
        bildir("airblade: yukleme yarida kaldi ");
        bildir(ad);
        bildir("\n");
        return iyi ? ileti(408, "Gövde eksik geldi.") : ileti(507, "Diske yazılamadı.");
    }
    kayit("yuklendi", ad, istek.govde_boy);
    bildir("airblade: yuklendi ");
    bildir(ad);
    bildir(" ");
    bildir_sayi(istek.govde_boy);
    bildir("\n");
    return ileti(201, "Yüklendi.");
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
        kayit("eslendi");
        bildir("airblade: cihaz eslendi\n");
        const uint16_t r = y.tasti ? metin(500) : yolla(303, nullptr, "", 0, ek);
        kripto::sil(ek, sizeof ek);
        return r;
    }
    case esleme::SONUC_YANLIS:
        kayit("yanlis kod");
        bildir("airblade: yanlis kod\n");
        uyu(1000);
        return esleme_sayfasi(403, "Kod yanlış.");
    case esleme::SONUC_YENI_KOD:
        kayit("yanlis kod, kod yenilendi");
        bildir("airblade: yanlis kod, kod yenilendi\n");
        uyu(1000);
        kod_yenile();
        return esleme_sayfasi(403, "Kod üç kez yanlış girildi; ekrandaki yeni kodu gir.");
    case esleme::SONUC_KILITLI:
        kayit("kilitliyken deneme");
        bildir("airblade: esleme kilitli\n");
        return esleme_sayfasi(423, nullptr);
    case esleme::SONUC_ESLENMIS:
        break;
    }
    return metin(409);
}

uint16_t cihaz_al(int32_t s)
{
    if (!koken_dogru()) return metin(403);
    cihaz::Bilgi b;
    if (!cihaz::coz(ham + s, istek.govde_boy, b)) {
        kayit("cihaz bilgisi bozuk");
        bildir("airblade: cihaz bilgisi bozuk\n");
        return ileti(400, "Cihaz bilgisi geçersiz.");
    }
    bagli = b;
    char m[256];
    http::Yazici y{m, 0, sizeof m - 1, false};
    cihaz::ozet_yaz(y, bagli);
    m[y.n] = 0;
    kayit("cihaz", m);
    y = {m, 0, sizeof m - 1, false};
    cihaz::satir_yaz(y, bagli);
    m[y.n] = 0;
    bildir("airblade: cihaz ");
    bildir(m);
    bildir("\n");
    return ileti(200, "Kaydedildi.");
}

void ozellik_listele()
{
    char m[160];
    http::Yazici y{m, 0, sizeof m - 1, false};
    ozellik::liste_yaz(y, oz);
    m[y.n] = 0;
    bildir("airblade: ozellikler ");
    bildir(m);
    bildir("\n");
}

void ozellik_kayit(const char* ad, const char* olay)
{
    char m[48];
    http::Yazici y{m, 0, sizeof m - 1, false};
    y.ekle(ad);
    y.ekle(" ");
    y.ekle(olay);
    m[y.n] = 0;
    kayit(m);
    bildir("airblade: ");
    bildir(m);
    bildir("\n");
}

uint16_t ozellik_al(int32_t s)
{
    if (!koken_dogru()) return metin(403);
    ozellik::Rapor r;
    if (!ozellik::coz(ham + s, istek.govde_boy, r)) {
        kayit("ozellik raporu bozuk");
        bildir("airblade: ozellik raporu bozuk\n");
        return ileti(400, "Özellik raporu geçersiz.");
    }
    const bool ilk = !oz.var;
    const ozellik::Durum once = oz;
    const ozellik::Sonuc sn = ozellik::isle(oz, r);
    const char* ad = ozellik::ADLAR[oz.komut.ad];
    switch (sn) {
    case ozellik::S_TAMAM: ozellik_kayit(ad, oz.komut.ac ? "acildi" : "kapandi"); break;
    case ozellik::S_OLMADI: ozellik_kayit(ad, oz.komut.ac ? "acilamadi" : "kapatilamadi"); break;
    case ozellik::S_REDDETTI: ozellik_kayit(ad, "istegi reddedildi"); break;
    case ozellik::S_ESKI:
        kayit("ozellik eski onay");
        bildir("airblade: ozellik eski onay\n");
        break;
    case ozellik::S_YOK: break;
    }
    bool degisti = ilk;
    for (uint32_t i = 0; i < ozellik::OZELLIK_SAYISI; i++) degisti = degisti || once.deger[i] != oz.deger[i];
    if (degisti) ozellik_listele();
    sessiz_istek = !degisti && sn == ozellik::S_YOK;
    http::Yazici y{sayfa, 0, sizeof sayfa, false};
    ozellik::cevap_yaz(y, oz);
    return yolla(200, JSON, sayfa, y.n);
}

void ozellik_degistir(uint8_t ad, bool ac);

void terminal_isle(const char* s, uint32_t n)
{
    uint8_t ad = 0;
    bool ac = false;
    switch (ozellik::satir_coz(s, n, ad, ac)) {
    case ozellik::K_BOS: return;
    case ozellik::K_LISTE:
        ozellik_listele();
        return;
    case ozellik::K_CIK:
        cikis_istendi = true;
        return;
    case ozellik::K_YANLIS:
        bildir("airblade: komutlar: ozellikler, fener|sessiz|rahatsiz ac|kapat, cik\n");
        return;
    case ozellik::K_DEGISTIR: break;
    }
    ozellik_degistir(ad, ac);
}

void kod_yenile_iste()
{
    if (es.eslendi) {
        bildir("airblade: zaten eslendi, yeni kod gerekmez\n");
        return;
    }
    if (es.kilitli) {
        bildir("airblade: esleme kilitli, AirBlade'i yeniden baslatin\n");
        return;
    }
    kayit("kod elle yenilendi");
    kod_yenile();
}

uint32_t yazi(uint32_t x, uint32_t y, uint32_t k, const char* s, uint32_t rgb)
{
    tv.k = k;
    return tuval::yazi(tv, x, y, s, rgb, PG - 12);
}

const char* ozellik_gorunur(uint8_t d)
{
    switch (d) {
    case ozellik::D_KAPALI: return "kapalı";
    case ozellik::D_ACIK: return "açık";
    case ozellik::D_YOK: return "yok";
    }
    return "?";
}

void ciz()
{
    kirli = false;
    tuval::kutu(tv, 0, 0, PG, PV, P_ZEMIN);
    yazi(12, 6, 3, "AirBlade", P_KIRMIZI);
    yazi(PG - 12 - 13 * 12, 16, 2, "8443, TLS 1.3", P_SONUK);
    if (es.eslendi) {
        yazi(12, 52, 2, "Durum", P_SONUK);
        yazi(12, 76, 5, "Eşlendi", P_CAMGOBEGI);
    } else if (es.kilitli || !es.kodlu) {
        yazi(12, 52, 2, "Durum", P_SONUK);
        yazi(12, 76, 5, "Kilitli", P_UYARI);
    } else {
        yazi(12, 52, 2, "Eşleme kodu: telefonda https://<adres>:8443", P_SONUK);
        yazi(12, 76, 5, es.kod, P_YAZI);
    }
    yazi(12, 142, 1, "Sertifika parmak izi (SHA-256), tarayıcıdakiyle karşılaştırın", P_SONUK);
    char m[160];
    uint32_t n = 0;
    for (uint32_t i = 0; iz[i]; i++) {
        if (i == 47) {
            m[n] = 0;
            yazi(12, 154, 1, m, P_CAMGOBEGI);
            n = 0;
        } else if (n + 1 < sizeof m) {
            m[n++] = iz[i];
        }
    }
    m[n] = 0;
    yazi(12, 166, 1, m, P_CAMGOBEGI);
    yazi(12, 188, 2, yazilabilir ? "Yükleme: açık, /disk/airblade" : "Yükleme: kapalı (+yaz izni yok)", P_YAZI);
    http::Yazici y{m, 0, sizeof m - 1, false};
    y.ekle("Cihaz: ");
    if (bagli.var) {
        y.ekle(cihaz::tur_adi(bagli.tur));
        y.ekle(", ");
        y.ekle(bagli.sistem);
        y.ekle(", ");
        y.ekle(bagli.tarayici);
    } else {
        y.ekle(es.eslendi ? "bilgi bekleniyor" : "bağlı değil");
    }
    m[y.n] = 0;
    yazi(12, 212, 2, m, P_YAZI);
    y = {m, 0, sizeof m - 1, false};
    if (oz.var) {
        static constexpr const char* GORUNEN[ozellik::OZELLIK_SAYISI] = {"Fener ", "Sessiz ", "Rahatsız etme "};
        for (uint32_t i = 0; i < ozellik::OZELLIK_SAYISI; i++) {
            if (i) y.ekle(", ");
            y.ekle(GORUNEN[i]);
            y.ekle(ozellik_gorunur(oz.deger[i]));
        }
        if (oz.bekliyor) y.ekle(" ...");
    } else {
        y.ekle("Özellikler: yardımcı uygulama bağlı değil");
    }
    m[y.n] = 0;
    yazi(12, 236, 2, m, P_YAZI);
    tuval::kutu(tv, 12, 266, PG - 24, 1, P_CIZGI);
    yazi(12, 272, 2, "Son olaylar", P_SONUK);
    for (uint32_t i = 0; i < olay_adet; i++) yazi(12, 296 + i * 24, 2, olaylar[(olay_bas + i) % OLAY_SATIRI], P_YAZI);
    tuval::kutu(tv, 12, 394, PG - 24, 1, P_CIZGI);
    yazi(12, 402, 2, "R yeni kod  F fener  S sessiz  D rahatsız  Esc çık", P_SONUK);
    kripto::sil(m, sizeof m);
    pencere_ciz(pencere, 0, 0, PG, PV, ekran);
}

void pencere_isle()
{
    if (pencere <= 0) return;
    for (uint32_t i = 0; i < PENCERE_OLAY_AZAMI && !cikis_istendi; i++) {
        PencereOlayi o;
        const long r = pencere_olay(pencere, &o, 0);
        if (r == HATA_TANITICI) {
            pencere = 0;
            cikis_istendi = true;
            return;
        }
        if (r <= 0) break;
        if (o.tur != OLAY_TUS) continue;
        const uint32_t c = static_cast<uint32_t>(o.deger) | 0x20;
        if (o.deger == 0x1B) cikis_istendi = true;
        else if (c == 'r') kod_yenile_iste();
        else if (c == 'f' || c == 's' || c == 'd') {
            const uint8_t ad = c == 'f' ? ozellik::O_FENER : c == 's' ? ozellik::O_SESSIZ : ozellik::O_RAHATSIZ;
            ozellik_degistir(ad, oz.deger[ad] != ozellik::D_ACIK);
        }
    }
    if (kirli && pencere > 0) ciz();
}

void ozellik_degistir(uint8_t ad, bool ac)
{
    const char* adi = ozellik::ADLAR[ad];
    switch (ozellik::iste(oz, ad, ac)) {
    case ozellik::I_BAGLI_DEGIL:
        bildir("airblade: yardimci uygulama bagli degil\n");
        return;
    case ozellik::I_DESTEK_YOK:
        bildir("airblade: ");
        bildir(adi);
        bildir(" bu cihazda yok ya da izin verilmedi\n");
        return;
    case ozellik::I_ZATEN:
        bildir("airblade: ");
        bildir(adi);
        bildir(ac ? " zaten acik\n" : " zaten kapali\n");
        return;
    case ozellik::I_YERINE:
        bildir("airblade: bekleyen istegin yerine geciyor\n");
        break;
    case ozellik::I_TAMAM: break;
    }
    const uint64_t u = uzak;
    uzak = 0;
    ozellik_kayit(adi, ac ? "ac istendi" : "kapat istendi");
    uzak = u;
}

void terminal_oku()
{
    static char satir[256];
    static bool tasan;
    while (terminal && !cikis_istendi) {
        const long n = satir_oku(satir, sizeof satir, 1);
        if (n == HATA_ZAMAN_ASIMI) return;
        if (n <= 0) {
            terminal = false;
            if (!n) cikis_istendi = true;
            return;
        }
        const bool tam = satir[n - 1] == '\n';
        if (!tasan && tam) terminal_isle(satir, static_cast<uint32_t>(n));
        else if (tam) bildir("airblade: satir cok uzun\n");
        tasan = !tam;
    }
}

uint16_t yetkisiz(const char* yol)
{
    kayit("eslenmeden", yol);
    return ileti(401, "Önce eşle.");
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
    if (ayni(yol, "/cihaz")) {
        if (get) return metin(405, "Allow: POST\r\n");
        return yetkili ? cihaz_al(s) : yetkisiz(yol);
    }
    if (ayni(yol, "/ozellik")) {
        if (get) return metin(405, "Allow: POST\r\n");
        return yetkili ? ozellik_al(s) : yetkisiz(yol);
    }
    if (const char* ad = onek(yol, "/yukle/")) {
        if (get) return metin(405, "Allow: POST\r\n");
        return yetkili ? yukle(s, ad) : yetkisiz(yol);
    }
    if (const char* ad = onek(yol, "/indir/")) {
        if (!get) return metin(405, "Allow: GET\r\n");
        return yetkili ? indir(ad) : yetkisiz(yol);
    }
    const bool bilinen = ayni(yol, "/") || ayni(yol, "/logo.svg") || ayni(yol, "/stil.css") || ayni(yol, "/pano.js") || ayni(yol, "/durum") || ayni(yol, "/dosyalar");
    if (!bilinen) return metin(404);
    if (!get) return metin(405, "Allow: GET\r\n");
    if (ayni(yol, "/logo.svg")) return yolla(200, "image/svg+xml", airblade::LOGO, sizeof airblade::LOGO - 1);
    if (ayni(yol, "/stil.css")) return yolla(200, "text/css; charset=utf-8", STIL, sizeof STIL - 1);
    if (ayni(yol, "/pano.js")) return yolla(200, "text/javascript; charset=utf-8", BETIK, sizeof BETIK - 1);
    if (ayni(yol, "/durum")) return durum(yetkili);
    if (ayni(yol, "/dosyalar")) return yetkili ? dosyalar() : yetkisiz(yol);
    if (yetkili) return pano();
    return esleme_sayfasi(es.kilitli ? 423 : es.eslendi ? 403 : 200, nullptr);
}

int32_t istek_oku()
{
    uint32_t& dolu = ham_dolu;
    dolu = 0;
    const uint64_t bitis = saat_ms() + 5000;
    for (;;) {
        const int32_t s = http::coz(ham, dolu, istek, YUKLEME_AZAMI);
        if (s < 0) return s;
        if (s > 0 && istek.yontem == http::YONTEM_POST && onek(istek.yol, "/yukle/")) return s;
        if (s > 0 && istek.govde_boy > http::GOVDE_AZAMI) return -413;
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
        kayit("tls reddedildi");
        bildir("airblade: el sikisma reddedildi\n");
        return;
    }
    const int32_t s = istek_oku();
    if (!s) return;
    istek_sayisi++;
    sessiz_istek = false;
    const uint16_t kod = isle(s);
    if (sessiz_istek) return;
    bildir("airblade: istek ");
    bildir_sayi(istek_sayisi);
    if (s > 0) {
        bildir(istek.yontem == http::YONTEM_GET ? " GET " : " POST ");
        bildir(istek.yol);
    } else {
        bildir(" bozuk");
    }
    bildir(" -> ");
    bildir_sayi(kod);
    bildir("\n");
}

}

extern "C" long ana(long argc, char** argv)
{
    long adet = -1;
    if (argc == 2 && ayni(argv[1], "pencere")) {
        pencere = pencere_ac("AirBlade", 8, PG, PV);
        if (pencere <= 0) {
            bildir("airblade: pencere acilamadi: ");
            bildir(hata_metni(pencere));
            bildir("\n");
            return 1;
        }
        terminal = false;
    } else if (argc == 2) {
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
        bildir("airblade: +dinle izni gerekli\n");
        return 1;
    }
    if (d < 0) {
        bildir("airblade: 8443 acilamadi: ");
        bildir(hata_metni(d));
        bildir("\n");
        return 3;
    }
    if (yetenekler() & YET_YAZ) {
        const long k = dizin_olustur(KLASOR, sizeof KLASOR - 1);
        yazilabilir = k == 0 || k == HATA_VAR;
        if (!yazilabilir) {
            bildir("airblade: /disk/airblade acilamadi: ");
            bildir(hata_metni(k));
            bildir("\n");
        }
    }
    bildir(yazilabilir ? "airblade: yukleme acik, /disk/airblade\n" : "airblade: yukleme kapali\n");
    if (!anahtar_kur() || !kod_yenile()) return 2;
    bildir("airblade: parmak izi ");
    bildir(iz);
    bildir("\nairblade: 8443 dinleniyor\n");
    kayit(yazilabilir ? "acildi, yukleme acik" : "acildi, yukleme kapali");
    baslangic = saat_ms();
    for (long i = 0; (adet < 0 || i < adet) && !cikis_istendi;) {
        terminal_oku();
        pencere_isle();
        if (cikis_istendi) break;
        uint64_t uc = 0;
        const long t = tcp_kabul(d, terminal || pencere > 0 ? 200 : 60000, &uc);
        if (t == HATA_ZAMAN_ASIMI) continue;
        if (t < 0) return 4;
        i++;
        uzak = uc;
        hizmet(t);
        kripto::tls_bitir(sun);
        tcp_kapat(t);
    }
    tcp_dinle_kapat(d);
    uzak = 0;
    kayit("kapandi");
    kripto::sil(&es, sizeof es);
    kripto::sil(&bagli, sizeof bagli);
    kripto::sil(&oz, sizeof oz);
    kripto::sil(gizli, sizeof gizli);
    if (pencere > 0) pencere_kapat(pencere);
    kripto::sil(ekran, sizeof ekran);
    kripto::sil(olaylar, sizeof olaylar);
    bildir("airblade: bitti\n");
    return 0;
}

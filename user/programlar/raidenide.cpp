#include "../rt/raiden.hpp"
#include "../rt/tuval_ham.hpp"

using namespace raiden;

namespace {

using tuval::YAZI_G;
using tuval::YAZI_Y;
constexpr uint32_t K = 2, HG = (YAZI_G + 1) * K, SY = (YAZI_Y + 2) * K;
constexpr uint32_t ILK_G = 720, ILK_V = 20 * SY, NUMARA_HANE = 4, OLUK = (NUMARA_HANE + 1) * HG, KENAR = 4, SEKME = 4;
constexpr uint32_t METIN_AZAMI = 256 * 1024, PARCA = 4096, YOK = ~0u;
constexpr uint64_t sayfala(uint64_t b) { return (b + 4095) & ~4095ull; }
constexpr uint64_t METIN_YERI = sayfala(METIN_AZAMI + 2), DIZIN_YERI = sayfala((METIN_AZAMI + 2) * 4ull);
constexpr uint32_t ZEMIN = 0x12121E, SATIR_ZEMINI = 0x1C1A2A, OLUK_ZEMINI = 0x0E0E16, UST_ZEMIN = 0x30161C, DURUM_ZEMINI = 0x1A0E16, IPUCU_ZEMINI = 0x16121C;
constexpr uint32_t YAZI = 0xF0E6E6, SONUK = 0x70707C, IMLEC = 0xFF4050, UYARI = 0xFFB040, BASARI = 0x60D890;
constexpr uint32_t CIKTI_UST = 0x162A22, CIKTI_ZEMINI = 0x0C1410, PANEL = 6;
constexpr uint32_t R_ANAHTAR = 0xFF6050, R_SABIT = 0xFFA040, R_YERLESIK = 0x60C8FF, R_METIN = 0x8CD878, R_SAYI = 0xE8C860, R_YORUM = 0x6C7088;

constexpr const char* RAI_ANAHTAR[] = {"if", "elif", "else", "while", "for", "break", "continue", "return", "try", "catch", "finally", "throw", "pass", "await", "async",
                                       "and", "or", "not", "is", "in", "as", "fn", "class", "trait", "view", "import", "include"};
constexpr const char* RAI_SABIT[] = {"true", "false", "nil", "self", "super", "outer"};
constexpr const char* RAI_YERLESIK[] = {"print", "len", "type", "range", "assert", "int", "float", "str", "bool", "Error"};
constexpr const char* C_ANAHTAR[] = {"if", "else", "for", "while", "do", "switch", "case", "default", "break", "continue", "return", "goto", "struct", "class", "enum",
                                     "union", "namespace", "using", "typedef", "template", "typename", "public", "private", "protected", "virtual", "override",
                                     "static", "const", "constexpr", "inline", "extern", "volatile", "auto", "void", "char", "short", "int", "long", "unsigned",
                                     "signed", "float", "double", "bool", "new", "delete", "sizeof", "operator", "try", "catch", "throw", "import", "package",
                                     "interface", "extends", "implements", "final", "function", "var", "let", "fn", "mut", "impl", "pub", "use", "match", "mod",
                                     "trait", "where", "loop", "in", "as"};
constexpr const char* C_SABIT[] = {"true", "false", "nullptr", "NULL", "null", "this", "self", "undefined"};
constexpr const char* PY_ANAHTAR[] = {"def", "class", "if", "elif", "else", "while", "for", "in", "return", "import", "from", "as", "try", "except", "finally",
                                      "raise", "with", "lambda", "pass", "break", "continue", "and", "or", "not", "is", "yield", "global", "nonlocal", "assert",
                                      "del", "async", "await"};
constexpr const char* PY_SABIT[] = {"None", "True", "False", "self"};
constexpr const char* PY_YERLESIK[] = {"print", "len", "range", "int", "str", "float", "list", "dict", "set", "tuple", "open", "type", "isinstance",
                                       "enumerate", "zip", "map", "filter", "sorted", "sum", "min", "max", "abs", "input"};
constexpr const char* KABUK_ANAHTAR[] = {"if", "then", "else", "elif", "elseif", "fi", "for", "foreach", "while", "do", "done", "case", "esac", "function",
                                         "param", "return", "switch", "break", "continue", "in", "try", "catch", "finally", "throw", "begin", "process", "end", "exit"};

struct Liste {
    const char* const* s;
    uint32_t n;
};
template <uint32_t N> constexpr Liste liste(const char* const (&l)[N]) { return {l, N}; }
struct Dil {
    const char* ad;
    Liste anahtar, sabit, yerlesik;
    char yorum;
    bool iki_nokta;
};
constexpr Dil DUZ{"düz metin", {}, {}, {}, 0, false};
constexpr Dil RAI{"RaidenScript", liste(RAI_ANAHTAR), liste(RAI_SABIT), liste(RAI_YERLESIK), '#', true};
constexpr Dil C_AILESI{"C ailesi", liste(C_ANAHTAR), liste(C_SABIT), {}, '/', false};
constexpr Dil PY{"Python", liste(PY_ANAHTAR), liste(PY_SABIT), liste(PY_YERLESIK), '#', true};
constexpr const char* C_UZANTI[] = {".c", ".h", ".cc", ".cpp", ".hpp", ".inc", ".rs", ".js", ".ts", ".java"};
constexpr Dil KABUK{"kabuk", liste(KABUK_ANAHTAR), {}, {}, '#', false};

uint8_t* metin;
uint32_t* satir_bas;
uint32_t* ekran;
uint32_t boy, satir_adet, imlec, ust, sol, istenen = YOK;
uint32_t G, V, SATIR, SUTUN;
bool degisti, crlf, cikis_onay, yazilabilir, yeni, ipucu_kirli;
const Dil* dil = &DUZ;
const char* yol;
uint64_t yol_boy;
long pencere;
char durum[96];
uint32_t durum_rengi = SONUK;
long calisan;
bool panel;
uint32_t panel_v;
CalismaSonucu sonuc;
char cikti[4096];
uint32_t cikti_boy, cikti_satir_basi;
constexpr uint32_t KESME_AZAMI = 32, KESME_RENGI = 0xE03040, DURAK_ZEMINI = 0x3A3218, DURAK_RENGI = 0xFFD040;
bool ayikla, durdu, ilk_duragi_atla;
uint32_t durak = YOK, kesme[KESME_AZAMI], kesme_adet;
char yerel[160], kuresel[160];

tuval::Tuval tv{nullptr, 0, 0, K};
void kutu(uint32_t x, uint32_t y, uint32_t g, uint32_t v, uint32_t rgb) { tuval::kutu(tv, x, y, g, v, rgb); }
uint32_t yazi(uint32_t x, uint32_t y, const char* s, uint32_t rgb, uint32_t sinir) { return tuval::yazi(tv, x, y, s, rgb, sinir); }
uint32_t ekle(char* h, uint32_t n, uint32_t azami, const char* s)
{
    while (*s && n + 1 < azami) h[n++] = *s++;
    h[n] = 0;
    return n;
}
uint32_t sayi_ekle(char* h, uint32_t n, uint32_t azami, uint64_t d)
{
    char t[21];
    uint32_t i = 0;
    do {
        t[i++] = static_cast<char>('0' + d % 10);
        d /= 10;
    } while (d);
    while (i && n + 1 < azami) h[n++] = t[--i];
    h[n] = 0;
    return n;
}
void mesaj(const char* m, uint32_t renk = SONUK)
{
    ekle(durum, 0, sizeof durum, m);
    durum_rengi = renk;
}
const char* neden(long h)
{
    switch (h) {
    case HATA_YER: return "dosya cok buyuk";
    case HATA_DEGER: return "ikili ya da gecersiz dosya";
    case HATA_MESGUL: return "dosya baska bir surecte acik";
    default: return hata_metni(h);
    }
}
void bildir(const char* a, const char* b = "", uint64_t sayi = YOK, const char* c = "")
{
    char t[YOL_AZAMI + 96];
    uint32_t n = ekle(t, 0, sizeof t, "raidenide: ");
    n = ekle(t, n, sizeof t, a);
    n = ekle(t, n, sizeof t, b);
    if (sayi != YOK) n = sayi_ekle(t, n, sizeof t, sayi);
    n = ekle(t, n, sizeof t, c);
    ekle(t, n, sizeof t, "\n");
    yaz(t);
}

bool obek_en_az(uint64_t gereken)
{
    const uint64_t var = static_cast<uint64_t>(obek_buyut(0)) - OBEK_TABAN;
    for (uint64_t eksik = gereken > var ? gereken - var : 0; eksik;) {
        const uint64_t parca = eksik < OBEK_PARCA_AZAMI ? eksik : OBEK_PARCA_AZAMI;
        if (obek_buyut(parca) < 0) return false;
        eksik -= parca;
    }
    return true;
}
void satir_hesapla()
{
    const uint32_t t = V / SY - 3;
    panel_v = !panel ? 0 : t > PANEL + 3 ? PANEL + 1 : t / 2;
    SATIR = t - panel_v;
}
bool boyut_kur(uint32_t g, uint32_t v)
{
    if (g < OLUK + KENAR + 16 * HG || v < 4 * SY) return false;
    if (!obek_en_az(METIN_YERI + DIZIN_YERI + sayfala(static_cast<uint64_t>(g) * v * sizeof(uint32_t)))) return false;
    ekran = reinterpret_cast<uint32_t*>(OBEK_TABAN + METIN_YERI + DIZIN_YERI);
    G = g;
    V = v;
    satir_hesapla();
    SUTUN = (g - OLUK - KENAR) / HG;
    tv = {ekran, G, V, K};
    return true;
}

void dizinle()
{
    satir_adet = 1;
    satir_bas[0] = 0;
    for (uint32_t i = 0; i < boy; i++)
        if (metin[i] == '\n') satir_bas[satir_adet++] = i + 1;
    satir_bas[satir_adet] = boy + 1;
    metin[boy] = 0;
    ipucu_kirli = true;
}
uint32_t satir_sonu(uint32_t s) { return satir_bas[s + 1] - 1; }
uint32_t satiri(uint32_t o)
{
    uint32_t a = 0, b = satir_adet;
    while (b - a > 1) {
        const uint32_t m = (a + b) / 2;
        if (satir_bas[m] <= o) a = m;
        else b = m;
    }
    return a;
}
bool devam(uint8_t c) { return (c & 0xC0) == 0x80; }
uint32_t onceki(uint32_t o)
{
    if (!o) return 0;
    do o--;
    while (o && devam(metin[o]));
    return o;
}
uint32_t sonraki(uint32_t o)
{
    if (o >= boy) return boy;
    do o++;
    while (o < boy && devam(metin[o]));
    return o;
}
uint32_t ilerle(uint32_t c, uint8_t b) { return b == '\t' ? (c / SEKME + 1) * SEKME : c + 1; }
uint32_t sutun(uint32_t bas, uint32_t son)
{
    uint32_t c = 0;
    for (uint32_t o = bas; o < son; o = sonraki(o)) c = ilerle(c, metin[o]);
    return c;
}
uint32_t sutundaki(uint32_t s, uint32_t hedef)
{
    uint32_t o = satir_bas[s], c = 0;
    const uint32_t son = satir_sonu(s);
    while (o < son) {
        const uint32_t y = ilerle(c, metin[o]);
        if (y > hedef) break;
        c = y;
        o = sonraki(o);
    }
    return o;
}

bool koy(uint32_t o, const char* s, uint32_t n)
{
    if (boy + n > METIN_AZAMI) {
        mesaj("dosya sınırı doldu (256 KB)", UYARI);
        return false;
    }
    for (uint32_t i = boy; i > o; i--) metin[i - 1 + n] = metin[i - 1];
    for (uint32_t i = 0; i < n; i++) metin[o + i] = static_cast<uint8_t>(s[i]);
    boy += n;
    degisti = true;
    dizinle();
    return true;
}
void cikar(uint32_t a, uint32_t b)
{
    if (a >= b) return;
    for (uint32_t i = b; i < boy; i++) metin[a + i - b] = metin[i];
    boy -= b - a;
    degisti = true;
    dizinle();
}
void kod_koy(uint32_t k)
{
    char b[4];
    uint32_t n;
    if (k < 0x80) {
        b[0] = static_cast<char>(k);
        n = 1;
    } else if (k < 0x800) {
        b[0] = static_cast<char>(0xC0 | k >> 6);
        b[1] = static_cast<char>(0x80 | (k & 0x3F));
        n = 2;
    } else if (k < 0x10000) {
        if (k >= 0xD800 && k < 0xE000) return;
        b[0] = static_cast<char>(0xE0 | k >> 12);
        b[1] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
        b[2] = static_cast<char>(0x80 | (k & 0x3F));
        n = 3;
    } else if (k < 0x110000) {
        b[0] = static_cast<char>(0xF0 | k >> 18);
        b[1] = static_cast<char>(0x80 | (k >> 12 & 0x3F));
        b[2] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
        b[3] = static_cast<char>(0x80 | (k & 0x3F));
        n = 4;
    } else return;
    if (koy(imlec, b, n)) imlec += n;
}
void sekme()
{
    const uint32_t c = sutun(satir_bas[satiri(imlec)], imlec), n = SEKME - c % SEKME;
    const char bosluk[SEKME] = {' ', ' ', ' ', ' '};
    if (koy(imlec, bosluk, n)) imlec += n;
}
void yeni_satir()
{
    const uint32_t bas = satir_bas[satiri(imlec)];
    char t[1 + 64 + SEKME];
    uint32_t n = 0;
    t[n++] = '\n';
    for (uint32_t o = bas; o < imlec && n < 1 + 64 && (metin[o] == ' ' || metin[o] == '\t'); o++) t[n++] = static_cast<char>(metin[o]);
    uint32_t o = imlec;
    while (o > bas && (metin[o - 1] == ' ' || metin[o - 1] == '\t')) o--;
    const bool ac = o > bas && (dil->iki_nokta ? metin[o - 1] == ':' : metin[o - 1] == '{');
    if (ac)
        for (uint32_t i = 0; i < SEKME; i++) t[n++] = ' ';
    if (koy(imlec, t, n)) imlec += n;
}
void geri()
{
    if (!imlec) return;
    const uint32_t bas = satir_bas[satiri(imlec)];
    bool bosluk = imlec > bas;
    for (uint32_t o = bas; o < imlec && bosluk; o++) bosluk = metin[o] == ' ';
    if (bosluk) {
        const uint32_t n = (imlec - bas - 1) % SEKME + 1;
        cikar(imlec - n, imlec);
        imlec -= n;
        return;
    }
    const uint32_t o = onceki(imlec);
    cikar(o, imlec);
    imlec = o;
}
void dikey(long adim)
{
    const uint32_t s = satiri(imlec);
    if (istenen == YOK) istenen = sutun(satir_bas[s], imlec);
    long y = static_cast<long>(s) + adim;
    if (y < 0) y = 0;
    if (y >= static_cast<long>(satir_adet)) y = satir_adet - 1;
    imlec = sutundaki(static_cast<uint32_t>(y), istenen);
}
void basa()
{
    const uint32_t bas = satir_bas[satiri(imlec)], son = satir_sonu(satiri(imlec));
    uint32_t ilk = bas;
    while (ilk < son && (metin[ilk] == ' ' || metin[ilk] == '\t')) ilk++;
    imlec = imlec == ilk ? bas : ilk;
}
void gorunur()
{
    const uint32_t s = satiri(imlec);
    if (s < ust) ust = s;
    else if (s >= ust + SATIR) ust = s - SATIR + 1;
    const uint32_t c = sutun(satir_bas[s], imlec);
    if (c < sol) sol = c;
    else if (c >= sol + SUTUN) sol = c - SUTUN + 1;
}

long yukle()
{
    DizinGirdisi g;
    const long r = dosya_bilgi(yol, yol_boy, &g);
    if (r == HATA_YOK) {
        yeni = true;
        boy = 0;
        return 0;
    }
    if (r < 0) return r;
    if (g.dizin) return HATA_DIZIN;
    if (g.boy > METIN_AZAMI) return HATA_YER;
    const long t = dosya_ac(yol, yol_boy, KIP_OKU);
    if (t < 0) return t;
    uint32_t n = 0;
    for (;;) {
        const uint32_t kalan = METIN_AZAMI + 1 - n;
        const long k = kalan ? dosya_oku(t, metin + n, kalan < PARCA ? kalan : PARCA) : 0;
        if (k < 0) {
            dosya_kapat(t);
            return k;
        }
        if (!k) break;
        n += static_cast<uint32_t>(k);
    }
    dosya_kapat(t);
    if (n > METIN_AZAMI) return HATA_YER;
    uint32_t y = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (!metin[i]) return HATA_DEGER;
        if (metin[i] == '\r' && i + 1 < n && metin[i + 1] == '\n') {
            crlf = true;
            continue;
        }
        metin[y++] = metin[i];
    }
    boy = y;
    return 0;
}
void kaydet()
{
    if (!yazilabilir) {
        mesaj("salt okunur: kaydetmek için +yaz izni gerekir", UYARI);
        bildir("kaydetme izni yok");
        return;
    }
    const long t = dosya_ac(yol, yol_boy, KIP_YAZ);
    if (t < 0) {
        mesaj(neden(t), UYARI);
        bildir(yol, ": ", YOK, neden(t));
        return;
    }
    char tampon[PARCA];
    uint32_t d = 0;
    uint64_t toplam = 0;
    bool oldu = true;
    const auto bosalt = [&] {
        if (oldu && d && dosya_yaz(t, tampon, d) != static_cast<long>(d)) oldu = false;
        toplam += d;
        d = 0;
    };
    for (uint32_t i = 0; i < boy && oldu; i++) {
        if (crlf && metin[i] == '\n') {
            tampon[d++] = '\r';
            if (d == PARCA) bosalt();
        }
        tampon[d++] = static_cast<char>(metin[i]);
        if (d == PARCA) bosalt();
    }
    bosalt();
    dosya_kapat(t);
    if (!oldu) {
        mesaj("kaydedilemedi: yazma yarıda kaldı", UYARI);
        bildir(yol, ": yazma yarida kaldi");
        return;
    }
    degisti = yeni = false;
    mesaj("kaydedildi");
    char boy_yazi[24];
    ekle(boy_yazi, sayi_ekle(boy_yazi, ekle(boy_yazi, 0, sizeof boy_yazi, " "), sizeof boy_yazi, toplam), sizeof boy_yazi, " bayt");
    bildir("kaydedildi ", yol, YOK, boy_yazi);
}

bool ad_harfi(uint8_t c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }
bool rakam(uint8_t c) { return c >= '0' && c <= '9'; }
bool listede(const Liste& l, uint32_t o, uint32_t n)
{
    for (uint32_t i = 0; i < l.n; i++) {
        uint32_t j = 0;
        while (j < n && l.s[i][j] && l.s[i][j] == static_cast<char>(metin[o + j])) j++;
        if (j == n && !l.s[i][j]) return true;
    }
    return false;
}
bool yorum_basi(uint32_t o, uint32_t son)
{
    if (!dil->yorum || metin[o] != static_cast<uint8_t>(dil->yorum)) return false;
    return dil->yorum != '/' || (o + 1 < son && (metin[o + 1] == '/' || metin[o + 1] == '*'));
}
uint32_t belirtec(uint32_t o, uint32_t son, uint32_t& renk)
{
    const uint8_t c = metin[o];
    if (dil == &DUZ) {
        renk = YAZI;
        return son;
    }
    if (yorum_basi(o, son)) {
        renk = R_YORUM;
        return son;
    }
    uint32_t e = o + 1;
    if (c == '"' || c == '\'') {
        while (e < son && metin[e] != c) e += metin[e] == '\\' && e + 1 < son ? 2 : 1;
        renk = R_METIN;
        return e < son ? e + 1 : son;
    }
    if (rakam(c)) {
        while (e < son && (ad_harfi(metin[e]) || rakam(metin[e]) || metin[e] == '.')) e++;
        renk = R_SAYI;
        return e;
    }
    if (ad_harfi(c)) {
        while (e < son && (ad_harfi(metin[e]) || rakam(metin[e]))) e++;
        renk = listede(dil->anahtar, o, e - o) ? R_ANAHTAR : listede(dil->sabit, o, e - o) ? R_SABIT : listede(dil->yerlesik, o, e - o) ? R_YERLESIK : YAZI;
        return e;
    }
    renk = YAZI;
    return sonraki(o);
}
enum class Tur : uint8_t { Kapanmamis, Fazla, Uyusmaz, Bildirim, Fn, Erisim, Elif, Parantez, Suslu, NoktaliVirgul, IkiNokta, Yabanci, Ad };
constexpr uint32_t IPUCU_AZAMI = 64, YIGIN_AZAMI = 128, TANIMLI_AZAMI = 512, AD_UZUNLUK = 24;
struct Ipucu {
    uint32_t satir, ek;
    Tur tur;
    char a, b;
    char ad[AD_UZUNLUK], oneri[AD_UZUNLUK];
};
struct Acilis {
    uint8_t c;
    uint32_t satir;
};
constexpr const char* BLOK[] = {"if", "elif", "else", "while", "for", "class", "try", "catch", "finally"};
constexpr const char* BILDIRIM[] = {"let", "var", "const"};
constexpr const char* TANIM[] = {"def", "function"};
constexpr const char* ERISIM[] = {"public", "private", "protected"};
constexpr const char* YABANCI[][2] = {{"True", "true"}, {"False", "false"}, {"None", "nil"}, {"null", "nil"}};
Ipucu ipuclari[IPUCU_AZAMI];
uint32_t ipucu_adet;
Acilis yigin[YIGIN_AZAMI];
uint32_t tanimli_bas[TANIMLI_AZAMI], tanimli_boy[TANIMLI_AZAMI], tanimli_adet;

Ipucu* ipucu_ekle(uint32_t satir, Tur tur)
{
    if (ipucu_adet == IPUCU_AZAMI) return nullptr;
    Ipucu& p = ipuclari[ipucu_adet++];
    p = {};
    p.satir = satir;
    p.tur = tur;
    return &p;
}
void ad_kopyala(char* h, const uint8_t* k, uint32_t n)
{
    uint32_t i = 0;
    for (; i < n && i + 1 < AD_UZUNLUK; i++) h[i] = static_cast<char>(k[i]);
    h[i] = 0;
}
bool sozcuk(uint32_t o, uint32_t n, const char* k)
{
    uint32_t i = 0;
    while (i < n && k[i] && k[i] == static_cast<char>(metin[o + i])) i++;
    return i == n && !k[i];
}
template <uint32_t N> bool biri(uint32_t o, uint32_t n, const char* const (&l)[N])
{
    for (const char* k : l)
        if (sozcuk(o, n, k)) return true;
    return false;
}
uint32_t ad_sonu(uint32_t o, uint32_t son)
{
    while (o < son && (ad_harfi(metin[o]) || rakam(metin[o]))) o++;
    return o;
}
uint32_t bosluk_gec(uint32_t o, uint32_t son)
{
    while (o < son && (metin[o] == ' ' || metin[o] == '\t')) o++;
    return o;
}
void tanimlilari_topla()
{
    tanimli_adet = 0;
    for (uint32_t s = 0; s < satir_adet && tanimli_adet < TANIMLI_AZAMI; s++) {
        const uint32_t son = satir_sonu(s), t = bosluk_gec(satir_bas[s], son), j = ad_sonu(t, son);
        uint32_t a = t, b = j;
        if ((sozcuk(t, j - t, "fn") || sozcuk(t, j - t, "class")) && j < son && metin[j] == ' ') {
            a = j + 1;
            b = ad_sonu(a, son);
        } else {
            uint32_t k = j;
            while (k < son && metin[k] == ' ') k++;
            if (!(k < son && metin[k] == '=' && !(k + 1 < son && metin[k + 1] == '='))) continue;
        }
        if (b > a) {
            tanimli_bas[tanimli_adet] = a;
            tanimli_boy[tanimli_adet++] = b - a;
        }
    }
}
bool tanimli_mi(uint32_t o, uint32_t n)
{
    if (biri(o, n, RAI_YERLESIK)) return true;
    for (uint32_t i = 0; i < tanimli_adet; i++) {
        if (tanimli_boy[i] != n) continue;
        uint32_t j = 0;
        while (j < n && metin[tanimli_bas[i] + j] == metin[o + j]) j++;
        if (j == n) return true;
    }
    return false;
}
uint8_t kucuk(uint8_t c) { return c >= 'A' && c <= 'Z' ? static_cast<uint8_t>(c + 32) : c; }
uint32_t uzaklik(const uint8_t* a, uint32_t an, const uint8_t* b, uint32_t bn)
{
    if (an > 31 || bn > 31 || (an > bn ? an - bn : bn - an) > 2) return 99;
    uint32_t d[32];
    for (uint32_t j = 0; j <= bn; j++) d[j] = j;
    for (uint32_t i = 1; i <= an; i++) {
        uint32_t capraz = d[0];
        d[0] = i;
        for (uint32_t j = 1; j <= bn; j++) {
            const uint32_t tut = d[j];
            uint32_t m = d[j] + 1;
            if (d[j - 1] + 1 < m) m = d[j - 1] + 1;
            if (capraz + (kucuk(a[i - 1]) != kucuk(b[j - 1])) < m) m = capraz + (kucuk(a[i - 1]) != kucuk(b[j - 1]));
            d[j] = m;
            capraz = tut;
        }
    }
    return d[bn];
}
void ad_oner(uint32_t s, uint32_t o, uint32_t n)
{
    uint32_t en = 3, bn = 0;
    const uint8_t* bulunan = nullptr;
    const auto dene = [&](const uint8_t* k, uint32_t m) {
        const uint32_t u = uzaklik(metin + o, n, k, m);
        if (u < en) {
            en = u;
            bulunan = k;
            bn = m;
        }
    };
    for (const char* y : RAI_YERLESIK) dene(reinterpret_cast<const uint8_t*>(y), static_cast<uint32_t>(uzunluk(y)));
    for (uint32_t i = 0; i < tanimli_adet; i++) dene(metin + tanimli_bas[i], tanimli_boy[i]);
    if (!bulunan) return;
    if (Ipucu* p = ipucu_ekle(s, Tur::Ad)) {
        ad_kopyala(p->ad, metin + o, n);
        ad_kopyala(p->oneri, bulunan, bn);
    }
}
uint8_t kapanisi(uint8_t c) { return c == '(' ? ')' : c == '[' ? ']' : '}'; }
void satir_kalibi(uint32_t s, uint32_t bas, uint32_t son_kod, uint32_t& yd)
{
    const uint32_t bitis = son_kod + 1, t = bosluk_gec(bas, bitis), j = ad_sonu(t, bitis), n = j - t, ardi = bosluk_gec(j, bitis);
    const bool bosluklu = j < bitis && metin[j] == ' ', blok = biri(t, n, BLOK);
    const uint8_t son_c = metin[son_kod];
    const auto yanlis_blok = [&] {
        if (son_c == '{' && yd && yd <= YIGIN_AZAMI && yigin[yd - 1].c == '{' && yigin[yd - 1].satir == s) yd--;
    };
    Tur tur;
    if (bosluklu && biri(t, n, BILDIRIM)) tur = Tur::Bildirim;
    else if (bosluklu && biri(t, n, TANIM)) tur = Tur::Fn;
    else if (bosluklu && biri(t, n, ERISIM)) tur = Tur::Erisim;
    else if (sozcuk(t, n, "else") && ardi + 1 < bitis && metin[ardi] == 'i' && metin[ardi + 1] == 'f') tur = Tur::Elif;
    else if (blok && ardi < bitis && metin[ardi] == '(' && (son_c == ')' || son_c == '{')) {
        tur = Tur::Parantez;
        yanlis_blok();
    } else if ((blok || sozcuk(t, n, "fn")) && son_c == '{') {
        tur = Tur::Suslu;
        yanlis_blok();
    } else if (son_c == ';') tur = Tur::NoktaliVirgul;
    else if (blok && !yd) {
        for (uint32_t o = t; o < bitis; o++)
            if (metin[o] == ':') return;
        tur = Tur::IkiNokta;
    } else return;
    ipucu_ekle(s, tur);
}
void sozcukleri_denetle(uint32_t s)
{
    const uint32_t bas = satir_bas[s], son = satir_sonu(s);
    uint8_t dizge = 0;
    for (uint32_t o = bas; o < son;) {
        const uint8_t c = metin[o];
        if (dizge) {
            if (c == '\\') o += 2;
            else {
                if (c == dizge) dizge = 0;
                o++;
            }
            continue;
        }
        if (yorum_basi(o, son)) break;
        if (c == '"' || c == '\'') {
            dizge = c;
            o++;
            continue;
        }
        if (ad_harfi(c) && (o == bas || !(ad_harfi(metin[o - 1]) || rakam(metin[o - 1])))) {
            const uint32_t j = ad_sonu(o, son), n = j - o;
            for (const auto& y : YABANCI)
                if (sozcuk(o, n, y[0]))
                    if (Ipucu* p = ipucu_ekle(s, Tur::Yabanci)) {
                        ad_kopyala(p->ad, reinterpret_cast<const uint8_t*>(y[0]), static_cast<uint32_t>(uzunluk(y[0])));
                        ad_kopyala(p->oneri, reinterpret_cast<const uint8_t*>(y[1]), static_cast<uint32_t>(uzunluk(y[1])));
                    }
            uint32_t once = o;
            while (once > bas && (metin[once - 1] == ' ' || metin[once - 1] == '\t')) once--;
            const bool uye = once > bas && metin[once - 1] == '.';
            if (j < son && metin[j] == '(' && n >= 3 && !uye && !tanimli_mi(o, n) && !listede(dil->anahtar, o, n)) ad_oner(s, o, n);
            o = j;
            continue;
        }
        if (o + 1 < son && (c == '&' || c == '|') && metin[o + 1] == c) {
            if (Ipucu* p = ipucu_ekle(s, Tur::Yabanci)) {
                p->ad[0] = p->ad[1] = static_cast<char>(c);
                ad_kopyala(p->oneri, reinterpret_cast<const uint8_t*>(c == '&' ? "and" : "or"), c == '&' ? 3 : 2);
            }
            o += 2;
            continue;
        }
        o++;
    }
}
void ipuclarini_hesapla()
{
    ipucu_kirli = false;
    ipucu_adet = 0;
    if (dil == &DUZ) return;
    const bool rai = dil == &RAI;
    if (rai) tanimlilari_topla();
    uint32_t yd = 0;
    for (uint32_t s = 0; s < satir_adet; s++) {
        const uint32_t bas = satir_bas[s], son = satir_sonu(s), bas_derinlik = yd;
        uint32_t son_kod = YOK;
        uint8_t dizge = 0;
        for (uint32_t o = bas; o < son; o++) {
            const uint8_t c = metin[o];
            if (dizge) {
                if (c == '\\') o++;
                else if (c == dizge) dizge = 0;
                continue;
            }
            if (yorum_basi(o, son)) break;
            if (c == '"' || c == '\'') dizge = c;
            else if (c == '(' || c == '[' || c == '{') {
                if (yd < YIGIN_AZAMI) yigin[yd] = {c, s};
                yd++;
            } else if (c == ')' || c == ']' || c == '}') {
                if (!yd) {
                    if (Ipucu* p = ipucu_ekle(s, Tur::Fazla)) p->a = static_cast<char>(c);
                } else if (--yd < YIGIN_AZAMI && kapanisi(yigin[yd].c) != c) {
                    if (Ipucu* p = ipucu_ekle(s, Tur::Uyusmaz)) {
                        p->a = static_cast<char>(yigin[yd].c);
                        p->b = static_cast<char>(c);
                        p->ek = yigin[yd].satir;
                    }
                }
            }
            if (c != ' ' && c != '\t') son_kod = o;
        }
        if (rai && son_kod != YOK && !bas_derinlik) satir_kalibi(s, bas, son_kod, yd);
    }
    for (uint32_t i = 0; i < yd && i < YIGIN_AZAMI; i++)
        if (Ipucu* p = ipucu_ekle(yigin[i].satir, Tur::Kapanmamis)) p->a = static_cast<char>(yigin[i].c);
    if (rai)
        for (uint32_t s = 0; s < satir_adet; s++) sozcukleri_denetle(s);
    for (uint32_t i = 1; i < ipucu_adet; i++)
        for (uint32_t j = i; j > 0 && ipuclari[j - 1].satir > ipuclari[j].satir; j--) {
            const Ipucu t = ipuclari[j];
            ipuclari[j] = ipuclari[j - 1];
            ipuclari[j - 1] = t;
        }
}
void ipuclari_guncel()
{
    if (ipucu_kirli) ipuclarini_hesapla();
}
const Ipucu* satirdaki_ipucu(uint32_t s)
{
    for (uint32_t i = 0; i < ipucu_adet; i++)
        if (ipuclari[i].satir == s) return &ipuclari[i];
    return nullptr;
}
uint32_t ipucu_metni(char* h, uint32_t azami, const Ipucu& p, bool ascii)
{
    uint32_t n = 0;
    const auto e = [&](const char* tr, const char* as = nullptr) { n = ekle(h, n, azami, ascii && as ? as : tr); };
    const char c1[2] = {p.a, 0}, c2[2] = {p.b, 0};
    switch (p.tur) {
    case Tur::Kapanmamis: e("kapanmamış '", "kapanmamis '"); e(c1); e("'"); break;
    case Tur::Fazla: e("fazladan '"); e(c1); e("'"); break;
    case Tur::Uyusmaz:
        e("'"); e(c1); e("' satır ", "' satir ");
        n = sayi_ekle(h, n, azami, p.ek + 1);
        e("'de açıldı, '", "'de acildi, '"); e(c2); e("' ile kapanıyor", "' ile kapaniyor");
        break;
    case Tur::Bildirim: e("değişken bildirimi yok: let/var/const kaldır", "degisken bildirimi yok: let/var/const kaldir"); break;
    case Tur::Fn: e("fonksiyon anahtarı fn: def/function yerine fn yaz", "fonksiyon anahtari fn: def/function yerine fn yaz"); break;
    case Tur::Erisim: e("erişim belirteci ve dönüş tipi yok: fn ad(...):", "erisim belirteci ve donus tipi yok: fn ad(...):"); break;
    case Tur::Elif: e("else if yerine elif"); break;
    case Tur::Parantez: e("koşul parantezi gerekmez, blok : ile açılır", "kosul parantezi gerekmez, blok : ile acilir"); break;
    case Tur::Suslu: e("blok { ile değil : ile açılır", "blok { ile degil : ile acilir"); break;
    case Tur::NoktaliVirgul: e("satır sonunda ; gerekmez", "satir sonunda ; gerekmez"); break;
    case Tur::IkiNokta: e("satır sonunda : eksik", "satir sonunda : eksik"); break;
    case Tur::Yabanci: e(p.ad); e(" yerine "); e(p.oneri); break;
    case Tur::Ad: e(p.ad); e(" tanımlı değil; ", " tanimli degil; "); e(p.oneri); e(" mi?"); break;
    }
    return n;
}
void ipuclarini_bildir()
{
    if (dil == &DUZ) return;
    ipuclari_guncel();
    bildir("", "", ipucu_adet, " ipucu");
    for (uint32_t i = 0; i < ipucu_adet; i++) {
        char t[160];
        uint32_t n = sayi_ekle(t, ekle(t, 0, sizeof t, "satir "), sizeof t, ipuclari[i].satir + 1);
        n = ekle(t, n, sizeof t, ": ");
        ipucu_metni(t + n, sizeof t - n, ipuclari[i], true);
        bildir(t);
    }
}
void sonraki_ipucu()
{
    ipuclari_guncel();
    if (!ipucu_adet) {
        mesaj("ipucu yok");
        return;
    }
    const uint32_t s = satiri(imlec);
    const Ipucu* h = &ipuclari[0];
    for (uint32_t i = 0; i < ipucu_adet; i++)
        if (ipuclari[i].satir > s) {
            h = &ipuclari[i];
            break;
        }
    imlec = satir_bas[h->satir];
    bildir("ipucu satir ", "", h->satir + 1);
}
uint32_t satir_kopyala(char* h, uint32_t azami, uint32_t a, uint32_t b)
{
    uint32_t n = 0;
    for (uint32_t i = a; i < b && n + 1 < azami; i++) {
        const uint8_t c = static_cast<uint8_t>(cikti[i]);
        h[n++] = c == '\t' ? ' ' : c < 0x20 || c == 0x7F ? '?' : static_cast<char>(c);
    }
    h[n] = 0;
    return n;
}
bool basliyor(const char* t, const char* on)
{
    while (*on)
        if (*t++ != *on++) return false;
    return true;
}
long kesme_sirasi(uint32_t s)
{
    for (uint32_t i = 0; i < kesme_adet; i++)
        if (kesme[i] == s) return i;
    return -1;
}
void hd_yaz(const char* komut, uint32_t satir = YOK)
{
    char t[24];
    uint32_t n = ekle(t, 0, sizeof t, komut);
    if (satir != YOK) n = sayi_ekle(t, ekle(t, n, sizeof t, " "), sizeof t, satir + 1);
    n = ekle(t, n, sizeof t, "\n");
    if (calistir_yaz(calisan, t, n) != static_cast<long>(n)) bildir("hata ayiklayici: komut gonderilemedi: ", komut);
}
void hd_surdur(const char* komut)
{
    durdu = false;
    durak = YOK;
    hd_yaz(komut);
}
void hd_satiri(const char* m)
{
    if (basliyor(m, "satir ")) {
        uint32_t n = 0;
        for (const char* p = m + 6; *p >= '0' && *p <= '9'; p++) n = n * 10 + static_cast<uint32_t>(*p - '0');
        if (ilk_duragi_atla) {
            ilk_duragi_atla = false;
            return;
        }
        if (!n || n > satir_adet) return;
        durdu = true;
        durak = n - 1;
        yerel[0] = kuresel[0] = 0;
        if (durak < ust || durak >= ust + SATIR) ust = durak > SATIR / 2 ? durak - SATIR / 2 : 0;
        bildir("hata ayiklayici: satir ", "", n, " durdu");
        hd_yaz("g");
        return;
    }
    if (basliyor(m, "yerel: ")) {
        ekle(yerel, 0, sizeof yerel, m + 7);
        bildir("hata ayiklayici: yerel ", yerel);
    } else if (basliyor(m, "kuresel: ")) {
        ekle(kuresel, 0, sizeof kuresel, m + 9);
        bildir("hata ayiklayici: kuresel ", kuresel);
    } else bildir("hata ayiklayici: ", m);
}
void cikti_ekle(const char* t, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        if (t[i] == '\r') continue;
        if (cikti_boy == sizeof cikti) {
            constexpr uint32_t YARI = sizeof cikti / 2;
            for (uint32_t j = YARI; j < cikti_boy; j++) cikti[j - YARI] = cikti[j];
            cikti_boy -= YARI;
            cikti_satir_basi = cikti_satir_basi > YARI ? cikti_satir_basi - YARI : 0;
        }
        cikti[cikti_boy++] = t[i];
        if (ayikla && cikti_boy - cikti_satir_basi == 4 && basliyor(cikti + cikti_satir_basi, "hd> ")) cikti_boy = cikti_satir_basi;
        if (t[i] != '\n') continue;
        char s[200];
        satir_kopyala(s, sizeof s, cikti_satir_basi, cikti_boy - 1);
        if (ayikla && basliyor(s, "hd: ")) {
            cikti_boy = cikti_satir_basi;
            hd_satiri(s + 4);
            continue;
        }
        bildir("> ", s);
        cikti_satir_basi = cikti_boy;
    }
}
void calisma_bitti()
{
    if (cikti_satir_basi < cikti_boy) cikti_ekle("\n", 1);
    calisan = 0;
    ayikla = durdu = ilk_duragi_atla = false;
    durak = YOK;
    switch (sonuc.durum) {
    case CALISMA_BITTI: bildir("calistirma bitti, cikis ", "", sonuc.cikis_kodu); break;
    case CALISMA_COKTU: bildir("calistirma coktu, istisna ", "", sonuc.cikis_kodu); break;
    default: bildir("calistirma durduruldu"); break;
    }
}
bool cikti_cek()
{
    bool yeni_veri = false;
    for (uint32_t tur = 0; tur < 8; tur++) {
        char t[512];
        const long n = calistir_oku(calisan, t, sizeof t, &sonuc);
        if (n < 0) sonuc = {CALISMA_DURDURULDU, 0};
        else if (n) {
            cikti_ekle(t, static_cast<uint32_t>(n));
            yeni_veri = true;
        }
        if (sonuc.durum != CALISMA_SURUYOR) {
            calisma_bitti();
            return true;
        }
    }
    return yeni_veri;
}
bool calistirmayi_baslat(uint64_t bayrak = 0)
{
    if (dil != &RAI) {
        mesaj("yalnız .rai dosyaları çalıştırılır", UYARI);
        bildir("calistirma: yalniz .rai dosyalari");
        return false;
    }
    if (degisti || yeni) {
        if (!yazilabilir) {
            mesaj("çalıştırmak için önce kaydetmek gerekir: +yaz izni yok", UYARI);
            bildir("calistirma: kaydedilmemis degisiklik, yazma izni yok");
            return false;
        }
        kaydet();
        if (degisti || yeni) return false;
    }
    const long k = calistir(yol, yol_boy, bayrak);
    if (k < 0) {
        mesaj(k == HATA_MESGUL ? "çalıştırılamadı: çalışan program var ya da süreç yuvası yok" : "çalıştırılamadı", UYARI);
        bildir("calistirilamadi: ", hata_metni(k));
        return false;
    }
    calisan = k;
    sonuc = {CALISMA_SURUYOR, 0};
    cikti_boy = cikti_satir_basi = 0;
    panel = true;
    satir_hesapla();
    bildir(bayrak ? "hata ayiklaniyor " : "calistiriliyor ", yol);
    return true;
}
void hata_ayikla(bool devam)
{
    if (!calistirmayi_baslat(CALISTIR_HATA_AYIKLA)) return;
    ayikla = true;
    durdu = false;
    durak = YOK;
    yerel[0] = kuresel[0] = 0;
    for (uint32_t i = 0; i < kesme_adet; i++) hd_yaz("k", kesme[i]);
    ilk_duragi_atla = devam;
    if (devam) hd_yaz("d");
}
void kesme_degistir()
{
    const uint32_t s = satiri(imlec);
    const long i = kesme_sirasi(s);
    if (i >= 0) kesme[i] = kesme[--kesme_adet];
    else if (kesme_adet == KESME_AZAMI) {
        mesaj("en çok 32 kesme noktası", UYARI);
        return;
    } else kesme[kesme_adet++] = s;
    bildir(i >= 0 ? "kesme noktasi silindi: satir " : "kesme noktasi: satir ", "", s + 1);
    if (ayikla && calisan) hd_yaz(i >= 0 ? "s" : "k", s);
}
bool hd_tusu(const PencereOlayi& o)
{
    const bool shift = o.degistirici & DEGIS_SHIFT;
    switch (o.tus) {
    case TUS_F9: kesme_degistir(); return true;
    case TUS_F5:
        if (!calisan) hata_ayikla(true);
        else if (ayikla && durdu) hd_surdur("d");
        return true;
    case TUS_F10:
    case TUS_F11:
        if (!calisan) hata_ayikla(false);
        else if (ayikla && durdu) hd_surdur(o.tus == TUS_F10 ? "u" : shift ? "c" : "a");
        return true;
    default: return false;
    }
}
void panel_ciz(char* t, uint32_t azami)
{
    const uint32_t y0 = SY + SATIR * SY;
    kutu(0, y0, G, SY, CIKTI_UST);
    uint32_t renk = UYARI;
    uint32_t n = ekle(t, 0, azami, "Çıktı: ");
    switch (calisan ? CALISMA_SURUYOR : sonuc.durum) {
    case CALISMA_SURUYOR:
        if (ayikla && durdu) n = ekle(t, sayi_ekle(t, ekle(t, n, azami, "satır "), azami, durak + 1), azami, " durdu: F5 devam, F10 üstünden, F11 adım, Shift+F11 çık, Esc durdur");
        else n = ekle(t, n, azami, ayikla ? "hata ayıklanıyor, Esc durdurur" : "çalışıyor, Esc durdurur");
        renk = ayikla && durdu ? DURAK_RENGI : YAZI;
        break;
    case CALISMA_BITTI:
        n = sayi_ekle(t, ekle(t, n, azami, "bitti, çıkış "), azami, sonuc.cikis_kodu);
        if (!sonuc.cikis_kodu) renk = BASARI;
        break;
    case CALISMA_COKTU: n = sayi_ekle(t, ekle(t, n, azami, "çöktü, istisna "), azami, sonuc.cikis_kodu); break;
    default: n = ekle(t, n, azami, "durduruldu"); break;
    }
    if (!calisan) ekle(t, n, azami, "  Esc kapatır");
    yazi(HG / 2, y0, t, renk, G - HG / 2);
    if (panel_v < 2) return;
    kutu(0, y0 + SY, G, (panel_v - 1) * SY, CIKTI_ZEMINI);
    uint32_t bas[PANEL], son[PANEL], k = 0;
    uint32_t e = cikti_boy && cikti[cikti_boy - 1] == '\n' ? cikti_boy - 1 : cikti_boy;
    while (cikti_boy && k < panel_v - 1) {
        uint32_t a = e;
        while (a && cikti[a - 1] != '\n') a--;
        bas[k] = a;
        son[k++] = e;
        if (!a) break;
        e = a - 1;
    }
    for (uint32_t i = 0; i < k; i++) {
        satir_kopyala(t, azami, bas[i], son[i]);
        yazi(HG / 2, y0 + (k - i) * SY, t, YAZI, G - HG / 2);
    }
}
void satir_ciz(uint32_t s, uint32_t y)
{
    const uint32_t son = satir_sonu(s);
    uint32_t c = 0, renk = YAZI, bitis = 0;
    for (uint32_t o = satir_bas[s]; o < son && c < sol + SUTUN;) {
        if (o >= bitis) bitis = belirtec(o, son, renk);
        const char* p = reinterpret_cast<const char*>(metin + o);
        const uint32_t kod = tuval::utf8(p);
        if (c >= sol && kod != '\t') tuval::harf(tv, OLUK + KENAR + (c - sol) * HG, y, kod, renk);
        c = ilerle(c, metin[o]);
        o = sonraki(o);
    }
}
void ciz()
{
    ipuclari_guncel();
    kutu(0, 0, G, V, ZEMIN);
    kutu(0, 0, G, SY, UST_ZEMIN);
    char t[YOL_AZAMI + 64];
    uint32_t n = ekle(t, 0, sizeof t, "RaidenIDE  ");
    n = ekle(t, n, sizeof t, yol);
    if (degisti) n = ekle(t, n, sizeof t, " *");
    if (yeni) n = ekle(t, n, sizeof t, "  (yeni)");
    if (!yazilabilir) ekle(t, n, sizeof t, "  [salt okunur]");
    yazi(HG / 2, 0, t, YAZI, G - HG / 2);
    kutu(0, SY, OLUK, SATIR * SY, OLUK_ZEMINI);
    const uint32_t is = satiri(imlec);
    for (uint32_t r = 0; r < SATIR && ust + r < satir_adet; r++) {
        const uint32_t s = ust + r, y = SY + r * SY;
        if (s == durak) kutu(OLUK, y, G - OLUK, SY, DURAK_ZEMINI);
        else if (s == is) kutu(OLUK, y, G - OLUK, SY, SATIR_ZEMINI);
        if (kesme_sirasi(s) >= 0) kutu(4 * K, y + SY / 2 - 3 * K, 6 * K, 6 * K, KESME_RENGI);
        if (s == durak) kutu(OLUK - 2 * K, y, 2 * K, SY, DURAK_RENGI);
        char no[12];
        const uint32_t h = sayi_ekle(no, 0, sizeof no, s + 1);
        const bool imli = satirdaki_ipucu(s);
        if (imli) kutu(0, y + K, 2 * K, SY - 2 * K, UYARI);
        yazi(OLUK - (h + 1) * HG + HG / 2, y, no, imli ? UYARI : s == is ? YAZI : SONUK, OLUK);
        satir_ciz(s, y);
    }
    const uint32_t c = sutun(satir_bas[is], imlec);
    if (is >= ust && is < ust + SATIR && c >= sol && c < sol + SUTUN) kutu(OLUK + KENAR + (c - sol) * HG - K, SY + (is - ust) * SY + K, K, SY - 2 * K, IMLEC);
    if (panel_v) panel_ciz(t, sizeof t);
    kutu(0, V - 2 * SY, G, SY, IPUCU_ZEMINI);
    if (ayikla && durdu) {
        n = sayi_ekle(t, ekle(t, 0, sizeof t, "satır "), sizeof t, durak + 1);
        n = ekle(t, ekle(t, n, sizeof t, "  yerel: "), sizeof t, yerel[0] ? yerel : "-");
        ekle(t, ekle(t, n, sizeof t, "  küresel: "), sizeof t, kuresel[0] ? kuresel : "-");
        yazi(HG / 2, V - 2 * SY, t, DURAK_RENGI, G - HG / 2);
    } else if (dil != &DUZ) {
        if (const Ipucu* p = satirdaki_ipucu(is)) {
            ipucu_metni(t, sizeof t, *p, false);
            yazi(HG / 2, V - 2 * SY, t, UYARI, G - HG / 2);
        } else if (ipucu_adet) {
            ekle(t, sayi_ekle(t, 0, sizeof t, ipucu_adet), sizeof t, " ipucu, Ctrl+E sonrakine gider");
            yazi(HG / 2, V - 2 * SY, t, SONUK, G - HG / 2);
        }
    }
    kutu(0, V - SY, G, SY, DURUM_ZEMINI);
    n = ekle(t, 0, sizeof t, "satır ");
    n = sayi_ekle(t, n, sizeof t, is + 1);
    n = ekle(t, n, sizeof t, ", sütun ");
    n = sayi_ekle(t, n, sizeof t, c + 1);
    n = ekle(t, n, sizeof t, "  ");
    ekle(t, n, sizeof t, dil->ad);
    const uint32_t x = yazi(HG / 2, V - SY, t, YAZI, G);
    const char* yardim = dil == &RAI ? "Ctrl+S kaydet  Ctrl+R çalıştır  Esc çık" : "Ctrl+S kaydet  Esc çık";
    yazi(x + 2 * HG, V - SY, durum[0] ? durum : yardim, durum[0] ? durum_rengi : SONUK, G - HG / 2);
    pencere_ciz(pencere, 0, 0, G, V, ekran);
}

bool tus(const PencereOlayi& o)
{
    const bool ctrl = o.degistirici & DEGIS_CTRL;
    if (o.deger == 0x1B && calisan) {
        calistir_durdur(calisan);
        mesaj("durduruluyor");
        return true;
    }
    if (o.deger == 0x1B && panel) {
        panel = false;
        satir_hesapla();
        return true;
    }
    if (o.deger == 0x1B) {
        if (!degisti || cikis_onay) return false;
        cikis_onay = true;
        bildir("kaydedilmemis degisiklik var, cikmak icin yine Esc");
        mesaj("kaydedilmemiş değişiklik var: Esc yine çıkar, Ctrl+S kaydeder", UYARI);
        return true;
    }
    cikis_onay = false;
    durum[0] = 0;
    if (ctrl && (o.deger | 0x20) == 's') {
        kaydet();
        ipuclarini_bildir();
        return true;
    }
    if (ctrl && (o.deger | 0x20) == 'e') {
        sonraki_ipucu();
        return true;
    }
    if (ctrl && (o.deger | 0x20) == 'r') {
        calistirmayi_baslat();
        return true;
    }
    if (!o.deger && dil == &RAI && hd_tusu(o)) return true;
    const bool dikey_mi = o.tus == TUS_YUKARI || o.tus == TUS_ASAGI || o.tus == TUS_SAYFA_YUKARI || o.tus == TUS_SAYFA_ASAGI;
    if (!dikey_mi) istenen = YOK;
    switch (o.tus) {
    case TUS_SOL: imlec = onceki(imlec); return true;
    case TUS_SAG: imlec = sonraki(imlec); return true;
    case TUS_YUKARI: dikey(-1); return true;
    case TUS_ASAGI: dikey(1); return true;
    case TUS_SAYFA_YUKARI: dikey(-static_cast<long>(SATIR)); return true;
    case TUS_SAYFA_ASAGI: dikey(SATIR); return true;
    case TUS_BAS:
        if (ctrl) imlec = 0;
        else basa();
        return true;
    case TUS_SON: imlec = ctrl ? boy : satir_sonu(satiri(imlec)); return true;
    case TUS_SIL: cikar(imlec, sonraki(imlec)); return true;
    default: break;
    }
    if (ctrl) return true;
    if (o.deger == '\n') yeni_satir();
    else if (o.deger == '\b') geri();
    else if (o.deger == '\t') sekme();
    else if (o.deger >= 0x20 && o.deger != 0x7F) kod_koy(static_cast<uint32_t>(o.deger));
    return true;
}
void tik(const PencereOlayi& o)
{
    if (!(o.deger & DUGME_SOL) || o.y < static_cast<int>(SY)) return;
    const uint32_t r = (static_cast<uint32_t>(o.y) - SY) / SY;
    if (r >= SATIR) return;
    uint32_t s = ust + r;
    if (s >= satir_adet) s = satir_adet - 1;
    const uint32_t x = o.x > static_cast<int>(OLUK + KENAR) ? static_cast<uint32_t>(o.x) - OLUK - KENAR : 0;
    imlec = sutundaki(s, sol + (x + HG / 2) / HG);
    istenen = YOK;
    gorunur();
}
void kaydir(int adim)
{
    long y = static_cast<long>(ust) + 3l * adim;
    const long en = static_cast<long>(satir_adet) - 1;
    ust = static_cast<uint32_t>(y < 0 ? 0 : y > en ? en : y);
}

}

extern "C" long ana(long argc, char** argv)
{
    const bool denetim = argc == 3 && ayni(argv[1], "-d");
    if (argc != 2 && !denetim) {
        yaz("kullanim: raidenide [-d] <dosya>\n");
        return 1;
    }
    yol = argv[argc - 1];
    yol_boy = uzunluk(yol);
    if (!yol_boy || yol_boy >= YOL_AZAMI) {
        yaz("raidenide: yol gecersiz\n");
        return 1;
    }
    if (!obek_en_az(METIN_YERI + DIZIN_YERI)) {
        yaz("raidenide: bellek yok\n");
        return 1;
    }
    metin = reinterpret_cast<uint8_t*>(OBEK_TABAN);
    satir_bas = reinterpret_cast<uint32_t*>(OBEK_TABAN + METIN_YERI);
    const auto uzanti = [](const char* u) {
        const uint64_t n = uzunluk(u);
        if (yol_boy <= n) return false;
        for (uint64_t i = 0; i < n; i++) {
            const char c = yol[yol_boy - n + i];
            if ((c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c) != u[i]) return false;
        }
        return true;
    };
    if (uzanti(".rai")) dil = &RAI;
    else if (uzanti(".py")) dil = &PY;
    else if (uzanti(".ps1") || uzanti(".sh")) dil = &KABUK;
    else
        for (const char* u : C_UZANTI)
            if (uzanti(u)) dil = &C_AILESI;
    yazilabilir = yetenekler() & YET_YAZ;
    if (const long r = yukle()) {
        bildir(yol, ": ", YOK, neden(r));
        return 1;
    }
    dizinle();
    if (yeni) bildir(yol, " yeni dosya");
    else {
        char t[48];
        uint32_t n = sayi_ekle(t, 0, sizeof t, boy);
        n = ekle(t, n, sizeof t, " bayt, ");
        n = sayi_ekle(t, n, sizeof t, satir_adet);
        ekle(t, n, sizeof t, crlf ? " satir, crlf" : " satir");
        bildir(yol, " ", YOK, t);
    }
    ipuclarini_bildir();
    if (denetim) return 0;
    if (!boyut_kur(ILK_G, ILK_V)) {
        yaz("raidenide: bellek yok\n");
        return 1;
    }
    pencere = pencere_ac("raidenide", 9 | PENCERE_BOYUTLANIR, G, V);
    if (pencere <= 0) {
        bildir("pencere: ", "", YOK, neden(pencere));
        return 1;
    }
    ciz();
    for (uint32_t biriken = 0;;) {
        PencereOlayi o;
        const long r = pencere_olay(pencere, &o, biriken ? 0 : calisan ? 25 : PENCERE_BEKLE_AZAMI_MS);
        if (r == HATA_TANITICI) {
            yaz(degisti ? "raidenide: pencere kapatildi, kaydedilmemis degisiklik atildi\n" : "raidenide: pencere kapatildi\n");
            return 0;
        }
        if (r < 0) {
            bildir("olay: ", "", YOK, neden(r));
            return 1;
        }
        if (!r) {
            if ((calisan && cikti_cek()) || biriken) ciz();
            biriken = 0;
            continue;
        }
        if (o.tur == OLAY_BOYUT) {
            if (o.x > 0 && o.y > 0 && boyut_kur(static_cast<uint32_t>(o.x), static_cast<uint32_t>(o.y))) gorunur();
        } else if (o.tur == OLAY_TIK) tik(o);
        else if (o.tur == OLAY_TEKERLEK) kaydir(o.deger);
        else if (o.tur == OLAY_TUS) {
            if (!tus(o)) {
                pencere_kapat(pencere);
                yaz(degisti ? "raidenide: cikildi, kaydedilmemis degisiklik atildi\n" : "raidenide: cikildi\n");
                return 0;
            }
            gorunur();
        }
        if (++biriken >= PENCERE_OLAY_AZAMI) {
            ciz();
            biriken = 0;
        }
    }
}

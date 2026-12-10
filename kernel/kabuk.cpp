#include "../user/rt/abi.hpp"
#include "kabuk.hpp"
#include "cokme.hpp"
#include "dosya/dosya.hpp"
#include "surec/surec.hpp"
#include "gosteri/pencere.hpp"
#include "surucu/seri.hpp"
#include "yetki.hpp"

namespace kabuk {

static_assert(SATIR_AZAMI == static_cast<int>(abi::KABUK_SATIR_AZAMI) && SATIR_AZAMI * 4 < static_cast<int>(abi::GIRIS_CIKIS_AZAMI), "satir kabuga ve on plan girdisine sigmali");
uint32_t utf8_yaz(uint32_t k, char* h)
{
    if (k < 0x80) {
        h[0] = static_cast<char>(k);
        return 1;
    }
    if (k < 0x800) {
        h[0] = static_cast<char>(0xC0 | k >> 6);
        h[1] = static_cast<char>(0x80 | (k & 0x3F));
        return 2;
    }
    if (k < 0x10000) {
        h[0] = static_cast<char>(0xE0 | k >> 12);
        h[1] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
        h[2] = static_cast<char>(0x80 | (k & 0x3F));
        return 3;
    }
    h[0] = static_cast<char>(0xF0 | k >> 18);
    h[1] = static_cast<char>(0x80 | (k >> 12 & 0x3F));
    h[2] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
    h[3] = static_cast<char>(0x80 | (k & 0x3F));
    return 4;
}

namespace {

constexpr const char* KOMUTLAR[] = {"ag", "airblade", "bekle", "calistir", "cik", "denetim", "diller", "fare", "imlec", "kart", "klavye", "oldur", "pencere", "ping", "programlar", "ps", "root", "rs", "saat", "yardim"};
constexpr uint32_t ADAY_AZAMI = 128, DIZIN_TARAMA_AZAMI = 1024;
struct Aday {
    char ad[abi::AD_AZAMI];
    bool dizin;
};
struct Tamamlayici {
    uint32_t son[SATIR_AZAMI];
    int son_n = -1, bas = 0;
    uint32_t adet = 0, sira = 0;
    char onek[abi::YOL_AZAMI];
    Aday aday[ADAY_AZAMI];
};
Tamamlayici tamamlayici;
char kucuk(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }
bool baslar(const char* ad, const char* onek)
{
    for (; *onek; ad++, onek++)
        if (kucuk(*ad) != kucuk(*onek)) return false;
    return true;
}
int kiyasla(const char* a, const char* b)
{
    for (; *a && *a == *b; a++, b++) {}
    return static_cast<uint8_t>(*a) - static_cast<uint8_t>(*b);
}
uint32_t utf8_oku(const char*& p)
{
    const uint8_t a = static_cast<uint8_t>(*p++);
    int ek = a >= 0xF0 ? 3 : a >= 0xE0 ? 2 : a >= 0xC0 ? 1 : 0;
    uint32_t k = ek == 3 ? a & 0x07 : ek == 2 ? a & 0x0F : ek == 1 ? a & 0x1F : a;
    for (; ek && (static_cast<uint8_t>(*p) & 0xC0) == 0x80; ek--) k = k << 6 | (static_cast<uint8_t>(*p++) & 0x3F);
    return k;
}
void aday_ekle(Tamamlayici& t, const char* ad, bool dizin)
{
    uint32_t i = 0;
    while (i < t.adet && kiyasla(t.aday[i].ad, ad) < 0) i++;
    if (i == ADAY_AZAMI || (i < t.adet && !kiyasla(t.aday[i].ad, ad))) return;
    if (t.adet < ADAY_AZAMI) t.adet++;
    for (uint32_t j = t.adet - 1; j > i; j--) t.aday[j] = t.aday[j - 1];
    uint32_t b = 0;
    for (; ad[b] && b + 1 < sizeof t.aday[i].ad; b++) t.aday[i].ad[b] = ad[b];
    t.aday[i].ad[b] = 0;
    t.aday[i].dizin = dizin;
}
void dizinden_topla(Tamamlayici& t, const char* dizin, const char* on, const char* uzanti)
{
    uint64_t boy = 0, uzanti_boy = 0;
    while (dizin[boy]) boy++;
    while (uzanti && uzanti[uzanti_boy]) uzanti_boy++;
    abi::DizinGirdisi g;
    for (uint64_t sira = 0; sira < DIZIN_TARAMA_AZAMI && dosya::dizin_oku(dizin, boy, sira, g) == 1; sira++) {
        g.ad[sizeof g.ad - 1] = 0;
        if (uzanti) {
            uint64_t ad_boy = 0;
            while (g.ad[ad_boy]) ad_boy++;
            if (g.dizin || ad_boy <= uzanti_boy || kiyasla(g.ad + ad_boy - uzanti_boy, uzanti)) continue;
            g.ad[ad_boy - uzanti_boy] = 0;
        }
        if (baslar(g.ad, on)) aday_ekle(t, g.ad, g.dizin);
    }
}
bool sozcuk_esit(const uint32_t* s, int boy, const char* ad)
{
    for (int i = 0; i < boy; i++)
        if (!ad[i] || s[i] != static_cast<uint8_t>(ad[i])) return false;
    return !ad[boy];
}
void adaylari_topla(Tamamlayici& t, const uint32_t* satir, int n)
{
    t.adet = t.sira = 0;
    t.onek[0] = 0;
    t.bas = n;
    while (t.bas && satir[t.bas - 1] != ' ') t.bas--;
    char s[abi::YOL_AZAMI];
    uint32_t b = 0;
    for (int i = t.bas; i < n; i++) {
        if (satir[i] > 0x10FFFF || b + 6 >= sizeof s) return;
        b += utf8_yaz(satir[i], s + b);
    }
    s[b] = 0;
    int onceki = 0;
    bool calistir_mi = false;
    for (int i = 0; i < t.bas;) {
        while (i < t.bas && satir[i] == ' ') i++;
        if (i == t.bas) break;
        const int ilk = i;
        while (i < t.bas && satir[i] != ' ') i++;
        if (satir[ilk] == '+') continue;
        if (!onceki++) calistir_mi = sozcuk_esit(satir + ilk, i - ilk, "calistir");
    }
    int bolu = -1;
    for (uint32_t i = 0; i < b; i++)
        if (s[i] == '/') bolu = static_cast<int>(i);
    if (s[0] == '+') {
        for (const abi::IzinAdi& z : abi::IZIN_ADLARI)
            if (baslar(z.ad, s)) aday_ekle(t, z.ad, false);
        return;
    }
    if (bolu < 0 && !onceki) {
        for (const char* k : KOMUTLAR)
            if (baslar(k, s)) aday_ekle(t, k, false);
        dizinden_topla(t, "/bin", s, ".rai");
        return;
    }
    if (bolu < 0 && calistir_mi) {
        for (uint32_t i = 0; const char* ad = surec::program_adi(i); i++)
            if (baslar(ad, s)) aday_ekle(t, ad, false);
        return;
    }
    uint32_t o = 0;
    if (s[0] != '/') t.onek[o++] = '/';
    for (int i = 0; i <= bolu; i++) t.onek[o++] = s[i];
    t.onek[o] = 0;
    char dizin[abi::YOL_AZAMI];
    const uint32_t d = o > 1 ? o - 1 : 1;
    for (uint32_t i = 0; i < d; i++) dizin[i] = t.onek[i];
    dizin[d] = 0;
    dizinden_topla(t, dizin, s + bolu + 1, nullptr);
}
int aday_yaz(const Tamamlayici& t, uint32_t* satir, int n, int azami, const char* son_ek, int& sabit)
{
    uint32_t yeni[abi::YOL_AZAMI + abi::AD_AZAMI + 2];
    int m = 0;
    const char* const parca[] = {t.onek, t.aday[t.sira].ad, son_ek};
    for (const char* p : parca)
        while (*p) yeni[m++] = utf8_oku(p);
    if (t.bas + m > azami) return n;
    int ortak = 0;
    while (ortak < m && t.bas + ortak < n && satir[t.bas + ortak] == yeni[ortak]) ortak++;
    for (int i = ortak; i < m; i++) satir[t.bas + i] = yeni[i];
    sabit = t.bas + ortak;
    return t.bas + m;
}
int tamamla_ic(Tamamlayici& t, uint32_t* satir, int n, int azami, int& sabit)
{
    sabit = n;
    bool suren = t.adet > 1 && t.son_n == n;
    for (int i = 0; suren && i < n; i++) suren = t.son[i] == satir[i];
    int yeni;
    if (suren) {
        t.sira = (t.sira + 1) % t.adet;
        yeni = aday_yaz(t, satir, n, azami, "", sabit);
    } else {
        adaylari_topla(t, satir, n);
        t.son_n = -1;
        if (!t.adet) return n;
        if (t.adet == 1) return aday_yaz(t, satir, n, azami, t.aday[0].dizin ? "/" : " ", sabit);
        yeni = aday_yaz(t, satir, n, azami, "", sabit);
        if (yeni == n && sabit == n) {
            t.sira = 1;
            yeni = aday_yaz(t, satir, n, azami, "", sabit);
        }
    }
    t.son_n = yeni;
    for (int i = 0; i < yeni; i++) t.son[i] = satir[i];
    return yeni;
}
uint32_t sinanan = 0;
int sinama_satiri(uint32_t* satir, const char* metin)
{
    int n = 0;
    while (*metin) satir[n++] = utf8_oku(metin);
    return n;
}
int dene(const char* girdi, int tab, const char* beklenen, int azami = SATIR_AZAMI)
{
    static uint32_t satir[SATIR_AZAMI], hedef[SATIR_AZAMI];
    int n = sinama_satiri(satir, girdi), sabit = n;
    tamamlayici.son_n = -1;
    for (int i = 0; i < tab; i++) n = tamamla_ic(tamamlayici, satir, n, azami, sabit);
    const int m = sinama_satiri(hedef, beklenen);
    bool dogru = n == m;
    for (int i = 0; dogru && i < n; i++) dogru = satir[i] == hedef[i];
    if (!dogru) {
        seri::yaz("tamamlama oz sinama: '");
        seri::yaz(girdi);
        seri::yaz("' -> '");
        for (int i = 0; i < n; i++) seri::yaz_utf8(satir[i]);
        seri::yaz("', beklenen '");
        seri::yaz(beklenen);
        seri::yaz("'\n");
        cokme::panik("tamamlama oz sinama: satir yanlis tamamlandi");
    }
    sinanan++;
    return sabit;
}

}

int tamamla(uint32_t* satir, int n, int azami, int& sabit) { return tamamla_ic(tamamlayici, satir, n, azami, sabit); }
void tamamla_oz_sinama()
{
    if (dene("yar", 1, "yardim ") != 3) cokme::panik("tamamlama oz sinama: yazilan onek yeniden yazildi");
    dene("+de", 1, "+denetim ");
    dene("+", 1, "+ag");
    dene("+", 2, "+denetim");
    dene("+", 11, "+yaz");
    dene("+", 12, "+ag");
    dene("+k", 1, "+kart ");
    dene("+o", 1, "+oldur");
    dene("+ol", 1, "+oldur ");
    dene("+ot", 1, "+oturum ");
    dene("+di", 1, "+dinle ");
    dene("+e", 1, "+ekran ");
    dene("sha", 1, "sha256 ");
    dene("+yaz sha", 1, "+yaz sha256 ");
    dene("/pro", 1, "/prog/");
    dene("prog/zayif_h", 1, "/prog/zayif_hedef ");
    if (dene("sha256 /prog/ZAYIF_H", 1, "sha256 /prog/zayif_hedef ") != 13) cokme::panik("tamamlama oz sinama: harf buyuklugu duzeltilmedi");
    dene("calistir zayif", 1, "calistir zayif_hedef ");
    dene("calistir +ag bagl", 1, "calistir +ag baglan ");
    dene("calistir merh", 1, "calistir merhaba ");
    dene("yok_boyle", 1, "yok_boyle");
    dene("cat /yok/x", 2, "cat /yok/x");
    dene("yar", 1, "yar", 6);
    dene("yar", 1, "yardim ", 7);
    static uint32_t satir[SATIR_AZAMI];
    int n = sinama_satiri(satir, "+"), sabit;
    tamamlayici.son_n = -1;
    n = tamamla_ic(tamamlayici, satir, n, SATIR_AZAMI, sabit);
    satir[1] = 'y';
    satir[2] = 'a';
    n = tamamla_ic(tamamlayici, satir, n, SATIR_AZAMI, sabit);
    if (n != 7 || satir[1] != 'y' || satir[3] != 'k') cokme::panik("tamamlama oz sinama: degisen satirda eski adaylar surdu");
    n = tamamla_ic(tamamlayici, satir, 2, SATIR_AZAMI, sabit);
    if (n != 7 || satir[3] != 'k') cokme::panik("tamamlama oz sinama: kisalan satirda eski adaylar surdu");
    tamamlayici.son_n = -1;
    static struct {
        Tamamlayici t;
        uint64_t nobet;
    } kap;
    constexpr uint64_t NOBET = 0x5A5A5A5A5A5A5A5A;
    kap.nobet = NOBET;
    char ad[] = "a000";
    for (uint32_t tur = 0; tur < 2; tur++) {
        kap.t.adet = 0;
        for (uint32_t i = 0; i < ADAY_AZAMI + 40; i++) {
            const uint32_t v = tur ? ADAY_AZAMI + 39 - i : i;
            ad[1] = static_cast<char>('0' + v / 100);
            ad[2] = static_cast<char>('0' + v / 10 % 10);
            ad[3] = static_cast<char>('0' + v % 10);
            aday_ekle(kap.t, ad, false);
        }
        if (kap.nobet != NOBET || kap.t.adet != ADAY_AZAMI || kiyasla(kap.t.aday[0].ad, "a000") || kiyasla(kap.t.aday[ADAY_AZAMI - 1].ad, "a127"))
            cokme::panik("tamamlama oz sinama: aday dizisi sinirini korumadi");
    }
    kap.t.adet = 0;
    aday_ekle(kap.t, "x", false);
    aday_ekle(kap.t, "x", false);
    if (kap.t.adet != 1) cokme::panik("tamamlama oz sinama: ayni aday iki kez eklendi");
    kap.t.adet = 0;
    dizinden_topla(kap.t, "/prog", "", ".rai");
    if (kap.t.adet) cokme::panik("tamamlama oz sinama: uzantisi tutmayan dosya arac sayildi");
    seri::yaz("tamamlama oz sinama: ");
    seri::yaz_sayi(sinanan + 6);
    seri::yaz(" durum dogru (komut, izin, yol, program, dongu, sinir).\n");
}

const char* istem() { return yetki::root_mu() ? "raiden# " : "raiden> "; }
void masaustunden_ac()
{
    if (const uint64_t var = surec::ada_gore_bul("gezgin")) {
        seri::yaz(pencere::sahibinkini_one_al(var) ? "masaustu: gezgin one alindi\n" : "masaustu: gezgin zaten aciliyor\n");
        return;
    }
    const bool root = yetki::root_mu();
    const uint64_t k = surec::baslat("gezgin", abi::YET_EKRAN | (root ? abi::YET_YAZ : 0));
    if (!k) {
        seri::yaz("masaustu: gezgin acilamadi\n");
        return;
    }
    seri::yaz("masaustu: surec ");
    seri::yaz_sayi(k);
    seri::yaz(root ? " basladi: gezgin +ekran +yaz\n" : " basladi: gezgin +ekran\n");
}

}

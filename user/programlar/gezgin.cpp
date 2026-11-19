#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

#include "../../kernel/gosteri/yazi.inc"

constexpr uint32_t K = 2, HG = (YAZI_G + 1) * K, SY = (YAZI_Y + 2) * K;
constexpr uint32_t LISTE = 12, G = 480, V = (LISTE + 2) * SY;
constexpr uint32_t GIRDI_AZAMI = 256, BOY_ENI = 7 * HG, KAYDIRMA_ENI = 4;
constexpr uint32_t ZEMIN = 0x12121E, ZEMIN_IKI = 0x17171F, SECILI = 0x961420, YOL_ZEMINI = 0x30161C, DURUM_ZEMINI = 0x1A0E16;
constexpr uint32_t YAZI = 0xF0E6E6, DIZIN = 0xFF6050, SONUK = 0x70707C, KAYDIRMA = 0x5A3040;
constexpr uint32_t TUS_SAYFA_YUKARI = 0x149, TUS_SAYFA_ASAGI = 0x151, TUS_BAS = 0x147, TUS_SON = 0x14F;

uint32_t ekran[G * V];
DizinGirdisi girdiler[GIRDI_AZAMI + 1];
uint32_t adet, secili, ust;
bool tasti;
char yol[YOL_AZAMI] = "/";
char durum[96];
long pencere;

uint32_t utf8(const char*& s)
{
    const auto b = [&](int i) { return static_cast<uint32_t>(static_cast<uint8_t>(s[i])); };
    const uint32_t c = b(0);
    if (c < 0x80) {
        s++;
        return c;
    }
    if ((c & 0xE0) == 0xC0 && (b(1) & 0xC0) == 0x80) {
        s += 2;
        return (c & 0x1F) << 6 | (b(1) & 0x3F);
    }
    if ((c & 0xF0) == 0xE0 && (b(1) & 0xC0) == 0x80 && (b(2) & 0xC0) == 0x80) {
        s += 3;
        return (c & 0x0F) << 12 | (b(1) & 0x3F) << 6 | (b(2) & 0x3F);
    }
    s++;
    return '?';
}
const uint8_t* glif(uint32_t kod)
{
    if (kod >= YAZI_ASCII_ILK && kod <= YAZI_ASCII_SON) return YAZI_ASCII[kod - YAZI_ASCII_ILK];
    for (const auto& g : YAZI_EK)
        if (g.kod == kod) return g.satir;
    return YAZI_ASCII['?' - YAZI_ASCII_ILK];
}
void kutu(uint32_t x, uint32_t y, uint32_t g, uint32_t v, uint32_t rgb)
{
    for (uint32_t r = y; r < y + v && r < V; r++)
        for (uint32_t c = x; c < x + g && c < G; c++) ekran[r * G + c] = rgb;
}
void harf(uint32_t x, uint32_t y, uint32_t kod, uint32_t rgb)
{
    const uint8_t* g = glif(kod);
    for (uint32_t r = 0; r < YAZI_Y * K; r++)
        for (uint32_t c = 0; c < YAZI_G * K; c++)
            if (g[r / K] >> (YAZI_G - 1 - c / K) & 1) ekran[(y + K + r) * G + x + c] = rgb;
}
uint32_t harf_sayisi(const char* s)
{
    uint32_t n = 0;
    while (*s) {
        utf8(s);
        n++;
    }
    return n;
}
uint32_t yazi(uint32_t x, uint32_t y, const char* s, uint32_t rgb, uint32_t sinir)
{
    const uint32_t n = harf_sayisi(s), sigan = sinir > x ? (sinir - x) / HG : 0;
    for (uint32_t i = 0; *s && i < sigan; i++) {
        const uint32_t kod = utf8(s);
        harf(x, y, i + 1 == sigan && n > sigan ? '~' : kod, rgb);
        x += HG;
    }
    return x;
}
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
void boy_yaz(char* h, uint32_t azami, uint64_t b)
{
    const char* birim = " B";
    if (b >= 1024 * 1024) {
        b = (b + 512 * 1024) / (1024 * 1024);
        birim = " MB";
    } else if (b >= 1024) {
        b = (b + 512) / 1024;
        birim = " KB";
    }
    ekle(h, sayi_ekle(h, 0, azami, b), azami, birim);
}
bool kokte() { return yol[0] == '/' && !yol[1]; }
bool once(const DizinGirdisi& a, const DizinGirdisi& b)
{
    if (a.dizin != b.dizin) return a.dizin;
    const char *x = a.ad, *y = b.ad;
    while (*x && *x == *y) {
        x++;
        y++;
    }
    return static_cast<uint8_t>(*x) < static_cast<uint8_t>(*y);
}
void ciz()
{
    kutu(0, 0, G, SY, YOL_ZEMINI);
    const uint32_t n = harf_sayisi(yol), sigan = (G - 2 * HG) / HG;
    const char* p = yol;
    for (uint32_t i = 0; n > sigan && i < n - sigan + 1; i++) utf8(p);
    if (n > sigan) harf(HG / 2, 0, '<', SONUK);
    yazi(HG / 2 + (n > sigan ? HG : 0), 0, p, YAZI, G - HG / 2);
    for (uint32_t r = 0; r < LISTE; r++) {
        const uint32_t i = ust + r, y = (r + 1) * SY;
        kutu(0, y, G, SY, i < adet && i == secili ? SECILI : r % 2 ? ZEMIN_IKI : ZEMIN);
        if (i >= adet) continue;
        const DizinGirdisi& g = girdiler[i];
        const uint32_t boy_x = G - KAYDIRMA_ENI - HG - BOY_ENI;
        const uint32_t son = yazi(HG / 2, y, g.ad, g.dizin ? DIZIN : YAZI, boy_x - HG);
        if (g.dizin) {
            if (son + HG <= boy_x - HG) harf(son, y, '/', DIZIN);
            continue;
        }
        char b[16];
        boy_yaz(b, sizeof b, g.boy);
        yazi(boy_x + BOY_ENI - harf_sayisi(b) * HG, y, b, i == secili ? YAZI : SONUK, G);
    }
    kutu(G - KAYDIRMA_ENI, SY, KAYDIRMA_ENI, LISTE * SY, ZEMIN);
    if (adet > LISTE) {
        const uint32_t boy = LISTE * SY * LISTE / adet, yer = SY + LISTE * SY * ust / adet;
        kutu(G - KAYDIRMA_ENI, yer, KAYDIRMA_ENI, boy > 4 ? boy : 4, KAYDIRMA);
    }
    kutu(0, (LISTE + 1) * SY, G, SY, DURUM_ZEMINI);
    yazi(HG / 2, (LISTE + 1) * SY, durum, YAZI, G - HG / 2);
    pencere_ciz(pencere, 0, 0, G, V, ekran);
}
void durum_kur()
{
    uint32_t n = 0;
    if (!adet) {
        ekle(durum, 0, sizeof durum, "boş dizin");
        return;
    }
    const DizinGirdisi& g = girdiler[secili];
    if (g.dizin) {
        n = ekle(durum, 0, sizeof durum, "dizin");
    } else {
        n = ekle(durum, sayi_ekle(durum, 0, sizeof durum, g.boy), sizeof durum, " bayt");
        if (g.salt_okunur) n = ekle(durum, n, sizeof durum, ", salt okunur");
    }
    n = ekle(durum, n, sizeof durum, " | ");
    n = sayi_ekle(durum, n, sizeof durum, secili + 1);
    n = ekle(durum, n, sizeof durum, "/");
    n = sayi_ekle(durum, n, sizeof durum, adet);
    if (tasti) ekle(durum, n, sizeof durum, "+");
}
void gorunur_yap()
{
    if (secili < ust) ust = secili;
    if (secili >= ust + LISTE) ust = secili + 1 - LISTE;
}
long yukle(const char* yeni)
{
    const uint64_t boy = uzunluk(yeni);
    DizinGirdisi g;
    long r = dizin_oku(yeni, boy, 0, &g);
    if (r < 0) return r;
    uint32_t n = 0;
    if (!(yeni[0] == '/' && !yeni[1])) {
        girdiler[0] = {};
        girdiler[0].dizin = 1;
        girdiler[0].ad[0] = girdiler[0].ad[1] = '.';
        n = 1;
    }
    const uint32_t ilk = n;
    tasti = false;
    for (uint64_t sira = 0; r == 1; r = dizin_oku(yeni, boy, ++sira, &g)) {
        if (n == GIRDI_AZAMI) {
            tasti = true;
            break;
        }
        uint32_t i = n++;
        for (; i > ilk && once(g, girdiler[i - 1]); i--) girdiler[i] = girdiler[i - 1];
        girdiler[i] = g;
    }
    if (r < 0) return r;
    if (yeni != yol) {
        uint32_t i = 0;
        for (; yeni[i]; i++) yol[i] = yeni[i];
        yol[i] = 0;
    }
    adet = n;
    secili = ust = 0;
    yaz("gezgin: ");
    yaz(yol);
    yaz(" ");
    yaz_sayi(adet - ilk);
    yaz(tasti ? "+ girdi\n" : " girdi\n");
    durum_kur();
    return 0;
}
void hata(const char* neden, long h)
{
    uint32_t n = ekle(durum, 0, sizeof durum, neden);
    n = ekle(durum, n, sizeof durum, ": ");
    ekle(durum, n, sizeof durum, hata_metni(h));
    yaz("gezgin: ");
    yaz(durum);
    yaz("\n");
}
void yukari()
{
    if (kokte()) return;
    char yeni[YOL_AZAMI];
    uint32_t son = 0, i = 0;
    for (; yol[i]; i++) {
        yeni[i] = yol[i];
        if (yol[i] == '/') son = i;
    }
    yeni[son ? son : 1] = 0;
    char eski[AD_AZAMI];
    const uint32_t bas = son + 1;
    for (i = 0; yol[bas + i] && i + 1 < AD_AZAMI; i++) eski[i] = yol[bas + i];
    eski[i] = 0;
    if (const long h = yukle(yeni)) {
        hata(yeni, h);
        return;
    }
    for (uint32_t k = 0; k < adet; k++)
        if (girdiler[k].dizin && ayni(girdiler[k].ad, eski)) {
            secili = k;
            break;
        }
    gorunur_yap();
    durum_kur();
}
void ac()
{
    if (!adet) return;
    const DizinGirdisi& g = girdiler[secili];
    if (!g.dizin) {
        yaz("gezgin: ");
        yaz(yol);
        if (!kokte()) yaz("/");
        yaz(g.ad);
        yaz(" ");
        yaz_sayi(g.boy);
        yaz(" bayt\n");
        return;
    }
    if (g.ad[0] == '.' && g.ad[1] == '.' && !g.ad[2]) {
        yukari();
        return;
    }
    char yeni[YOL_AZAMI];
    uint32_t n = ekle(yeni, 0, sizeof yeni, yol);
    if (!kokte()) n = ekle(yeni, n, sizeof yeni, "/");
    const uint32_t ad = n;
    n = ekle(yeni, n, sizeof yeni, g.ad);
    if (n - ad != uzunluk(g.ad)) {
        hata(g.ad, HATA_DEGER);
        return;
    }
    if (const long h = yukle(yeni)) hata(g.ad, h);
}
void sec(long yeni)
{
    if (!adet) return;
    secili = yeni < 0 ? 0 : yeni >= static_cast<long>(adet) ? adet - 1 : static_cast<uint32_t>(yeni);
    gorunur_yap();
    durum_kur();
}
bool tus(const PencereOlayi& o)
{
    switch (o.tus) {
    case TUS_YUKARI: sec(static_cast<long>(secili) - 1); return true;
    case TUS_ASAGI: sec(static_cast<long>(secili) + 1); return true;
    case TUS_SAYFA_YUKARI: sec(static_cast<long>(secili) - LISTE); return true;
    case TUS_SAYFA_ASAGI: sec(static_cast<long>(secili) + LISTE); return true;
    case TUS_BAS: sec(0); return true;
    case TUS_SON: sec(static_cast<long>(adet)); return true;
    default: break;
    }
    if (o.deger == '\n') ac();
    else if (o.deger == '\b') yukari();
    else if (o.deger == 0x1B) return false;
    return true;
}
void tik(const PencereOlayi& o)
{
    const uint32_t r = static_cast<uint32_t>(o.y) / SY;
    if (r < 1 || r > LISTE) return;
    const uint32_t i = ust + r - 1;
    if (i >= adet) return;
    if (o.deger & DUGME_SOL && i == secili) {
        ac();
        return;
    }
    secili = i;
    durum_kur();
}
void kaydir(int adim)
{
    const long en = adet > LISTE ? static_cast<long>(adet - LISTE) : 0;
    long yeni = static_cast<long>(ust) + 3l * adim;
    ust = static_cast<uint32_t>(yeni < 0 ? 0 : yeni > en ? en : yeni);
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc > 2) {
        yaz("kullanim: gezgin [dizin]\n");
        return 1;
    }
    const char* ilk = argc == 2 ? argv[1] : "/";
    if (uzunluk(ilk) >= YOL_AZAMI) {
        yaz("gezgin: yol cok uzun\n");
        return 1;
    }
    if (const long h = yukle(ilk)) {
        hata(ilk, h);
        return 1;
    }
    pencere = pencere_ac("gezgin", 6, G, V);
    if (pencere <= 0) {
        hata("pencere", pencere);
        return 1;
    }
    ciz();
    for (;;) {
        PencereOlayi o;
        const long r = pencere_olay(pencere, &o, PENCERE_BEKLE_AZAMI_MS);
        if (r == HATA_TANITICI) {
            yaz("gezgin: pencere kapatildi\n");
            return 0;
        }
        if (r < 0) {
            hata("olay", r);
            return 1;
        }
        if (!r) continue;
        if (o.tur == OLAY_TIK) tik(o);
        else if (o.tur == OLAY_TEKERLEK) kaydir(o.deger);
        else if (o.tur == OLAY_TUS && !tus(o)) {
            pencere_kapat(pencere);
            yaz("gezgin: cikildi\n");
            return 0;
        }
        ciz();
    }
}

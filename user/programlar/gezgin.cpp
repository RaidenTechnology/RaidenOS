#include "../rt/raiden.hpp"
#include "../rt/tuval_ham.hpp"

using namespace raiden;

namespace {

using tuval::YAZI_G;
using tuval::YAZI_Y;
constexpr uint32_t K = 2, HG = (YAZI_G + 1) * K, SY = (YAZI_Y + 2) * K;
constexpr uint32_t ILK_LISTE = 12, ILK_G = 480;
constexpr uint32_t GIRDI_AZAMI = 256, BOY_ENI = 7 * HG, KAYDIRMA_ENI = 4;
constexpr uint32_t ONIZLEME_AZAMI = 16384, ONALTI_SATIR = 8, ONALTI_YAZI = 5 + 3 * ONALTI_SATIR;
constexpr uint32_t ZEMIN = 0x12121E, ZEMIN_IKI = 0x17171F, SECILI = 0x961420, YOL_ZEMINI = 0x30161C, DURUM_ZEMINI = 0x1A0E16;
constexpr uint32_t YAZI = 0xF0E6E6, DIZIN = 0xFF6050, SONUK = 0x70707C, KAYDIRMA = 0x5A3040;
constexpr char ONALTI[] = "0123456789ABCDEF";

uint32_t G, V, LISTE, SATIR_HARF;
uint32_t* ekran;
DizinGirdisi girdiler[GIRDI_AZAMI + 1];
uint32_t adet, secili, ust;
bool tasti;
char yol[YOL_AZAMI] = "/";
char durum[96];
long pencere;

uint8_t icerik[ONIZLEME_AZAMI + 4];
uint32_t satir_bas[ONIZLEME_AZAMI + 1];
uint32_t icerik_boy, satir_adet, mantiksal, bakis;
uint64_t dosya_boy;
bool onizleme, ikili, kesik;
char baslik[YOL_AZAMI];
char rapor[YOL_AZAMI + 128];
char pano[YOL_AZAMI];
bool onay, adlandirma, klasor, kes, kes_dizin;
char yeni_ad[AD_AZAMI];
uint32_t yeni_n;
bool arama;
char suzgec[AD_AZAMI];
uint32_t suzgec_n;
uint32_t rapor_n;

tuval::Tuval tv{nullptr, 0, 0, K};
using tuval::utf8;
using tuval::harf_sayisi;
void kutu(uint32_t x, uint32_t y, uint32_t g, uint32_t v, uint32_t rgb) { tuval::kutu(tv, x, y, g, v, rgb); }
void harf(uint32_t x, uint32_t y, uint32_t kod, uint32_t rgb) { tuval::harf(tv, x, y, kod, rgb); }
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
void r_ekle(const char* s) { rapor_n = ekle(rapor, rapor_n, sizeof rapor, s); }
void r_sayi(uint64_t d) { rapor_n = sayi_ekle(rapor, rapor_n, sizeof rapor, d); }
void r_bitir()
{
    r_ekle("\n");
    yaz(rapor);
    rapor_n = 0;
}
bool kokte() { return yol[0] == '/' && !yol[1]; }
uint32_t birlestir(char* h, const char* ad)
{
    uint32_t n = ekle(h, 0, YOL_AZAMI, yol);
    if (!kokte()) n = ekle(h, n, YOL_AZAMI, "/");
    const uint32_t bas = n;
    n = ekle(h, n, YOL_AZAMI, ad);
    return n - bas == uzunluk(ad) ? n : 0;
}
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
uint32_t katla(uint32_t k)
{
    if (k >= 'A' && k <= 'Z') k += 32;
    switch (k) {
    case u'ı': case u'İ': return 'i';
    case u'ç': case u'Ç': return 'c';
    case u'ğ': case u'Ğ': return 'g';
    case u'ö': case u'Ö': return 'o';
    case u'ş': case u'Ş': return 's';
    case u'ü': case u'Ü': return 'u';
    default: return k;
    }
}
bool eslesir(const char* ad)
{
    if (!suzgec_n) return true;
    for (const char* bas = ad; *bas; utf8(bas)) {
        const char *a = bas, *s = suzgec;
        bool tamam = true;
        while (*s)
            if (katla(utf8(a)) != katla(utf8(s))) {
                tamam = false;
                break;
            }
        if (tamam) return true;
    }
    return false;
}
uint32_t ilk_girdi() { return kokte() ? 0 : 1; }

void liste_ciz()
{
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
}
void metin_ciz(uint32_t y, uint32_t i)
{
    const char* p = reinterpret_cast<const char*>(icerik + satir_bas[i]);
    const char* son = reinterpret_cast<const char*>(icerik + (i + 1 < satir_adet ? satir_bas[i + 1] : icerik_boy));
    for (uint32_t x = HG / 2; p < son && *p != '\n'; x += HG) {
        const uint32_t kod = utf8(p);
        if (kod > ' ') harf(x, y, kod, YAZI);
    }
}
void onalti_ciz(uint32_t y, uint32_t i)
{
    const uint32_t bas = i * ONALTI_SATIR;
    uint32_t x = HG / 2;
    for (int k = 12; k >= 0; k -= 4, x += HG) harf(x, y, ONALTI[bas >> k & 15], DIZIN);
    for (uint32_t j = 0; j < ONALTI_SATIR && bas + j < icerik_boy; j++) {
        const uint8_t c = icerik[bas + j];
        x = HG / 2 + (5 + 3 * j) * HG;
        harf(x, y, ONALTI[c >> 4], YAZI);
        harf(x + HG, y, ONALTI[c & 15], YAZI);
        harf(HG / 2 + (ONALTI_YAZI + j) * HG, y, c >= 0x20 && c < 0x7F ? c : '.', SONUK);
    }
}
void onizleme_ciz()
{
    for (uint32_t r = 0; r < LISTE; r++) {
        const uint32_t i = bakis + r, y = (r + 1) * SY;
        kutu(0, y, G, SY, ZEMIN);
        if (i >= satir_adet) continue;
        if (ikili) onalti_ciz(y, i);
        else metin_ciz(y, i);
    }
}
void ciz()
{
    kutu(0, 0, G, SY, YOL_ZEMINI);
    const char* b = onizleme ? baslik : yol;
    const uint32_t n = harf_sayisi(b), sigan = (G - 2 * HG) / HG;
    for (uint32_t i = 0; n > sigan && i < n - sigan + 1; i++) utf8(b);
    if (n > sigan) harf(HG / 2, 0, '<', SONUK);
    yazi(HG / 2 + (n > sigan ? HG : 0), 0, b, YAZI, G - HG / 2);
    if (onizleme) onizleme_ciz();
    else liste_ciz();
    const uint32_t toplam = onizleme ? satir_adet : adet, bas = onizleme ? bakis : ust;
    kutu(G - KAYDIRMA_ENI, SY, KAYDIRMA_ENI, LISTE * SY, ZEMIN);
    if (toplam > LISTE) {
        const uint32_t boy = LISTE * SY * LISTE / toplam, yer = SY + LISTE * SY * bas / toplam;
        kutu(G - KAYDIRMA_ENI, yer, KAYDIRMA_ENI, boy > 4 ? boy : 4, KAYDIRMA);
    }
    kutu(0, (LISTE + 1) * SY, G, SY, DURUM_ZEMINI);
    yazi(HG / 2, (LISTE + 1) * SY, durum, YAZI, G - HG / 2);
    pencere_ciz(pencere, 0, 0, G, V, ekran);
}

void durum_kur()
{
    uint32_t n = 0;
    if (onizleme) {
        if (ikili) n = ekle(durum, sayi_ekle(durum, ekle(durum, 0, sizeof durum, "ikili, "), sizeof durum, dosya_boy), sizeof durum, " bayt");
        else n = ekle(durum, sayi_ekle(durum, ekle(durum, 0, sizeof durum, "metin, "), sizeof durum, mantiksal), sizeof durum, " satır");
        if (satir_adet) {
            const uint32_t son = bakis + LISTE < satir_adet ? bakis + LISTE : satir_adet;
            n = sayi_ekle(durum, ekle(durum, n, sizeof durum, " | "), sizeof durum, bakis + 1);
            n = sayi_ekle(durum, ekle(durum, n, sizeof durum, "-"), sizeof durum, son);
            n = sayi_ekle(durum, ekle(durum, n, sizeof durum, "/"), sizeof durum, satir_adet);
        }
        if (kesik) ekle(durum, n, sizeof durum, " | ilk 16 KB");
        return;
    }
    if (arama) {
        n = ekle(durum, ekle(durum, ekle(durum, 0, sizeof durum, "ara: "), sizeof durum, suzgec), sizeof durum, "_ | ");
        ekle(durum, sayi_ekle(durum, n, sizeof durum, adet - (adet ? ilk_girdi() : 0)), sizeof durum, " eşleşme");
        return;
    }
    if (!adet) {
        ekle(durum, 0, sizeof durum, suzgec_n ? "eşleşme yok" : "boş dizin");
        return;
    }
    const DizinGirdisi& g = girdiler[secili];
    if (adlandirma) {
        ekle(durum, ekle(durum, ekle(durum, 0, sizeof durum, klasor ? "klasör adı: " : "yeni ad: "), sizeof durum, yeni_ad), sizeof durum, "_");
        return;
    }
    if (onay) {
        ekle(durum, ekle(durum, ekle(durum, 0, sizeof durum, "silinsin mi: "), sizeof durum, g.ad), sizeof durum, " (e/h)");
        return;
    }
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
    if (tasti) n = ekle(durum, n, sizeof durum, "+");
    if (suzgec_n) ekle(durum, ekle(durum, n, sizeof durum, " | süzgeç: "), sizeof durum, suzgec);
}
void gorunur_yap()
{
    if (secili < ust) ust = secili;
    if (secili >= ust + LISTE) ust = secili + 1 - LISTE;
}
bool boyut_kur(uint32_t g, uint32_t v)
{
    if (g < BOY_ENI + 8 * HG || v < 3 * SY) return false;
    const uint64_t gereken = (static_cast<uint64_t>(g) * v * sizeof(uint32_t) + 4095) & ~4095ull;
    const uint64_t var = static_cast<uint64_t>(obek_buyut(0)) - OBEK_TABAN;
    for (uint64_t eksik = gereken > var ? gereken - var : 0; eksik;) {
        const uint64_t parca = eksik < OBEK_PARCA_AZAMI ? eksik : OBEK_PARCA_AZAMI;
        if (obek_buyut(parca) < 0) return false;
        eksik -= parca;
    }
    ekran = reinterpret_cast<uint32_t*>(OBEK_TABAN);
    G = g;
    V = v;
    LISTE = v / SY - 2;
    SATIR_HARF = (g - KAYDIRMA_ENI - HG) / HG;
    tv = {ekran, G, V, K};
    return true;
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
    const bool yeni_dizin = yeni != yol;
    tasti = false;
    for (uint64_t sira = 0; r == 1; r = dizin_oku(yeni, boy, ++sira, &g)) {
        if (!yeni_dizin && !eslesir(g.ad)) continue;
        if (n == GIRDI_AZAMI) {
            tasti = true;
            break;
        }
        uint32_t i = n++;
        for (; i > ilk && once(g, girdiler[i - 1]); i--) girdiler[i] = girdiler[i - 1];
        girdiler[i] = g;
    }
    if (r < 0) return r;
    if (yeni_dizin) {
        uint32_t i = 0;
        for (; yeni[i]; i++) yol[i] = yeni[i];
        yol[i] = 0;
        suzgec[suzgec_n = 0] = 0;
        arama = false;
    }
    adet = n;
    secili = ust = 0;
    r_ekle("gezgin: ");
    r_ekle(yol);
    r_ekle(" ");
    r_sayi(adet - ilk);
    r_ekle(tasti ? "+ girdi" : " girdi");
    if (suzgec_n) {
        r_ekle(", suzgec ");
        r_ekle(suzgec);
    }
    r_bitir();
    durum_kur();
    return 0;
}
void hata(const char* neden, long h)
{
    uint32_t n = ekle(durum, 0, sizeof durum, neden);
    n = ekle(durum, n, sizeof durum, ": ");
    ekle(durum, n, sizeof durum, hata_metni(h));
    r_ekle("gezgin: ");
    r_ekle(durum);
    r_bitir();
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

bool metin_mi()
{
    for (uint32_t i = 0; i < icerik_boy;) {
        const uint8_t c = icerik[i];
        if (c < 0x80) {
            if ((c < 0x20 && c != '\t' && c != '\n' && c != '\r') || c == 0x7F) return false;
            i++;
            continue;
        }
        const uint32_t n = c >= 0xC2 && c < 0xE0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        if (!n) return false;
        if (i + n > icerik_boy) {
            if (!kesik) return false;
            icerik_boy = i;
            return true;
        }
        for (uint32_t k = 1; k < n; k++)
            if ((icerik[i + k] & 0xC0) != 0x80) return false;
        i += n;
    }
    return true;
}
void satirla()
{
    satir_adet = mantiksal = 0;
    if (ikili) {
        satir_adet = (icerik_boy + ONALTI_SATIR - 1) / ONALTI_SATIR;
        return;
    }
    for (uint32_t i = 0; i < icerik_boy;) {
        satir_bas[satir_adet++] = i;
        const char* p = reinterpret_cast<const char*>(icerik + i);
        for (uint32_t n = 0; i < icerik_boy && icerik[i] != '\n' && n < SATIR_HARF; n++) {
            utf8(p);
            i = static_cast<uint32_t>(reinterpret_cast<const uint8_t*>(p) - icerik);
        }
        if (i < icerik_boy && icerik[i] == '\n') {
            i++;
            mantiksal++;
        }
    }
    if (icerik_boy && icerik[icerik_boy - 1] != '\n') mantiksal++;
}
void onizle()
{
    const DizinGirdisi& g = girdiler[secili];
    char tam[YOL_AZAMI];
    const uint32_t n = birlestir(tam, g.ad);
    if (!n) {
        hata(g.ad, HATA_DEGER);
        return;
    }
    const long t = dosya_ac(tam, n, KIP_OKU);
    if (t < 0) {
        hata(g.ad, t);
        return;
    }
    uint32_t okunan = 0;
    long r = 1;
    while (okunan < ONIZLEME_AZAMI) {
        const uint32_t kac = ONIZLEME_AZAMI - okunan < GIRIS_CIKIS_AZAMI ? ONIZLEME_AZAMI - okunan : static_cast<uint32_t>(GIRIS_CIKIS_AZAMI);
        if ((r = dosya_oku(t, icerik + okunan, kac)) <= 0) break;
        okunan += static_cast<uint32_t>(r);
    }
    dosya_kapat(t);
    if (r < 0) {
        hata(g.ad, r);
        return;
    }
    icerik_boy = okunan;
    dosya_boy = g.boy;
    kesik = g.boy > okunan;
    ikili = !metin_mi();
    satirla();
    ekle(baslik, 0, sizeof baslik, tam);
    onizleme = true;
    bakis = 0;
    r_ekle("gezgin: ");
    r_ekle(baslik);
    r_ekle(" ");
    r_sayi(g.boy);
    r_ekle(" bayt, ");
    if (ikili) {
        r_ekle("ikili");
    } else {
        r_ekle("metin ");
        r_sayi(mantiksal);
        r_ekle(" satir");
    }
    if (kesik) {
        r_ekle(", ilk ");
        r_sayi(icerik_boy);
        r_ekle(" bayt");
    }
    r_bitir();
    durum_kur();
}
void kapa()
{
    onizleme = false;
    durum_kur();
}
void bak(long yeni)
{
    const long en = satir_adet > LISTE ? static_cast<long>(satir_adet - LISTE) : 0;
    bakis = static_cast<uint32_t>(yeni < 0 ? 0 : yeni > en ? en : yeni);
    durum_kur();
}

void sec(long yeni)
{
    if (!adet) return;
    secili = yeni < 0 ? 0 : yeni >= static_cast<long>(adet) ? adet - 1 : static_cast<uint32_t>(yeni);
    gorunur_yap();
    durum_kur();
}
bool ust_mu(const DizinGirdisi& g) { return g.ad[0] == '.' && g.ad[1] == '.' && !g.ad[2]; }
void ada_git(const char* ad)
{
    for (uint32_t k = 0; k < adet; k++)
        if (ayni(girdiler[k].ad, ad)) {
            secili = k;
            break;
        }
    gorunur_yap();
    durum_kur();
}
void panoya_al(bool kesme)
{
    if (!adet) return;
    const DizinGirdisi& g = girdiler[secili];
    if (kesme && ust_mu(g)) return;
    if (g.dizin && !kesme) {
        hata(g.ad, HATA_DIZIN);
        return;
    }
    kes = false;
    if (!birlestir(pano, g.ad)) {
        pano[0] = 0;
        hata(g.ad, HATA_DEGER);
        return;
    }
    kes = kesme;
    kes_dizin = g.dizin;
    r_ekle(kesme ? "gezgin: kesildi " : "gezgin: panoda ");
    r_ekle(pano);
    r_bitir();
    ekle(durum, ekle(durum, 0, sizeof durum, kesme ? "kesildi: " : "panoda: "), sizeof durum, g.ad);
}
long kopya(const char* hedef, uint32_t n, uint64_t& toplam)
{
    const long k = dosya_ac(pano, uzunluk(pano), KIP_OKU);
    if (k < 0) return k;
    const long h = dosya_ac(hedef, n, KIP_YAZ);
    if (h < 0) {
        dosya_kapat(k);
        return h;
    }
    long r;
    while ((r = dosya_oku(k, icerik, GIRIS_CIKIS_AZAMI)) > 0) {
        const long y = dosya_yaz(h, icerik, static_cast<uint64_t>(r));
        if (y != r) {
            r = y < 0 ? y : HATA_YER;
            break;
        }
        toplam += static_cast<uint64_t>(r);
    }
    dosya_kapat(k);
    dosya_kapat(h);
    if (r < 0) dosya_sil(hedef, n);
    return r < 0 ? r : 0;
}
void yapistir()
{
    if (!pano[0]) {
        ekle(durum, 0, sizeof durum, "pano boş");
        r_ekle("gezgin: pano bos");
        r_bitir();
        return;
    }
    const char* ad = pano;
    for (const char* p = pano; *p; p++)
        if (*p == '/') ad = p + 1;
    char hedef[YOL_AZAMI];
    const uint32_t n = birlestir(hedef, ad);
    if (!n) {
        hata(ad, HATA_DEGER);
        return;
    }
    DizinGirdisi g;
    if (dosya_bilgi(hedef, n, &g) == 0) {
        hata(ad, HATA_VAR);
        return;
    }
    uint64_t toplam = 0;
    long r = kes ? dosya_tasi(pano, uzunluk(pano), hedef, n) : HATA_AYGIT;
    const bool dogrudan = kes && !r;
    if (r == HATA_AYGIT && !(kes && kes_dizin)) {
        r = kopya(hedef, n, toplam);
        if (!r && kes && (r = dosya_sil(pano, uzunluk(pano))) != 0) dosya_sil(hedef, n);
    }
    if (r) {
        hata(ad, r);
        return;
    }
    r_ekle(kes ? "gezgin: tasindi " : "gezgin: kopyalandi ");
    r_ekle(pano);
    r_ekle(" -> ");
    r_ekle(hedef);
    if (!dogrudan) {
        r_ekle(" ");
        r_sayi(toplam);
        r_ekle(" bayt");
    }
    r_bitir();
    char ad_kopya[AD_AZAMI];
    ekle(ad_kopya, 0, sizeof ad_kopya, ad);
    if (kes) {
        pano[0] = 0;
        kes = false;
    }
    if (const long e = yukle(yol)) {
        hata(yol, e);
        return;
    }
    ada_git(ad_kopya);
}
void sil_sor()
{
    if (!adet || ust_mu(girdiler[secili])) return;
    onay = true;
    durum_kur();
}
void sil_onayla(bool evet)
{
    onay = false;
    if (!evet) {
        r_ekle("gezgin: silme iptal");
        r_bitir();
        durum_kur();
        return;
    }
    const DizinGirdisi& g = girdiler[secili];
    char tam[YOL_AZAMI];
    const uint32_t n = birlestir(tam, g.ad);
    if (!n) {
        hata(g.ad, HATA_DEGER);
        return;
    }
    if (const long h = dosya_sil(tam, n)) {
        hata(g.ad, h);
        return;
    }
    r_ekle("gezgin: silindi ");
    r_ekle(tam);
    r_bitir();
    const uint32_t eski = secili;
    if (const long e = yukle(yol)) {
        hata(yol, e);
        return;
    }
    sec(eski);
}
void adlandir_basla()
{
    if (!adet || ust_mu(girdiler[secili])) return;
    yeni_n = ekle(yeni_ad, 0, sizeof yeni_ad, girdiler[secili].ad);
    adlandirma = true;
    durum_kur();
}
void adlandir_bitir()
{
    adlandirma = false;
    const DizinGirdisi& g = girdiler[secili];
    char tam[YOL_AZAMI], neden[2 * AD_AZAMI + 4];
    ekle(neden, ekle(neden, ekle(neden, 0, sizeof neden, g.ad), sizeof neden, " -> "), sizeof neden, yeni_ad);
    const uint32_t n = birlestir(tam, g.ad);
    if (!n) {
        hata(neden, HATA_DEGER);
        return;
    }
    if (const long h = dosya_adlandir(tam, n, yeni_ad, yeni_n)) {
        hata(neden, h);
        return;
    }
    r_ekle("gezgin: adlandirildi ");
    r_ekle(tam);
    r_ekle(" -> ");
    r_ekle(yeni_ad);
    r_bitir();
    if (const long e = yukle(yol)) {
        hata(yol, e);
        return;
    }
    ada_git(yeni_ad);
}
bool var_mi(const char* ad)
{
    for (uint32_t k = 0; k < adet; k++)
        if (ayni(girdiler[k].ad, ad)) return true;
    return false;
}
void klasor_basla()
{
    constexpr char ON[] = "Yeni klasör";
    yeni_n = ekle(yeni_ad, 0, sizeof yeni_ad, ON);
    for (uint32_t s = 2; var_mi(yeni_ad); s++) yeni_n = sayi_ekle(yeni_ad, ekle(yeni_ad, ekle(yeni_ad, 0, sizeof yeni_ad, ON), sizeof yeni_ad, " "), sizeof yeni_ad, s);
    adlandirma = klasor = true;
    durum_kur();
}
void klasor_bitir()
{
    adlandirma = klasor = false;
    char tam[YOL_AZAMI];
    const uint32_t n = yeni_n ? birlestir(tam, yeni_ad) : 0;
    if (!n) {
        hata(yeni_n ? yeni_ad : "bos ad", HATA_DEGER);
        return;
    }
    if (const long h = dizin_olustur(tam, n)) {
        hata(yeni_ad, h);
        return;
    }
    r_ekle("gezgin: klasor olusturuldu ");
    r_ekle(tam);
    r_bitir();
    if (const long e = yukle(yol)) {
        hata(yol, e);
        return;
    }
    ada_git(yeni_ad);
}
bool harf_duzenle(char* h, uint32_t& n, uint32_t k)
{
    if (k == '\b') {
        if (!n) return false;
        while (n && (static_cast<uint8_t>(h[n - 1]) & 0xC0) == 0x80) n--;
        if (n) n--;
        h[n] = 0;
        return true;
    }
    if (k < 0x20 || k == 0x7F || k == '/' || k >= 0x10000) return false;
    char b[3];
    const uint32_t u = k < 0x80 ? 1 : k < 0x800 ? 2 : 3;
    if (u == 1) b[0] = static_cast<char>(k);
    else if (u == 2) {
        b[0] = static_cast<char>(0xC0 | k >> 6);
        b[1] = static_cast<char>(0x80 | (k & 0x3F));
    } else {
        b[0] = static_cast<char>(0xE0 | k >> 12);
        b[1] = static_cast<char>(0x80 | (k >> 6 & 0x3F));
        b[2] = static_cast<char>(0x80 | (k & 0x3F));
    }
    if (n + u >= AD_AZAMI) return false;
    for (uint32_t i = 0; i < u; i++) h[n++] = b[i];
    h[n] = 0;
    return true;
}
void adlandir_tusu(const PencereOlayi& o)
{
    const uint32_t k = static_cast<uint32_t>(o.deger);
    if (k == '\n') {
        if (klasor) klasor_bitir();
        else adlandir_bitir();
        return;
    }
    if (k == 0x1B) {
        r_ekle(klasor ? "gezgin: klasor iptal" : "gezgin: adlandirma iptal");
        adlandirma = klasor = false;
        r_bitir();
        durum_kur();
        return;
    }
    harf_duzenle(yeni_ad, yeni_n, k);
    durum_kur();
}
void suzgec_uygula()
{
    if (const long e = yukle(yol)) {
        hata(yol, e);
        return;
    }
    if (adet > ilk_girdi()) secili = ilk_girdi();
    gorunur_yap();
    durum_kur();
}
void suzgec_kaldir()
{
    char ad[AD_AZAMI];
    ekle(ad, 0, sizeof ad, adet ? girdiler[secili].ad : "");
    arama = false;
    suzgec[suzgec_n = 0] = 0;
    if (const long e = yukle(yol)) {
        hata(yol, e);
        return;
    }
    ada_git(ad);
}
void arama_tusu(const PencereOlayi& o)
{
    const uint32_t k = static_cast<uint32_t>(o.deger);
    if (o.tus == TUS_YUKARI || o.tus == TUS_ASAGI) {
        sec(static_cast<long>(secili) + (o.tus == TUS_YUKARI ? -1 : 1));
        return;
    }
    if (k == 0x1B) {
        suzgec_kaldir();
        return;
    }
    if (k == '\n' || (k == '\b' && !suzgec_n)) {
        arama = false;
        if (!suzgec_n) suzgec_kaldir();
        else durum_kur();
        return;
    }
    if (harf_duzenle(suzgec, suzgec_n, k)) suzgec_uygula();
}
void ac()
{
    if (!adet) return;
    const DizinGirdisi& g = girdiler[secili];
    if (!g.dizin) {
        char tam[YOL_AZAMI];
        const uint32_t n = birlestir(tam, g.ad);
        const long k = n ? belge_ac(tam, n) : HATA_DEGER;
        if (k == HATA_DEGER) onizle();
        else if (k < 0) hata(g.ad, k);
        else {
            const bool program = ayni(yol, "/prog");
            r_ekle(program ? "gezgin: calistirildi " : "gezgin: raidenide ile acildi ");
            r_ekle(tam);
            r_ekle(" (surec ");
            r_sayi(static_cast<uint64_t>(k));
            r_ekle(")");
            r_bitir();
            ekle(durum, ekle(durum, 0, sizeof durum, program ? "çalıştırıldı: " : "RaidenIDE'de açıldı: "), sizeof durum, g.ad);
        }
        return;
    }
    if (ust_mu(g)) {
        yukari();
        return;
    }
    char yeni[YOL_AZAMI];
    if (!birlestir(yeni, g.ad)) {
        hata(g.ad, HATA_DEGER);
        return;
    }
    if (const long h = yukle(yeni)) hata(g.ad, h);
}
bool onizleme_tusu(const PencereOlayi& o)
{
    switch (o.tus) {
    case TUS_YUKARI: bak(static_cast<long>(bakis) - 1); return true;
    case TUS_ASAGI: bak(static_cast<long>(bakis) + 1); return true;
    case TUS_SAYFA_YUKARI: bak(static_cast<long>(bakis) - LISTE); return true;
    case TUS_SAYFA_ASAGI: bak(static_cast<long>(bakis) + LISTE); return true;
    case TUS_BAS: bak(0); return true;
    case TUS_SON: bak(static_cast<long>(satir_adet)); return true;
    default: break;
    }
    if (o.deger == '\n' || o.deger == '\b' || o.deger == 0x1B || o.deger == ' ') kapa();
    return true;
}
bool tus(const PencereOlayi& o)
{
    if (onizleme) return onizleme_tusu(o);
    if (onay) {
        sil_onayla((o.deger | 0x20) == 'e');
        return true;
    }
    if (adlandirma) {
        adlandir_tusu(o);
        return true;
    }
    if (arama) {
        arama_tusu(o);
        return true;
    }
    switch (o.tus) {
    case TUS_YUKARI: sec(static_cast<long>(secili) - 1); return true;
    case TUS_ASAGI: sec(static_cast<long>(secili) + 1); return true;
    case TUS_SAYFA_YUKARI: sec(static_cast<long>(secili) - LISTE); return true;
    case TUS_SAYFA_ASAGI: sec(static_cast<long>(secili) + LISTE); return true;
    case TUS_BAS: sec(0); return true;
    case TUS_SON: sec(static_cast<long>(adet)); return true;
    case TUS_SIL: sil_sor(); return true;
    default: break;
    }
    if ((o.deger | 0x20) == 'c') panoya_al(false);
    else if ((o.deger | 0x20) == 'x') panoya_al(true);
    else if ((o.deger | 0x20) == 'v') yapistir();
    else if ((o.deger | 0x20) == 'r') adlandir_basla();
    else if ((o.deger | 0x20) == 'n') klasor_basla();
    else if (o.deger == '/') {
        arama = true;
        durum_kur();
    } else if (o.deger == ' ' && adet && !girdiler[secili].dizin) onizle();
    else if (o.deger == '\n') ac();
    else if (o.deger == '\b') yukari();
    else if (o.deger == 0x1B && suzgec_n) suzgec_kaldir();
    else if (o.deger == 0x1B) return false;
    return true;
}
void tik(const PencereOlayi& o)
{
    if (onizleme) return;
    if (onay) {
        sil_onayla(false);
        return;
    }
    if (adlandirma) return;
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
    if (onizleme) {
        bak(static_cast<long>(bakis) + 3l * adim);
        return;
    }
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
    if (!boyut_kur(ILK_G, (ILK_LISTE + 2) * SY)) {
        yaz("gezgin: bellek yok\n");
        return 1;
    }
    pencere = pencere_ac("gezgin", 6 | PENCERE_BOYUTLANIR, G, V);
    if (pencere <= 0) {
        hata("pencere", pencere);
        return 1;
    }
    ciz();
    for (uint32_t biriken = 0;;) {
        PencereOlayi o;
        const long r = pencere_olay(pencere, &o, biriken ? 0 : PENCERE_BEKLE_AZAMI_MS);
        if (r == HATA_TANITICI) {
            yaz("gezgin: pencere kapatildi\n");
            return 0;
        }
        if (r < 0) {
            hata("olay", r);
            return 1;
        }
        if (!r) {
            if (biriken) ciz();
            biriken = 0;
            continue;
        }
        if (o.tur == OLAY_BOYUT) {
            if (o.x > 0 && o.y > 0 && boyut_kur(static_cast<uint32_t>(o.x), static_cast<uint32_t>(o.y))) {
                if (onizleme) {
                    satirla();
                    bak(bakis);
                } else {
                    kaydir(0);
                    gorunur_yap();
                }
            }
        } else if (o.tur == OLAY_TIK) tik(o);
        else if (o.tur == OLAY_TEKERLEK) kaydir(o.deger);
        else if (o.tur == OLAY_TUS && !tus(o)) {
            pencere_kapat(pencere);
            yaz("gezgin: cikildi\n");
            return 0;
        }
        if (++biriken >= PENCERE_OLAY_AZAMI) {
            ciz();
            biriken = 0;
        }
    }
}

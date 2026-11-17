#pragma once
#include "aktarim_ham.hpp"

namespace cihaz {

constexpr uint32_t METIN_AZAMI = 40;
constexpr uint32_t YOK = 0xFFFFFFFF;

enum Tur : uint8_t { TUR_YOK, TUR_TELEFON, TUR_TABLET, TUR_BILGISAYAR };

struct Bilgi {
    bool var;
    uint8_t tur;
    char sistem[METIN_AZAMI + 1];
    char tarayici[METIN_AZAMI + 1];
    char dil[METIN_AZAMI + 1];
    char saat[METIN_AZAMI + 1];
    uint32_t en, boy, oran, dokunma, cekirdek, bellek, pil, sarj;
};

enum Alan : uint8_t { A_TUR, A_SISTEM, A_TARAYICI, A_DIL, A_SAAT, A_EN, A_BOY, A_ORAN, A_DOKUNMA, A_CEKIRDEK, A_BELLEK, A_PIL, A_SARJ, ALAN_SAYISI };

constexpr const char* ALANLAR[ALAN_SAYISI] = {"tur", "sistem", "tarayici", "dil", "saat", "en", "boy", "oran", "dokunma", "cekirdek", "bellek", "pil", "sarj"};
constexpr uint32_t GEREKLI = (1u << A_CEKIRDEK) - 1;

namespace cihaz_ic {

inline bool karakter(char c, const char* ek)
{
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    for (; *ek; ek++)
        if (c == *ek) return true;
    return false;
}

inline bool metin_al(const char* d, int32_t n, char* h, const char* ek)
{
    if (n < 2 || n > static_cast<int32_t>(METIN_AZAMI) || d[0] == ' ' || d[n - 1] == ' ') return false;
    for (int32_t i = 0; i < n; i++) {
        if (!karakter(d[i], ek)) return false;
        if (d[i] == ' ' && d[i + 1] == ' ') return false;
        h[i] = d[i];
    }
    h[n] = 0;
    return true;
}

inline bool sayi_al(const char* d, int32_t n, uint32_t enaz, uint32_t enfazla, uint32_t& h)
{
    if (n < 1 || n > 7 || (n > 1 && d[0] == '0')) return false;
    uint32_t v = 0;
    for (int32_t i = 0; i < n; i++) {
        if (d[i] < '0' || d[i] > '9') return false;
        v = v * 10 + static_cast<uint32_t>(d[i] - '0');
    }
    if (v < enaz || v > enfazla) return false;
    h = v;
    return true;
}

inline bool ayni_n(const char* a, const char* b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        if (a[i] != b[i] || !a[i]) return false;
    return !a[n];
}

inline uint8_t tur_al(const char* d, int32_t n)
{
    const uint32_t k = static_cast<uint32_t>(n);
    if (ayni_n("telefon", d, k)) return TUR_TELEFON;
    if (ayni_n("tablet", d, k)) return TUR_TABLET;
    if (ayni_n("bilgisayar", d, k)) return TUR_BILGISAYAR;
    return TUR_YOK;
}

}

inline bool coz(const char* g, uint32_t n, Bilgi& b)
{
    using namespace cihaz_ic;
    Bilgi t{};
    t.cekirdek = t.bellek = t.pil = t.sarj = YOK;
    uint32_t gorulen = 0;
    char d[METIN_AZAMI + 2];
    for (uint32_t i = 0; i <= n; i++) {
        const uint32_t bas = i;
        while (i < n && g[i] != '&') i++;
        uint32_t esit = bas;
        while (esit < i && g[esit] != '=') esit++;
        if (esit == i) return false;
        const int32_t k = aktarim::yuzde_coz(g + esit + 1, i - esit - 1, d, sizeof d);
        if (k <= 0) return false;
        uint32_t a = 0;
        while (a < ALAN_SAYISI && !ayni_n(ALANLAR[a], g + bas, esit - bas)) a++;
        if (a == ALAN_SAYISI || (gorulen >> a & 1)) return false;
        gorulen |= 1u << a;
        bool iyi = false;
        switch (a) {
        case A_TUR: iyi = (t.tur = tur_al(d, k)) != TUR_YOK; break;
        case A_SISTEM: iyi = metin_al(d, k, t.sistem, " ._()-"); break;
        case A_TARAYICI: iyi = metin_al(d, k, t.tarayici, " ._()-"); break;
        case A_DIL: iyi = metin_al(d, k, t.dil, "-"); break;
        case A_SAAT: iyi = metin_al(d, k, t.saat, "_/+-"); break;
        case A_EN: iyi = sayi_al(d, k, 1, 16384, t.en); break;
        case A_BOY: iyi = sayi_al(d, k, 1, 16384, t.boy); break;
        case A_ORAN: iyi = sayi_al(d, k, 25, 1000, t.oran); break;
        case A_DOKUNMA: iyi = sayi_al(d, k, 0, 256, t.dokunma); break;
        case A_CEKIRDEK: iyi = sayi_al(d, k, 1, 1024, t.cekirdek); break;
        case A_BELLEK: iyi = sayi_al(d, k, 128, 1048576, t.bellek); break;
        case A_PIL: iyi = sayi_al(d, k, 0, 100, t.pil); break;
        case A_SARJ: iyi = sayi_al(d, k, 0, 1, t.sarj); break;
        }
        if (!iyi) return false;
    }
    if ((gorulen & GEREKLI) != GEREKLI) return false;
    if ((gorulen >> A_PIL & 1) != (gorulen >> A_SARJ & 1)) return false;
    t.var = true;
    b = t;
    return true;
}

inline const char* tur_adi(uint8_t t)
{
    switch (t) {
    case TUR_TELEFON: return "telefon";
    case TUR_TABLET: return "tablet";
    case TUR_BILGISAYAR: return "bilgisayar";
    }
    return "?";
}

inline void ozet_yaz(http::Yazici& y, const Bilgi& b)
{
    y.ekle(tur_adi(b.tur));
    y.ekle(", ");
    y.ekle(b.sistem);
    y.ekle(", ");
    y.ekle(b.tarayici);
}

inline void oran_yaz(http::Yazici& y, uint32_t o)
{
    y.sayi(o / 100);
    if (o % 100) {
        y.ekle(",");
        if (o % 100 < 10) y.ekle("0");
        y.sayi(o % 10 ? o % 100 : o % 100 / 10);
    }
}

inline void bellek_yaz(http::Yazici& y, uint32_t mb)
{
    const bool gb = mb >= 1024 && mb % 1024 == 0;
    y.sayi(gb ? mb / 1024 : mb);
    y.ekle(gb ? " GB" : " MB");
}

inline void satir_yaz(http::Yazici& y, const Bilgi& b)
{
    ozet_yaz(y, b);
    y.ekle(", ");
    y.ekle(b.dil);
    y.ekle(", ");
    y.sayi(b.en);
    y.ekle("x");
    y.sayi(b.boy);
    y.ekle(" @");
    oran_yaz(y, b.oran);
    y.ekle(", dokunma ");
    y.sayi(b.dokunma);
    if (b.cekirdek != YOK) {
        y.ekle(", ");
        y.sayi(b.cekirdek);
        y.ekle(" cekirdek");
    }
    if (b.bellek != YOK) {
        y.ekle(", ");
        bellek_yaz(y, b.bellek);
    }
    if (b.pil != YOK) {
        y.ekle(", pil %");
        y.sayi(b.pil);
        y.ekle(b.sarj ? " sarjda" : " pilde");
    }
    y.ekle(", ");
    y.ekle(b.saat);
}

}

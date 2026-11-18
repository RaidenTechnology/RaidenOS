#pragma once
#include "http_ham.hpp"

namespace ozellik {

enum Ad : uint8_t { O_FENER, O_SESSIZ, O_RAHATSIZ, OZELLIK_SAYISI };
constexpr const char* ADLAR[OZELLIK_SAYISI] = {"fener", "sessiz", "rahatsiz"};

enum Deger : uint8_t { D_BILINMIYOR, D_KAPALI, D_ACIK, D_YOK };

enum Sonuc : uint8_t { S_YOK, S_TAMAM, S_OLMADI, S_REDDETTI, S_ESKI };

enum Istem : uint8_t { I_TAMAM, I_YERINE, I_BAGLI_DEGIL, I_DESTEK_YOK, I_ZATEN };

enum Satir : uint8_t { K_BOS, K_LISTE, K_DEGISTIR, K_CIK, K_YANLIS };

struct Komut {
    uint32_t sira;
    uint8_t ad;
    bool ac;
};

struct Durum {
    bool var, bekliyor;
    uint8_t deger[OZELLIK_SAYISI];
    uint32_t sira;
    Komut komut;
};

struct Rapor {
    uint8_t deger[OZELLIK_SAYISI];
    uint32_t sira;
    uint8_t sonuc;
};

namespace ozellik_ic {

inline bool esit(const char* a, uint32_t n, const char* s)
{
    uint32_t i = 0;
    for (; i < n && s[i]; i++)
        if (a[i] != s[i]) return false;
    return i == n && !s[i];
}

inline int32_t ad_bul(const char* a, uint32_t n)
{
    for (uint32_t i = 0; i < OZELLIK_SAYISI; i++)
        if (esit(a, n, ADLAR[i])) return static_cast<int32_t>(i);
    return -1;
}

}

inline bool coz(const char* g, uint32_t n, Rapor& r)
{
    using namespace ozellik_ic;
    Rapor t{};
    uint32_t gorulen = 0;
    bool sira_var = false;
    for (uint32_t i = 0; i <= n; i++) {
        const uint32_t bas = i;
        while (i < n && g[i] != '&') i++;
        uint32_t esittir = bas;
        while (esittir < i && g[esittir] != '=') esittir++;
        if (esittir == i) return false;
        const char* d = g + esittir + 1;
        const uint32_t dn = i - esittir - 1;
        const int32_t a = ad_bul(g + bas, esittir - bas);
        if (a >= 0) {
            if (gorulen >> a & 1) return false;
            gorulen |= 1u << a;
            if (esit(d, dn, "0")) t.deger[a] = D_KAPALI;
            else if (esit(d, dn, "1")) t.deger[a] = D_ACIK;
            else if (esit(d, dn, "x")) t.deger[a] = D_YOK;
            else return false;
        } else if (esit(g + bas, esittir - bas, "sira")) {
            if (sira_var || dn < 1 || dn > 9 || d[0] == '0') return false;
            sira_var = true;
            for (uint32_t k = 0; k < dn; k++) {
                if (d[k] < '0' || d[k] > '9') return false;
                t.sira = t.sira * 10 + static_cast<uint32_t>(d[k] - '0');
            }
        } else if (esit(g + bas, esittir - bas, "sonuc")) {
            if (t.sonuc != S_YOK) return false;
            if (esit(d, dn, "tamam")) t.sonuc = S_TAMAM;
            else if (esit(d, dn, "olmadi")) t.sonuc = S_OLMADI;
            else if (esit(d, dn, "reddetti")) t.sonuc = S_REDDETTI;
            else return false;
        } else {
            return false;
        }
    }
    if (gorulen != (1u << OZELLIK_SAYISI) - 1) return false;
    if (sira_var != (t.sonuc != S_YOK)) return false;
    r = t;
    return true;
}

inline Istem iste(Durum& d, uint8_t ad, bool ac)
{
    if (!d.var) return I_BAGLI_DEGIL;
    if (d.deger[ad] == D_YOK) return I_DESTEK_YOK;
    if (d.deger[ad] == (ac ? D_ACIK : D_KAPALI) && !d.bekliyor) return I_ZATEN;
    const bool yerine = d.bekliyor;
    d.komut = {++d.sira, ad, ac};
    d.bekliyor = true;
    return yerine ? I_YERINE : I_TAMAM;
}

inline Sonuc isle(Durum& d, const Rapor& r)
{
    for (uint32_t i = 0; i < OZELLIK_SAYISI; i++) d.deger[i] = r.deger[i];
    d.var = true;
    if (r.sonuc == S_YOK) return S_YOK;
    if (!d.bekliyor || r.sira != d.komut.sira) return S_ESKI;
    d.bekliyor = false;
    return static_cast<Sonuc>(r.sonuc);
}

inline void cevap_yaz(http::Yazici& y, const Durum& d)
{
    if (!d.bekliyor) {
        y.ekle("{\"sira\":0}");
        return;
    }
    y.ekle("{\"sira\":");
    y.sayi(d.komut.sira);
    y.ekle(",\"ad\":\"");
    y.ekle(ADLAR[d.komut.ad]);
    y.ekle(d.komut.ac ? "\",\"ac\":true}" : "\",\"ac\":false}");
}

inline Satir satir_coz(const char* s, uint32_t n, uint8_t& ad, bool& ac)
{
    using namespace ozellik_ic;
    while (n && (s[n - 1] == '\n' || s[n - 1] == ' ')) n--;
    while (n && *s == ' ') {
        s++;
        n--;
    }
    if (!n) return K_BOS;
    if (esit(s, n, "ozellikler")) return K_LISTE;
    if (esit(s, n, "cik")) return K_CIK;
    uint32_t b = 0;
    while (b < n && s[b] != ' ') b++;
    const int32_t a = ad_bul(s, b);
    if (a < 0) return K_YANLIS;
    uint32_t k = b;
    while (k < n && s[k] == ' ') k++;
    if (esit(s + k, n - k, "ac")) ac = true;
    else if (esit(s + k, n - k, "kapat")) ac = false;
    else return K_YANLIS;
    ad = static_cast<uint8_t>(a);
    return K_DEGISTIR;
}

inline const char* deger_adi(uint8_t d)
{
    switch (d) {
    case D_KAPALI: return "kapali";
    case D_ACIK: return "acik";
    case D_YOK: return "yok";
    }
    return "bilinmiyor";
}

inline void liste_yaz(http::Yazici& y, const Durum& d)
{
    for (uint32_t i = 0; i < OZELLIK_SAYISI; i++) {
        if (i) y.ekle(", ");
        y.ekle(ADLAR[i]);
        y.ekle(" ");
        y.ekle(deger_adi(d.deger[i]));
    }
}

}

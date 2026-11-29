#pragma once
#include "tls_uc.hpp"
#include "x509_ham.hpp"

namespace kripto {

using TlsIstemci = TlsUc;

namespace tls_ist_ic {

using namespace tls_uc_ic;

inline constexpr uint8_t HRR[32] = {0xCF, 0x21, 0xAD, 0x74, 0xE5, 0x9A, 0x61, 0x11, 0xBE, 0x1D, 0x8C, 0x02, 0x1E, 0x65, 0xB8, 0x91,
                                    0xC2, 0xA2, 0x11, 0x16, 0x7A, 0xBB, 0x8C, 0x5E, 0x07, 0x9E, 0x09, 0xE2, 0xC8, 0xA8, 0x33, 0x9C};

inline uint32_t ad_boyu(const char* ad)
{
    uint32_t n = 0;
    bool harf = false;
    for (; ad[n]; n++) {
        const char c = ad[n];
        if (n >= 253) return 0;
        if ((c >= 'a' && c <= 'z') || c == '-') harf = true;
        else if (!((c >= '0' && c <= '9') || c == '.')) return 0;
    }
    return harf ? n : 0;
}

inline uint8_t cevap_coz(const uint8_t* p, uint32_t n, const uint8_t* sid, const uint8_t*& paylasim, bool& hrr)
{
    paylasim = nullptr;
    hrr = false;
    if (n < 76) return UYARI_COZUM;
    if (oku16(p + 4) != 0x0303) return UYARI_SURUM;
    hrr = esit(p + 6, HRR, 32);
    if (hrr) return UYARI_EL_HATASI;
    uint32_t i = 38;
    if (p[i] != 32 || !esit(p + i + 1, sid, 32)) return UYARI_PARAMETRE;
    i += 33;
    if (oku16(p + i) != 0x1303 || p[i + 2] != 0) return UYARI_PARAMETRE;
    i += 3;
    const uint32_t ub = oku16(p + i);
    i += 2;
    if (i + ub != n) return UYARI_COZUM;
    uint32_t gorulen = 0;
    while (i < n) {
        if (i + 4 > n) return UYARI_COZUM;
        const uint32_t tur = oku16(p + i), boy = oku16(p + i + 2);
        i += 4;
        if (i + boy > n) return UYARI_COZUM;
        const uint8_t* e = p + i;
        const uint32_t bit = tur == 0x2B ? 1 : tur == 0x33 ? 2 : 0;
        if (!bit) return UYARI_UZANTI_DESTEK;
        if (gorulen & bit) return UYARI_PARAMETRE;
        gorulen |= bit;
        if (tur == 0x2B) {
            if (boy != 2) return UYARI_COZUM;
            if (oku16(e) != 0x0304) return UYARI_PARAMETRE;
        } else {
            if (boy < 4 || oku16(e + 2) + 4 != boy) return UYARI_COZUM;
            if (oku16(e) != 0x1D || boy != 4 + X25519_BOY) return UYARI_PARAMETRE;
            paylasim = e + 4;
        }
        i += boy;
    }
    if (!(gorulen & 1)) return UYARI_SURUM;
    if (!(gorulen & 2)) return UYARI_UZANTI_EKSIK;
    return 0;
}

inline uint8_t uzantilar(const uint8_t* p, uint32_t i, uint32_t n, bool sni, bool istek)
{
    if (i + 2 > n) return UYARI_COZUM;
    const uint32_t ub = oku16(p + i);
    i += 2;
    if (i + ub != n) return UYARI_COZUM;
    uint32_t gorulen = 0;
    bool imza = false;
    while (i < n) {
        if (i + 4 > n) return UYARI_COZUM;
        const uint32_t tur = oku16(p + i), boy = oku16(p + i + 2);
        i += 4;
        if (i + boy > n) return UYARI_COZUM;
        if (istek) {
            if (tur == 0x0D) imza = true;
        } else {
            const uint32_t bit = tur == 0 ? 1 : tur == 0x0A ? 2 : 0;
            if (!bit || (tur == 0 && !sni)) return UYARI_UZANTI_DESTEK;
            if (gorulen & bit) return UYARI_PARAMETRE;
            gorulen |= bit;
            if (tur == 0 && boy) return UYARI_COZUM;
            if (tur == 0x0A && (boy < 2 || oku16(p + i) + 2 != boy || boy & 1)) return UYARI_COZUM;
        }
        i += boy;
    }
    return istek && !imza ? UYARI_UZANTI_EKSIK : 0;
}

inline uint8_t sertifika_coz(const uint8_t* p, uint32_t n, const uint8_t*& yaprak, uint32_t& yb)
{
    yaprak = nullptr;
    yb = 0;
    if (n < 8) return UYARI_COZUM;
    if (p[4]) return UYARI_PARAMETRE;
    uint32_t i = 5;
    const uint32_t lb = oku24(p + i);
    i += 3;
    if (!lb || i + lb != n) return UYARI_COZUM;
    while (i < n) {
        if (i + 3 > n) return UYARI_COZUM;
        const uint32_t cb = oku24(p + i);
        i += 3;
        if (!cb || i + cb + 2 > n) return UYARI_COZUM;
        if (!yaprak) {
            yaprak = p + i;
            yb = cb;
        }
        i += cb;
        const uint32_t eb = oku16(p + i);
        i += 2;
        if (i + eb > n) return UYARI_COZUM;
        if (eb) return UYARI_UZANTI_DESTEK;
    }
    return 0;
}

struct Ucus {
    Sha256Ham dokum;
    uint8_t oz[OZET_BOY];
    uint8_t baglam[255];
    uint32_t bb = 0;
    bool istendi = false;
};

inline void ekle(TlsUc& s, Ucus& u, long k)
{
    u.dokum.ekle(s.el, static_cast<uint32_t>(k));
    el_tuket(s, static_cast<uint32_t>(k));
    Sha256Ham ara = u.dokum;
    ara.bitir(u.oz);
}

inline long beklenen(TlsUc& s, uint64_t bitis, uint8_t tur)
{
    const long k = el_mesaji(s, bitis, true);
    if (k >= 0 && s.el[0] != tur) {
        uyar(s, UYARI_BEKLENMEDIK);
        return -1;
    }
    return k;
}

inline bool reddet(TlsUc& s, uint8_t n, uint8_t kod)
{
    neden(s, n);
    uyar(s, kod);
    return false;
}

inline bool sunucu_ucusu(TlsUc& s, Ucus& u, uint64_t bitis, bool sni, const uint8_t* pin, uint64_t simdi)
{
    long k = beklenen(s, bitis, 8);
    if (k < 0) return false;
    uint8_t hata = k < 4 ? UYARI_COZUM : uzantilar(s.el, 4, static_cast<uint32_t>(k), sni, false);
    if (hata) return reddet(s, NEDEN_PROTOKOL, hata);
    ekle(s, u, k);
    k = el_mesaji(s, bitis, true);
    if (k < 0) return false;
    if (s.el[0] == 13) {
        if (k < 5 || 5u + s.el[4] > static_cast<uint32_t>(k)) return reddet(s, NEDEN_PROTOKOL, UYARI_COZUM);
        u.bb = s.el[4];
        for (uint32_t i = 0; i < u.bb; i++) u.baglam[i] = s.el[5 + i];
        hata = uzantilar(s.el, 5 + u.bb, static_cast<uint32_t>(k), sni, true);
        if (hata) return reddet(s, NEDEN_PROTOKOL, hata);
        u.istendi = true;
        ekle(s, u, k);
        k = el_mesaji(s, bitis, true);
        if (k < 0) return false;
    }
    if (s.el[0] != 11) return reddet(s, NEDEN_PROTOKOL, UYARI_BEKLENMEDIK);
    const uint8_t* yaprak;
    uint32_t yb;
    hata = sertifika_coz(s.el, static_cast<uint32_t>(k), yaprak, yb);
    if (hata) return reddet(s, NEDEN_PROTOKOL, hata);
    ozet(yaprak, yb, s.iz);
    s.iz_var = true;
    X509 c;
    const uint8_t x = x509_coz(c, yaprak, yb);
    if (x == X509_ANAHTAR) return reddet(s, NEDEN_ANAHTAR, UYARI_SERTIFIKA_DESTEK);
    if (x) return reddet(s, NEDEN_SERTIFIKA, UYARI_SERTIFIKA_BOZUK);
    s.sert_bas = c.bas;
    s.sert_son = c.son;
    ekle(s, u, k);
    k = beklenen(s, bitis, 15);
    if (k < 0) return false;
    uint8_t rs[P256_IMZA_BOY], e[OZET_BOY];
    if (k < 8 || oku16(s.el + 6) + 8u != static_cast<uint32_t>(k)) return reddet(s, NEDEN_PROTOKOL, UYARI_COZUM);
    if (oku16(s.el + 4) != 0x0403) return reddet(s, NEDEN_PROTOKOL, UYARI_PARAMETRE);
    if (!tls_der_imza_coz(rs, s.el + 8, static_cast<uint32_t>(k) - 8)) return reddet(s, NEDEN_PROTOKOL, UYARI_COZUM);
    tls_imza_ozeti(u.oz, e);
    if (!p256_dogrula(rs, c.acik, e)) return reddet(s, NEDEN_IMZA, UYARI_SIFRE_COZ);
    if (!pin) return reddet(s, NEDEN_IZ_YOK, UYARI_BILINMEYEN_CA);
    if (!esit(s.iz, pin, OZET_BOY)) return reddet(s, NEDEN_IZ_FARKLI, UYARI_BILINMEYEN_CA);
    if (simdi && (simdi < c.bas || simdi > c.son)) return reddet(s, NEDEN_SURE, UYARI_SERTIFIKA_SURE);
    ekle(s, u, k);
    k = beklenen(s, bitis, 20);
    if (k < 0) return false;
    uint8_t bek[OZET_BOY];
    tls_bitti(s.okuma_sir, u.oz, bek);
    const bool tutar = k == 4 + OZET_BOY && esit(s.el + 4, bek, OZET_BOY);
    sil(bek, sizeof bek);
    if (!tutar) return reddet(s, NEDEN_BITTI, k == 4 + OZET_BOY ? UYARI_SIFRE_COZ : UYARI_COZUM);
    if (static_cast<uint32_t>(k) != s.el_dolu) return reddet(s, NEDEN_PROTOKOL, UYARI_BEKLENMEDIK);
    ekle(s, u, k);
    return true;
}

}

inline bool tls_baglan(TlsIstemci& s, long t, const char* ad, const uint8_t* pin, uint64_t simdi, uint32_t sure_ms)
{
    using namespace tls_ist_ic;
    sifirla(s, t, true);
    const uint32_t ab = ad ? ad_boyu(ad) : 0;
    if (ad && !ab) {
        neden(s, NEDEN_IC);
        return false;
    }
    const uint64_t bitis = raiden::saat_ms() + sure_ms;
    uint8_t eg[X25519_BOY], sid[32];
    uint8_t* m = s.veri;
    if (raiden::rastgele(eg, sizeof eg) != sizeof eg || raiden::rastgele(sid, sizeof sid) != sizeof sid || raiden::rastgele(m + 6, 32) != 32) {
        sil(eg, sizeof eg);
        neden(s, NEDEN_IC);
        return false;
    }
    uint32_t n = 0;
    m[n++] = 1;
    n += 3;
    m[n++] = 3;
    m[n++] = 3;
    n += 32;
    m[n++] = 32;
    for (uint8_t b : sid) m[n++] = b;
    static constexpr uint8_t PAKET[] = {0x00, 0x02, 0x13, 0x03, 0x01, 0x00};
    for (uint8_t b : PAKET) m[n++] = b;
    const uint32_t ub = n;
    n += 2;
    if (ab) {
        yaz16(m + n, 0);
        yaz16(m + n + 2, ab + 5);
        yaz16(m + n + 4, ab + 3);
        m[n + 6] = 0;
        yaz16(m + n + 7, ab);
        n += 9;
        for (uint32_t i = 0; i < ab; i++) m[n++] = static_cast<uint8_t>(ad[i]);
    }
    static constexpr uint8_t SABIT[] = {0x00, 0x0A, 0x00, 0x04, 0x00, 0x02, 0x00, 0x1D, 0x00, 0x0D, 0x00, 0x04, 0x00, 0x02, 0x04, 0x03, 0x00,
                                        0x2B, 0x00, 0x03, 0x02, 0x03, 0x04, 0x00, 0x33, 0x00, 0x26, 0x00, 0x24, 0x00, 0x1D, 0x00, 0x20};
    for (uint8_t b : SABIT) m[n++] = b;
    x25519_acik(m + n, eg);
    n += X25519_BOY;
    yaz16(m + ub, n - ub - 2);
    yaz24(m + 1, n - 4);
    Ucus u;
    u.dokum.ekle(m, n);
    const uint8_t ccs = 1;
    if (!kayit_yolla(s, TLS_EL, m, n) || !kayit_yolla(s, TLS_CCS, &ccs, 1)) {
        sil(eg, sizeof eg);
        return false;
    }
    const long shb = el_mesaji(s, bitis, true);
    if (shb < 0) {
        sil(eg, sizeof eg);
        return false;
    }
    const uint8_t* paylasim = nullptr;
    bool hrr = false;
    uint8_t hata = s.el[0] == 2 ? cevap_coz(s.el, static_cast<uint32_t>(shb), sid, paylasim, hrr) : UYARI_BEKLENMEDIK;
    if (!hata && static_cast<uint32_t>(shb) != s.el_dolu) hata = UYARI_BEKLENMEDIK;
    uint8_t ortak[X25519_BOY];
    if (!hata && !x25519(ortak, eg, paylasim)) hata = UYARI_PARAMETRE;
    sil(eg, sizeof eg);
    if (hata) return reddet(s, hrr ? NEDEN_HRR : NEDEN_PROTOKOL, hata);
    ekle(s, u, shb);
    uint8_t ana[OZET_BOY];
    tls_el_sirlari(ortak, u.oz, s.yazma_sir, s.okuma_sir, ana);
    sil(ortak, sizeof ortak);
    tls_yon_kur(s.oku, s.okuma_sir);
    tls_yon_kur(s.yaz, s.yazma_sir);
    s.sifreli = true;
    if (!sunucu_ucusu(s, u, bitis, ab != 0, pin, simdi)) {
        sil(ana, sizeof ana);
        return false;
    }
    uint8_t ist[OZET_BOY], sun[OZET_BOY];
    tls_uygulama_sirlari(ana, u.oz, ist, sun);
    sil(ana, sizeof ana);
    for (uint32_t i = 0; i < OZET_BOY; i++) s.okuma_sir[i] = sun[i];
    tls_yon_kur(s.oku, s.okuma_sir);
    uint8_t* g = s.veri;
    n = 0;
    if (u.istendi) {
        g[n++] = 11;
        yaz24(g + n, u.bb + 4);
        n += 3;
        g[n++] = static_cast<uint8_t>(u.bb);
        for (uint32_t i = 0; i < u.bb; i++) g[n++] = u.baglam[i];
        g[n++] = 0;
        g[n++] = 0;
        g[n++] = 0;
        u.dokum.ekle(g, n);
        Sha256Ham ara = u.dokum;
        ara.bitir(u.oz);
    }
    g[n++] = 20;
    yaz24(g + n, OZET_BOY);
    n += 3;
    tls_bitti(s.yazma_sir, u.oz, g + n);
    n += OZET_BOY;
    const bool iyi = kayit_yolla(s, TLS_EL, g, n);
    for (uint32_t i = 0; i < OZET_BOY; i++) s.yazma_sir[i] = ist[i];
    tls_yon_kur(s.yaz, s.yazma_sir);
    sil(ist, sizeof ist);
    sil(sun, sizeof sun);
    return iyi;
}

}

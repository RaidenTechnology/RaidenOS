#pragma once
#include "tls_uc.hpp"

namespace kripto {

using TlsSunucu = TlsUc;

namespace tls_sun_ic {

using namespace tls_uc_ic;

struct Istek {
    uint8_t oturum[32];
    uint32_t oturum_boy;
    const uint8_t* paylasim;
    bool surum, paket, imza, grup;
};

inline uint8_t istek_coz(const uint8_t* p, uint32_t n, Istek& c)
{
    c = {};
    if (n < 4 + 2 + 32 + 1 || p[0] != 1) return UYARI_COZUM;
    uint32_t i = 4 + 2 + 32;
    const uint32_t ob = p[i++];
    if (ob > 32 || i + ob + 2 > n) return UYARI_COZUM;
    for (uint32_t k = 0; k < ob; k++) c.oturum[k] = p[i + k];
    c.oturum_boy = ob;
    i += ob;
    const uint32_t pb = oku16(p + i);
    i += 2;
    if (pb < 2 || pb & 1 || i + pb + 1 > n) return UYARI_COZUM;
    for (uint32_t k = 0; k < pb; k += 2)
        if (oku16(p + i + k) == 0x1303) c.paket = true;
    i += pb;
    const uint32_t sb = p[i++];
    if (i + sb > n) return UYARI_COZUM;
    if (sb != 1 || p[i] != 0) return UYARI_PARAMETRE;
    i++;
    if (i == n) return UYARI_SURUM;
    if (i + 2 > n) return UYARI_COZUM;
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
        const uint32_t bit = tur == 0x2B ? 1 : tur == 0x33 ? 2 : tur == 0x0D ? 4 : tur == 0x0A ? 8 : 0;
        if (gorulen & bit) return UYARI_PARAMETRE;
        gorulen |= bit;
        if (tur == 0x2B) {
            if (boy < 1 || e[0] + 1u != boy || e[0] & 1) return UYARI_COZUM;
            for (uint32_t k = 1; k < boy; k += 2)
                if (oku16(e + k) == 0x0304) c.surum = true;
        }
        if (tur == 0x33) {
            if (boy < 2 || oku16(e) + 2 != boy) return UYARI_COZUM;
            for (uint32_t k = 2; k < boy;) {
                if (k + 4 > boy) return UYARI_COZUM;
                const uint32_t g = oku16(e + k), kb = oku16(e + k + 2);
                k += 4;
                if (k + kb > boy) return UYARI_COZUM;
                if (g == 0x1D) {
                    if (kb != X25519_BOY || c.paylasim) return UYARI_PARAMETRE;
                    c.paylasim = e + k;
                }
                k += kb;
            }
        }
        if (tur == 0x0D || tur == 0x0A) {
            if (boy < 2 || oku16(e) + 2 != boy || boy & 1) return UYARI_COZUM;
            for (uint32_t k = 2; k < boy; k += 2) {
                if (tur == 0x0D && oku16(e + k) == 0x0403) c.imza = true;
                if (tur == 0x0A && oku16(e + k) == 0x1D) c.grup = true;
            }
        }
        i += boy;
    }
    if (!c.surum) return UYARI_SURUM;
    if ((gorulen & 14) != 14) return UYARI_UZANTI_EKSIK;
    if (!c.paket || !c.imza || !c.grup || !c.paylasim) return UYARI_EL_HATASI;
    return 0;
}

}

inline bool tls_kabul(TlsSunucu& s, long t, const uint8_t* gizli, const uint8_t* sert, uint32_t sert_boy, uint32_t sure_ms)
{
    using namespace tls_sun_ic;
    sifirla(s, t, false);
    const uint64_t bitis = raiden::saat_ms() + sure_ms;
    const long chb = el_mesaji(s, bitis, false);
    if (chb < 0) return false;
    Istek c;
    const uint8_t hata = istek_coz(s.el, static_cast<uint32_t>(chb), c);
    if (hata) {
        uyar(s, hata);
        return false;
    }
    if (static_cast<uint32_t>(chb) != s.el_dolu) {
        uyar(s, UYARI_BEKLENMEDIK);
        return false;
    }
    uint8_t eg[X25519_BOY], ortak[X25519_BOY], m[128];
    if (raiden::rastgele(eg, sizeof eg) != sizeof eg || raiden::rastgele(m + 6, 32) != 32) {
        uyar(s, UYARI_IC);
        return false;
    }
    const bool ortak_iyi = x25519(ortak, eg, c.paylasim);
    Sha256Ham dokum;
    dokum.ekle(s.el, static_cast<uint32_t>(chb));
    el_tuket(s, static_cast<uint32_t>(chb));
    if (!ortak_iyi) {
        sil(eg, sizeof eg);
        uyar(s, UYARI_PARAMETRE);
        return false;
    }
    uint32_t n = 0;
    m[n++] = 2;
    n += 3;
    m[n++] = 3;
    m[n++] = 3;
    n += 32;
    m[n++] = static_cast<uint8_t>(c.oturum_boy);
    for (uint32_t i = 0; i < c.oturum_boy; i++) m[n++] = c.oturum[i];
    m[n++] = 0x13;
    m[n++] = 0x03;
    m[n++] = 0;
    yaz16(m + n, 46);
    n += 2;
    const uint8_t surum[] = {0x00, 0x2B, 0x00, 0x02, 0x03, 0x04, 0x00, 0x33, 0x00, 0x24, 0x00, 0x1D, 0x00, 0x20};
    for (uint8_t b : surum) m[n++] = b;
    x25519_acik(m + n, eg);
    sil(eg, sizeof eg);
    n += X25519_BOY;
    yaz24(m + 1, n - 4);
    dokum.ekle(m, n);
    if (!kayit_yolla(s, TLS_EL, m, n)) return false;
    if (c.oturum_boy) {
        const uint8_t ccs = 1;
        if (!kayit_yolla(s, TLS_CCS, &ccs, 1)) return false;
    }
    uint8_t oz[OZET_BOY], ana[OZET_BOY];
    Sha256Ham ara = dokum;
    ara.bitir(oz);
    tls_el_sirlari(ortak, oz, s.okuma_sir, s.yazma_sir, ana);
    sil(ortak, sizeof ortak);
    tls_yon_kur(s.oku, s.okuma_sir);
    tls_yon_kur(s.yaz, s.yazma_sir);
    s.sifreli = true;
    uint8_t* g = s.veri;
    n = 0;
    const uint8_t ee[] = {8, 0, 0, 2, 0, 0};
    for (uint8_t b : ee) g[n++] = b;
    g[n++] = 11;
    yaz24(g + n, sert_boy + 9);
    n += 3;
    g[n++] = 0;
    yaz24(g + n, sert_boy + 5);
    n += 3;
    yaz24(g + n, sert_boy);
    n += 3;
    for (uint32_t i = 0; i < sert_boy; i++) g[n++] = sert[i];
    g[n++] = 0;
    g[n++] = 0;
    dokum.ekle(g, n);
    ara = dokum;
    ara.bitir(oz);
    uint32_t ib = 0;
    const uint32_t cv = n;
    g[n++] = 15;
    n += 3;
    g[n++] = 4;
    g[n++] = 3;
    if (!tls_imza(g + n + 2, ib, gizli, oz)) {
        uyar(s, UYARI_IC);
        return false;
    }
    yaz16(g + n, ib);
    n += 2 + ib;
    yaz24(g + cv + 1, n - cv - 4);
    dokum.ekle(g + cv, n - cv);
    ara = dokum;
    ara.bitir(oz);
    const uint32_t fin = n;
    g[n++] = 20;
    yaz24(g + n, OZET_BOY);
    n += 3;
    tls_bitti(s.yazma_sir, oz, g + n);
    n += OZET_BOY;
    dokum.ekle(g + fin, n - fin);
    if (!kayit_yolla(s, TLS_EL, g, n)) return false;
    ara = dokum;
    ara.bitir(oz);
    uint8_t istemci_ap[OZET_BOY], beklenen[OZET_BOY];
    tls_uygulama_sirlari(ana, oz, istemci_ap, s.yazma_sir);
    sil(ana, sizeof ana);
    tls_bitti(s.okuma_sir, oz, beklenen);
    tls_yon_kur(s.yaz, s.yazma_sir);
    const long fb = el_mesaji(s, bitis, true);
    bool iyi = fb == 4 + OZET_BOY && s.el[0] == 20 && esit(s.el + 4, beklenen, OZET_BOY);
    if (fb >= 0 && !iyi) uyar(s, fb == 4 + OZET_BOY && s.el[0] == 20 ? UYARI_SIFRE_COZ : UYARI_BEKLENMEDIK);
    if (iyi && static_cast<uint32_t>(fb) != s.el_dolu) {
        uyar(s, UYARI_BEKLENMEDIK);
        iyi = false;
    }
    if (fb >= 0) el_tuket(s, static_cast<uint32_t>(fb));
    sil(beklenen, sizeof beklenen);
    for (uint32_t i = 0; i < OZET_BOY; i++) s.okuma_sir[i] = istemci_ap[i];
    sil(istemci_ap, sizeof istemci_ap);
    tls_yon_kur(s.oku, s.okuma_sir);
    return iyi;
}

}

#pragma once
#include "raiden.hpp"
#include "tls_ham.hpp"
#include "x25519_ham.hpp"

namespace kripto {

enum TlsUyari : uint8_t {
    UYARI_KAPAT = 0,
    UYARI_BEKLENMEDIK = 10,
    UYARI_KAYIT_MAC = 20,
    UYARI_KAYIT_TASTI = 22,
    UYARI_EL_HATASI = 40,
    UYARI_PARAMETRE = 47,
    UYARI_COZUM = 50,
    UYARI_SIFRE_COZ = 51,
    UYARI_SURUM = 70,
    UYARI_IC = 80,
    UYARI_UZANTI_EKSIK = 109,
};

constexpr uint32_t TLS_EL_AZAMI = 16384;

struct TlsSunucu {
    long t = -1;
    bool sifreli = false, kapandi = false;
    uint8_t uyari = 0, gelen = 0;
    uint8_t okuma_sir[OZET_BOY], yazma_sir[OZET_BOY];
    TlsYon oku, yaz;
    uint8_t kayit[TLS_KAYIT_BASI + TLS_KAPALI_AZAMI];
    uint8_t ham[512];
    uint32_t ham_bas = 0, ham_son = 0;
    uint8_t el[TLS_EL_AZAMI];
    uint32_t el_dolu = 0;
    uint8_t veri[TLS_ACIK_AZAMI];
    uint32_t veri_bas = 0, veri_son = 0;
    uint8_t cikis[TLS_KAYIT_BASI + TLS_ACIK_AZAMI + 1 + ETIKET_BOY];
};

namespace tls_sun_ic {

inline uint32_t oku16(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 8 | p[1]; }
inline uint32_t oku24(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 16 | static_cast<uint32_t>(p[1]) << 8 | p[2]; }
inline void yaz16(uint8_t* p, uint32_t v) { p[0] = static_cast<uint8_t>(v >> 8); p[1] = static_cast<uint8_t>(v); }
inline void yaz24(uint8_t* p, uint32_t v) { p[0] = static_cast<uint8_t>(v >> 16); yaz16(p + 1, v); }

inline bool gonder(TlsSunucu& s, const uint8_t* p, uint32_t n)
{
    while (n) {
        const uint32_t k = n < 4096 ? n : 4096;
        if (raiden::tcp_gonder(s.t, p, k) != static_cast<long>(k)) return false;
        p += k;
        n -= k;
    }
    return true;
}

inline bool kayit_yolla(TlsSunucu& s, uint8_t tip, const uint8_t* p, uint32_t n)
{
    if (!s.sifreli) {
        s.cikis[0] = tip;
        s.cikis[1] = 3;
        s.cikis[2] = 3;
        yaz16(s.cikis + 3, n);
        for (uint32_t i = 0; i < n; i++) s.cikis[TLS_KAYIT_BASI + i] = p[i];
        return gonder(s, s.cikis, TLS_KAYIT_BASI + n);
    }
    const uint32_t k = tls_muhurle(s.yaz, tip, p, n, s.cikis);
    return k && gonder(s, s.cikis, k);
}

inline void uyar(TlsSunucu& s, uint8_t kod)
{
    if (s.kapandi) return;
    const uint8_t u[2] = {static_cast<uint8_t>(kod == UYARI_KAPAT ? 1 : 2), kod};
    kayit_yolla(s, TLS_UYARI, u, 2);
    if (kod != UYARI_KAPAT) s.uyari = kod;
    s.kapandi = true;
}

inline bool tam_oku(TlsSunucu& s, uint8_t* p, uint32_t n, uint64_t bitis)
{
    while (n) {
        if (s.ham_bas == s.ham_son) {
            const uint64_t simdi = raiden::saat_ms();
            if (simdi >= bitis) return false;
            const long k = raiden::tcp_oku(s.t, s.ham, sizeof s.ham, bitis - simdi);
            if (k <= 0) return false;
            s.ham_bas = 0;
            s.ham_son = static_cast<uint32_t>(k);
        }
        *p++ = s.ham[s.ham_bas++];
        n--;
    }
    return true;
}

inline long kayit_al(TlsSunucu& s, uint8_t& tip, uint64_t bitis)
{
    if (!tam_oku(s, s.kayit, TLS_KAYIT_BASI, bitis)) return -1;
    const uint32_t uzun = oku16(s.kayit + 3);
    const uint8_t t = s.kayit[0];
    if (t < TLS_CCS || t > TLS_VERI || s.kayit[1] != 3) {
        uyar(s, UYARI_COZUM);
        return -1;
    }
    if (!uzun) {
        uyar(s, UYARI_COZUM);
        return -1;
    }
    if (uzun > TLS_KAPALI_AZAMI || (!s.sifreli && uzun > TLS_ACIK_AZAMI)) {
        uyar(s, UYARI_KAYIT_TASTI);
        return -1;
    }
    if (!tam_oku(s, s.kayit + TLS_KAYIT_BASI, uzun, bitis)) return -1;
    if (t == TLS_CCS) {
        if (uzun != 1 || s.kayit[TLS_KAYIT_BASI] != 1) {
            uyar(s, UYARI_BEKLENMEDIK);
            return -1;
        }
        tip = TLS_CCS;
        return 1;
    }
    if (!s.sifreli || t != TLS_VERI) {
        if (s.sifreli && !(t == TLS_UYARI && uzun == 2)) {
            uyar(s, UYARI_BEKLENMEDIK);
            return -1;
        }
        tip = t;
        return static_cast<long>(uzun);
    }
    const long n = tls_ac(s.oku, s.kayit, TLS_KAYIT_BASI + uzun, tip);
    if (n < 0) {
        uyar(s, UYARI_KAYIT_MAC);
        return -1;
    }
    return n;
}

inline bool uyari_isle(TlsSunucu& s, long n)
{
    if (n != 2) {
        uyar(s, UYARI_COZUM);
        return false;
    }
    s.gelen = s.kayit[TLS_KAYIT_BASI + 1];
    if (s.gelen == UYARI_KAPAT) uyar(s, UYARI_KAPAT);
    s.kapandi = true;
    return false;
}

inline long el_mesaji(TlsSunucu& s, uint64_t bitis, bool ccs_olur)
{
    for (;;) {
        if (s.el_dolu >= 4) {
            const uint32_t boy = oku24(s.el + 1);
            if (boy > TLS_EL_AZAMI - 4) {
                uyar(s, UYARI_EL_HATASI);
                return -1;
            }
            if (s.el_dolu >= 4 + boy) return static_cast<long>(4 + boy);
        }
        uint8_t tip;
        const long n = kayit_al(s, tip, bitis);
        if (n < 0) return -1;
        if (tip == TLS_CCS && ccs_olur) continue;
        if (tip == TLS_UYARI) {
            uyari_isle(s, n);
            return -1;
        }
        if (tip != TLS_EL || n == 0) {
            uyar(s, UYARI_BEKLENMEDIK);
            return -1;
        }
        if (s.el_dolu + n > TLS_EL_AZAMI) {
            uyar(s, UYARI_EL_HATASI);
            return -1;
        }
        for (long i = 0; i < n; i++) s.el[s.el_dolu++] = s.kayit[TLS_KAYIT_BASI + i];
    }
}

inline void el_tuket(TlsSunucu& s, uint32_t n)
{
    for (uint32_t i = n; i < s.el_dolu; i++) s.el[i - n] = s.el[i];
    s.el_dolu -= n;
}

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
    s.t = t;
    s.sifreli = s.kapandi = false;
    s.uyari = s.gelen = 0;
    s.ham_bas = s.ham_son = s.el_dolu = s.veri_bas = s.veri_son = 0;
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

inline long tls_oku(TlsSunucu& s, void* hedef, uint32_t azami, uint32_t sure_ms)
{
    using namespace tls_sun_ic;
    const uint64_t bitis = raiden::saat_ms() + sure_ms;
    while (s.veri_bas == s.veri_son) {
        if (s.kapandi) return 0;
        uint8_t tip;
        const long n = kayit_al(s, tip, bitis);
        if (n < 0) return -1;
        if (tip == TLS_UYARI) {
            uyari_isle(s, n);
            return s.gelen == UYARI_KAPAT ? 0 : -1;
        }
        if (tip == TLS_EL) {
            if (n != 5 || s.kayit[TLS_KAYIT_BASI] != 24 || oku24(s.kayit + TLS_KAYIT_BASI + 1) != 1 || s.kayit[TLS_KAYIT_BASI + 4] > 1) {
                uyar(s, UYARI_BEKLENMEDIK);
                return -1;
            }
            const bool istek = s.kayit[TLS_KAYIT_BASI + 4] == 1;
            uint8_t yeni[OZET_BOY];
            hkdf_etiket(s.okuma_sir, "traffic upd", nullptr, 0, yeni, OZET_BOY);
            for (uint32_t i = 0; i < OZET_BOY; i++) s.okuma_sir[i] = yeni[i];
            tls_yon_kur(s.oku, s.okuma_sir);
            if (istek) {
                const uint8_t ku[5] = {24, 0, 0, 1, 0};
                if (!kayit_yolla(s, TLS_EL, ku, 5)) return -1;
                hkdf_etiket(s.yazma_sir, "traffic upd", nullptr, 0, yeni, OZET_BOY);
                for (uint32_t i = 0; i < OZET_BOY; i++) s.yazma_sir[i] = yeni[i];
                tls_yon_kur(s.yaz, s.yazma_sir);
            }
            sil(yeni, sizeof yeni);
            continue;
        }
        if (tip != TLS_VERI) {
            uyar(s, UYARI_BEKLENMEDIK);
            return -1;
        }
        for (long i = 0; i < n; i++) s.veri[i] = s.kayit[TLS_KAYIT_BASI + i];
        s.veri_bas = 0;
        s.veri_son = static_cast<uint32_t>(n);
    }
    uint32_t k = s.veri_son - s.veri_bas;
    if (k > azami) k = azami;
    for (uint32_t i = 0; i < k; i++) static_cast<uint8_t*>(hedef)[i] = s.veri[s.veri_bas + i];
    s.veri_bas += k;
    return static_cast<long>(k);
}

inline bool tls_yaz(TlsSunucu& s, const void* veri, uint32_t boy)
{
    if (s.kapandi) return false;
    const uint8_t* p = static_cast<const uint8_t*>(veri);
    while (boy) {
        const uint32_t k = boy < TLS_ACIK_AZAMI ? boy : TLS_ACIK_AZAMI;
        if (!tls_sun_ic::kayit_yolla(s, TLS_VERI, p, k)) return false;
        p += k;
        boy -= k;
    }
    return true;
}

inline void tls_bitir(TlsSunucu& s)
{
    tls_sun_ic::uyar(s, UYARI_KAPAT);
    tls_yon_sil(s.oku);
    tls_yon_sil(s.yaz);
    sil(s.okuma_sir, sizeof s.okuma_sir);
    sil(s.yazma_sir, sizeof s.yazma_sir);
}

}

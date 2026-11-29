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
    UYARI_SERTIFIKA_BOZUK = 42,
    UYARI_SERTIFIKA_DESTEK = 43,
    UYARI_SERTIFIKA_SURE = 45,
    UYARI_PARAMETRE = 47,
    UYARI_BILINMEYEN_CA = 48,
    UYARI_COZUM = 50,
    UYARI_SIFRE_COZ = 51,
    UYARI_SURUM = 70,
    UYARI_IC = 80,
    UYARI_UZANTI_EKSIK = 109,
    UYARI_UZANTI_DESTEK = 110,
};

enum TlsNeden : uint8_t {
    NEDEN_YOK = 0,
    NEDEN_AG,
    NEDEN_UYARI,
    NEDEN_PROTOKOL,
    NEDEN_HRR,
    NEDEN_SERTIFIKA,
    NEDEN_ANAHTAR,
    NEDEN_IMZA,
    NEDEN_BITTI,
    NEDEN_IZ_YOK,
    NEDEN_IZ_FARKLI,
    NEDEN_SURE,
    NEDEN_IC,
};

constexpr uint32_t TLS_EL_AZAMI = 16384;

struct TlsUc {
    long t = -1;
    bool sifreli = false, kapandi = false, istemci = false, kopuk = false, iz_var = false;
    uint8_t uyari = 0, gelen = 0, neden = 0;
    uint8_t okuma_sir[OZET_BOY], yazma_sir[OZET_BOY];
    uint8_t iz[OZET_BOY];
    uint64_t sert_bas = 0, sert_son = 0;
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

namespace tls_uc_ic {

inline uint32_t oku16(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 8 | p[1]; }
inline uint32_t oku24(const uint8_t* p) { return static_cast<uint32_t>(p[0]) << 16 | static_cast<uint32_t>(p[1]) << 8 | p[2]; }
inline void yaz16(uint8_t* p, uint32_t v) { p[0] = static_cast<uint8_t>(v >> 8); p[1] = static_cast<uint8_t>(v); }
inline void yaz24(uint8_t* p, uint32_t v) { p[0] = static_cast<uint8_t>(v >> 16); yaz16(p + 1, v); }

inline void sifirla(TlsUc& s, long t, bool istemci)
{
    s.t = t;
    s.sifreli = s.kapandi = s.kopuk = s.iz_var = false;
    s.istemci = istemci;
    s.uyari = s.gelen = s.neden = 0;
    s.sert_bas = s.sert_son = 0;
    s.ham_bas = s.ham_son = s.el_dolu = s.veri_bas = s.veri_son = 0;
}

inline void neden(TlsUc& s, uint8_t n)
{
    if (!s.neden) s.neden = n;
}

inline bool gonder(TlsUc& s, const uint8_t* p, uint32_t n)
{
    while (n) {
        const uint32_t k = n < 4096 ? n : 4096;
        if (raiden::tcp_gonder(s.t, p, k) != static_cast<long>(k)) {
            neden(s, NEDEN_AG);
            return false;
        }
        p += k;
        n -= k;
    }
    return true;
}

inline bool kayit_yolla(TlsUc& s, uint8_t tip, const uint8_t* p, uint32_t n)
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

inline void uyar(TlsUc& s, uint8_t kod)
{
    if (s.kapandi) return;
    const uint8_t u[2] = {static_cast<uint8_t>(kod == UYARI_KAPAT ? 1 : 2), kod};
    kayit_yolla(s, TLS_UYARI, u, 2);
    if (kod != UYARI_KAPAT) {
        s.uyari = kod;
        neden(s, NEDEN_PROTOKOL);
    }
    s.kapandi = true;
}

inline bool tam_oku(TlsUc& s, uint8_t* p, uint32_t n, uint64_t bitis)
{
    while (n) {
        if (s.ham_bas == s.ham_son) {
            const uint64_t simdi = raiden::saat_ms();
            if (simdi >= bitis) {
                neden(s, NEDEN_AG);
                return false;
            }
            const long k = raiden::tcp_oku(s.t, s.ham, sizeof s.ham, bitis - simdi);
            if (k <= 0) {
                if (!k) s.kopuk = true;
                neden(s, NEDEN_AG);
                return false;
            }
            s.ham_bas = 0;
            s.ham_son = static_cast<uint32_t>(k);
        }
        *p++ = s.ham[s.ham_bas++];
        n--;
    }
    return true;
}

inline long kayit_al(TlsUc& s, uint8_t& tip, uint64_t bitis)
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

inline bool uyari_isle(TlsUc& s, long n)
{
    if (n != 2) {
        uyar(s, UYARI_COZUM);
        return false;
    }
    s.gelen = s.kayit[TLS_KAYIT_BASI + 1];
    neden(s, NEDEN_UYARI);
    if (s.gelen == UYARI_KAPAT) uyar(s, UYARI_KAPAT);
    s.kapandi = true;
    return false;
}

inline long el_mesaji(TlsUc& s, uint64_t bitis, bool ccs_olur)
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

inline void el_tuket(TlsUc& s, uint32_t n)
{
    for (uint32_t i = n; i < s.el_dolu; i++) s.el[i - n] = s.el[i];
    s.el_dolu -= n;
}

inline void sir_yenile(uint8_t* sir, TlsYon& y)
{
    uint8_t yeni[OZET_BOY];
    hkdf_etiket(sir, "traffic upd", nullptr, 0, yeni, OZET_BOY);
    for (uint32_t i = 0; i < OZET_BOY; i++) sir[i] = yeni[i];
    sil(yeni, sizeof yeni);
    tls_yon_kur(y, sir);
}

inline bool sonraki_el(TlsUc& s, long n)
{
    if (n == 0 || s.el_dolu + n > TLS_EL_AZAMI) {
        uyar(s, n ? UYARI_EL_HATASI : UYARI_BEKLENMEDIK);
        return false;
    }
    for (long i = 0; i < n; i++) s.el[s.el_dolu++] = s.kayit[TLS_KAYIT_BASI + i];
    while (s.el_dolu >= 4) {
        const uint32_t boy = oku24(s.el + 1);
        if (boy > TLS_EL_AZAMI - 4) {
            uyar(s, UYARI_EL_HATASI);
            return false;
        }
        if (s.el_dolu < 4 + boy) return true;
        if (s.el[0] == 24) {
            if (boy != 1 || s.el[4] > 1 || s.el_dolu != 5) {
                uyar(s, UYARI_BEKLENMEDIK);
                return false;
            }
            const bool istek = s.el[4] == 1;
            sir_yenile(s.okuma_sir, s.oku);
            if (istek) {
                const uint8_t ku[5] = {24, 0, 0, 1, 0};
                if (!kayit_yolla(s, TLS_EL, ku, 5)) return false;
                sir_yenile(s.yazma_sir, s.yaz);
            }
        } else if (!(s.el[0] == 4 && s.istemci)) {
            uyar(s, UYARI_BEKLENMEDIK);
            return false;
        }
        el_tuket(s, 4 + boy);
    }
    return true;
}

}

inline long tls_oku(TlsUc& s, void* hedef, uint32_t azami, uint32_t sure_ms)
{
    using namespace tls_uc_ic;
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
            if (!sonraki_el(s, n)) return -1;
            continue;
        }
        if (tip != TLS_VERI || s.el_dolu) {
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

inline bool tls_yaz(TlsUc& s, const void* veri, uint32_t boy)
{
    if (s.kapandi) return false;
    const uint8_t* p = static_cast<const uint8_t*>(veri);
    while (boy) {
        const uint32_t k = boy < TLS_ACIK_AZAMI ? boy : TLS_ACIK_AZAMI;
        if (!tls_uc_ic::kayit_yolla(s, TLS_VERI, p, k)) return false;
        p += k;
        boy -= k;
    }
    return true;
}

inline void tls_bitir(TlsUc& s)
{
    tls_uc_ic::uyar(s, UYARI_KAPAT);
    tls_yon_sil(s.oku);
    tls_yon_sil(s.yaz);
    sil(s.okuma_sir, sizeof s.okuma_sir);
    sil(s.yazma_sir, sizeof s.yazma_sir);
}

}

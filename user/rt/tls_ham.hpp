#pragma once
#include "chacha_ham.hpp"
#include "hmac_ham.hpp"
#include "p256_ham.hpp"

namespace kripto {

constexpr uint8_t TLS_CCS = 20, TLS_UYARI = 21, TLS_EL = 22, TLS_VERI = 23;
constexpr uint32_t TLS_KAYIT_BASI = 5, TLS_ACIK_AZAMI = 16384, TLS_KAPALI_AZAMI = TLS_ACIK_AZAMI + 256;
constexpr uint32_t TLS_DER_IMZA_AZAMI = 72;

inline void tls_el_sirlari(const uint8_t* ortak, const uint8_t* oz, uint8_t* istemci, uint8_t* sunucu, uint8_t* ana)
{
    uint8_t sifir[OZET_BOY] = {}, bos[OZET_BOY], sir[OZET_BOY], tur[OZET_BOY];
    ozet(sifir, 0, bos);
    hkdf_cikar(sifir, OZET_BOY, sifir, OZET_BOY, sir);
    hkdf_etiket(sir, "derived", bos, OZET_BOY, tur, OZET_BOY);
    hkdf_cikar(tur, OZET_BOY, ortak, 32, sir);
    hkdf_etiket(sir, "c hs traffic", oz, OZET_BOY, istemci, OZET_BOY);
    hkdf_etiket(sir, "s hs traffic", oz, OZET_BOY, sunucu, OZET_BOY);
    hkdf_etiket(sir, "derived", bos, OZET_BOY, tur, OZET_BOY);
    hkdf_cikar(tur, OZET_BOY, sifir, OZET_BOY, ana);
    sil(sir, sizeof sir);
    sil(tur, sizeof tur);
}

inline void tls_uygulama_sirlari(const uint8_t* ana, const uint8_t* oz, uint8_t* istemci, uint8_t* sunucu)
{
    hkdf_etiket(ana, "c ap traffic", oz, OZET_BOY, istemci, OZET_BOY);
    hkdf_etiket(ana, "s ap traffic", oz, OZET_BOY, sunucu, OZET_BOY);
}

inline void tls_anahtar(const uint8_t* sir, uint8_t* anahtar, uint16_t boy, uint8_t* iv)
{
    hkdf_etiket(sir, "key", nullptr, 0, anahtar, boy);
    hkdf_etiket(sir, "iv", nullptr, 0, iv, NONCE_BOY);
}

inline void tls_bitti(const uint8_t* sir, const uint8_t* oz, uint8_t* cikti)
{
    uint8_t k[OZET_BOY];
    hkdf_etiket(sir, "finished", nullptr, 0, k, OZET_BOY);
    Hmac h(k, OZET_BOY);
    h.ekle(oz, OZET_BOY);
    h.bitir(cikti);
    sil(k, sizeof k);
}

struct TlsYon {
    uint8_t anahtar[ANAHTAR_BOY];
    uint8_t iv[NONCE_BOY];
    uint64_t sira;
};

inline void tls_yon_kur(TlsYon& y, const uint8_t* sir)
{
    tls_anahtar(sir, y.anahtar, ANAHTAR_BOY, y.iv);
    y.sira = 0;
}

inline void tls_yon_sil(TlsYon& y) { sil(&y, sizeof y); }

namespace tls_ic {

inline void nonce(const TlsYon& y, uint8_t* n)
{
    for (uint32_t i = 0; i < NONCE_BOY; i++) n[i] = y.iv[i];
    for (uint32_t i = 0; i < 8; i++) n[NONCE_BOY - 1 - i] ^= static_cast<uint8_t>(y.sira >> (8 * i));
}

inline uint32_t tamsayi(uint8_t* c, const uint8_t* v, uint32_t boy)
{
    uint32_t i = 0;
    while (i + 1 < boy && v[i] == 0) i++;
    const uint32_t ek = v[i] >> 7;
    uint32_t j = 0;
    c[j++] = 0x02;
    c[j++] = static_cast<uint8_t>(boy - i + ek);
    if (ek) c[j++] = 0;
    while (i < boy) c[j++] = v[i++];
    return j;
}

struct Der {
    uint8_t* b;
    uint32_t azami;
    uint32_t n = 0;
    bool tasti = false;
    uint32_t yigin[8] = {};
    uint32_t derin = 0;

    void bayt(uint8_t v)
    {
        if (n < azami) b[n++] = v;
        else tasti = true;
    }
    void yaz(const void* p, uint32_t k)
    {
        for (uint32_t i = 0; i < k; i++) bayt(static_cast<const uint8_t*>(p)[i]);
    }
    void ac(uint8_t etiket)
    {
        bayt(etiket);
        if (derin < 8) yigin[derin++] = n;
        else tasti = true;
    }
    void kapa()
    {
        if (!derin) {
            tasti = true;
            return;
        }
        const uint32_t bas = yigin[--derin];
        const uint32_t l = n - bas;
        const uint32_t s = l < 0x80 ? 1 : l < 0x100 ? 2 : 3;
        if (n + s > azami || l > 0xFFFF) {
            tasti = true;
            return;
        }
        for (uint32_t i = n; i-- > bas;) b[i + s] = b[i];
        if (s == 1) b[bas] = static_cast<uint8_t>(l);
        if (s == 2) {
            b[bas] = 0x81;
            b[bas + 1] = static_cast<uint8_t>(l);
        }
        if (s == 3) {
            b[bas] = 0x82;
            b[bas + 1] = static_cast<uint8_t>(l >> 8);
            b[bas + 2] = static_cast<uint8_t>(l);
        }
        n += s;
    }
    void oge(uint8_t etiket, const void* p, uint32_t k)
    {
        ac(etiket);
        yaz(p, k);
        kapa();
    }
};

inline uint32_t ad_boyu(const char* ad)
{
    uint32_t n = 0;
    for (; ad[n]; n++) {
        const char c = ad[n];
        if (n >= 63 || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.')) return 0;
    }
    return n;
}

inline bool zaman_mi(const char* z)
{
    for (int i = 0; i < 12; i++)
        if (z[i] < '0' || z[i] > '9') return false;
    return z[12] == 'Z' && z[13] == 0;
}

inline void ad_yaz(Der& d, const char* ad, uint32_t boy)
{
    static constexpr uint8_t CN[] = {0x06, 0x03, 0x55, 0x04, 0x03};
    d.ac(0x30);
    d.ac(0x31);
    d.ac(0x30);
    d.yaz(CN, sizeof CN);
    d.oge(0x0C, ad, boy);
    d.kapa();
    d.kapa();
    d.kapa();
}

}

inline uint32_t tls_der_imza(uint8_t* der, const uint8_t* rs)
{
    uint32_t n = 2;
    n += tls_ic::tamsayi(der + n, rs, 32);
    n += tls_ic::tamsayi(der + n, rs + 32, 32);
    der[0] = 0x30;
    der[1] = static_cast<uint8_t>(n - 2);
    return n;
}

inline uint32_t tls_muhurle(TlsYon& y, uint8_t tip, const uint8_t* veri, uint32_t boy, uint8_t* kayit)
{
    if (boy > TLS_ACIK_AZAMI || tip == 0 || y.sira == ~0ull) return 0;
    const uint32_t ic = boy + 1, uzun = ic + ETIKET_BOY;
    uint8_t* k = kayit + TLS_KAYIT_BASI;
    for (uint32_t i = boy; i-- > 0;) k[i] = veri[i];
    k[boy] = tip;
    kayit[0] = TLS_VERI;
    kayit[1] = 3;
    kayit[2] = 3;
    kayit[3] = static_cast<uint8_t>(uzun >> 8);
    kayit[4] = static_cast<uint8_t>(uzun);
    uint8_t n[NONCE_BOY];
    tls_ic::nonce(y, n);
    aead_sifrele(y.anahtar, n, kayit, TLS_KAYIT_BASI, k, ic, k, k + ic);
    y.sira++;
    return TLS_KAYIT_BASI + uzun;
}

inline long tls_ac(TlsYon& y, uint8_t* kayit, uint32_t boy, uint8_t& tip)
{
    if (boy < TLS_KAYIT_BASI + ETIKET_BOY + 1 || kayit[0] != TLS_VERI || y.sira == ~0ull) return -1;
    const uint32_t uzun = static_cast<uint32_t>(kayit[3]) << 8 | kayit[4];
    if (uzun + TLS_KAYIT_BASI != boy || uzun > TLS_KAPALI_AZAMI) return -1;
    const uint32_t ic = uzun - ETIKET_BOY;
    uint8_t* k = kayit + TLS_KAYIT_BASI;
    uint8_t n[NONCE_BOY];
    tls_ic::nonce(y, n);
    if (!aead_coz(y.anahtar, n, kayit, TLS_KAYIT_BASI, k, ic, k + ic, k)) return -1;
    y.sira++;
    uint32_t m = ic;
    while (m && k[m - 1] == 0) m--;
    if (!m || m - 1 > TLS_ACIK_AZAMI) return -1;
    tip = k[--m];
    return static_cast<long>(m);
}

inline bool tls_der_imza_coz(uint8_t* rs, const uint8_t* d, uint32_t boy)
{
    if (boy < 8 || d[0] != 0x30 || d[1] + 2u != boy) return false;
    uint32_t i = 2;
    for (uint32_t k = 0; k < 2; k++) {
        if (i + 2 > boy || d[i] != 0x02) return false;
        uint32_t l = d[i + 1];
        i += 2;
        if (!l || l > 33 || i + l > boy) return false;
        const uint8_t* v = d + i;
        i += l;
        if (v[0] & 0x80) return false;
        if (l > 1 && v[0] == 0) {
            if (!(v[1] & 0x80)) return false;
            v++;
            l--;
        }
        if (l > 32) return false;
        for (uint32_t j = 0; j < 32; j++) rs[32 * k + j] = j < 32 - l ? 0 : v[j - (32 - l)];
    }
    return i == boy;
}

inline void tls_imza_ozeti(const uint8_t* oz, uint8_t* e)
{
    static constexpr char BAGLAM[] = "TLS 1.3, server CertificateVerify";
    uint8_t bosluk[64];
    for (auto& b : bosluk) b = 0x20;
    Sha256Ham h;
    h.ekle(bosluk, sizeof bosluk);
    h.ekle(BAGLAM, sizeof BAGLAM);
    h.ekle(oz, OZET_BOY);
    h.bitir(e);
}

inline bool tls_imza(uint8_t* der, uint32_t& der_boy, const uint8_t* gizli, const uint8_t* oz)
{
    uint8_t e[OZET_BOY], rs[P256_IMZA_BOY];
    tls_imza_ozeti(oz, e);
    if (!p256_imzala(rs, gizli, e)) return false;
    der_boy = tls_der_imza(der, rs);
    return true;
}

inline uint32_t tls_sertifika(uint8_t* cikti, uint32_t azami, const uint8_t* gizli, const uint8_t* seri, const char* ad,
                              const char* baslangic, const char* bitis, const uint8_t* ip)
{
    static constexpr uint8_t SURUM[] = {0x02, 0x01, 0x02};
    static constexpr uint8_t ECDSA_SHA256[] = {0x30, 0x0A, 0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02};
    static constexpr uint8_t EC_P256[] = {0x30, 0x13, 0x06, 0x07, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01,
                                          0x06, 0x08, 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07};
    static constexpr uint8_t SAN[] = {0x06, 0x03, 0x55, 0x1D, 0x11};
    static constexpr uint8_t TEMEL[] = {0x30, 0x0C, 0x06, 0x03, 0x55, 0x1D, 0x13, 0x01, 0x01, 0xFF, 0x04, 0x02, 0x30, 0x00};
    static constexpr uint8_t AMAC[] = {0x30, 0x13, 0x06, 0x03, 0x55, 0x1D, 0x25, 0x04, 0x0C, 0x30, 0x0A,
                                       0x06, 0x08, 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x01};
    const uint32_t ad_boy = tls_ic::ad_boyu(ad);
    if (!ad_boy || !tls_ic::zaman_mi(baslangic) || !tls_ic::zaman_mi(bitis)) return 0;
    uint8_t acik[P256_ACIK_BOY], s[16];
    if (!p256_acik(acik, gizli)) return 0;
    for (int i = 0; i < 16; i++) s[i] = seri[i];
    s[0] = static_cast<uint8_t>((s[0] & 0x7F) | 0x40);
    tls_ic::Der d{cikti, azami};
    d.ac(0x30);
    const uint32_t tbs = d.n;
    d.ac(0x30);
    d.oge(0xA0, SURUM, sizeof SURUM);
    d.oge(0x02, s, 16);
    d.yaz(ECDSA_SHA256, sizeof ECDSA_SHA256);
    tls_ic::ad_yaz(d, ad, ad_boy);
    d.ac(0x30);
    d.oge(0x17, baslangic, 13);
    d.oge(0x17, bitis, 13);
    d.kapa();
    tls_ic::ad_yaz(d, ad, ad_boy);
    d.ac(0x30);
    d.yaz(EC_P256, sizeof EC_P256);
    d.ac(0x03);
    d.bayt(0);
    d.yaz(acik, P256_ACIK_BOY);
    d.kapa();
    d.kapa();
    d.ac(0xA3);
    d.ac(0x30);
    d.ac(0x30);
    d.yaz(SAN, sizeof SAN);
    d.ac(0x04);
    d.ac(0x30);
    d.oge(0x82, ad, ad_boy);
    if (ip) d.oge(0x87, ip, 4);
    d.kapa();
    d.kapa();
    d.kapa();
    d.yaz(TEMEL, sizeof TEMEL);
    d.yaz(AMAC, sizeof AMAC);
    d.kapa();
    d.kapa();
    d.kapa();
    if (d.tasti) return 0;
    uint8_t e[OZET_BOY], rs[P256_IMZA_BOY], im[TLS_DER_IMZA_AZAMI];
    ozet(cikti + tbs, d.n - tbs, e);
    if (!p256_imzala(rs, gizli, e)) return 0;
    const uint32_t ib = tls_der_imza(im, rs);
    d.yaz(ECDSA_SHA256, sizeof ECDSA_SHA256);
    d.ac(0x03);
    d.bayt(0);
    d.yaz(im, ib);
    d.kapa();
    d.kapa();
    return d.tasti || d.derin ? 0 : d.n;
}

}

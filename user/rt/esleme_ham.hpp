#pragma once
#include "kripto_ortak.hpp"

namespace esleme {

constexpr uint32_t KOD_HAKKI = 3;
constexpr uint32_t TOPLAM_HAK = 9;
constexpr uint32_t BELIRTEC_BOY = 32;

enum Sonuc : uint8_t { SONUC_TAMAM, SONUC_YANLIS, SONUC_YENI_KOD, SONUC_KILITLI, SONUC_ESLENMIS };

struct Durum {
    char kod[7];
    uint8_t belirtec[BELIRTEC_BOY];
    uint32_t kod_hata, toplam_hata;
    bool kodlu, eslendi, kilitli;
};

inline bool kod_kur(Durum& d, const uint8_t* r)
{
    const uint32_t v = static_cast<uint32_t>(r[0]) << 24 | static_cast<uint32_t>(r[1]) << 16 | static_cast<uint32_t>(r[2]) << 8 | r[3];
    if (v >= 4294000000u) return false;
    uint32_t k = v % 1000000;
    for (int i = 5; i >= 0; i--) {
        d.kod[i] = static_cast<char>('0' + k % 10);
        k /= 10;
    }
    d.kod[6] = 0;
    d.kod_hata = 0;
    d.kodlu = true;
    return true;
}

inline Sonuc dene(Durum& d, const char* girilen)
{
    if (d.eslendi) return SONUC_ESLENMIS;
    if (d.kilitli || !d.kodlu) return SONUC_KILITLI;
    uint8_t a[6], b[6];
    uint32_t n = 0;
    while (n < 7 && girilen[n]) n++;
    for (uint32_t i = 0; i < 6; i++) {
        a[i] = static_cast<uint8_t>(i < n ? girilen[i] : 0);
        b[i] = static_cast<uint8_t>(d.kod[i]);
    }
    if (n == 6 && kripto::esit(a, b, 6)) {
        d.eslendi = true;
        d.kodlu = false;
        kripto::sil(d.kod, sizeof d.kod);
        return SONUC_TAMAM;
    }
    d.kod_hata++;
    if (++d.toplam_hata >= TOPLAM_HAK) {
        d.kilitli = true;
        d.kodlu = false;
        kripto::sil(d.kod, sizeof d.kod);
        return SONUC_KILITLI;
    }
    if (d.kod_hata >= KOD_HAKKI) {
        d.kodlu = false;
        kripto::sil(d.kod, sizeof d.kod);
        return SONUC_YENI_KOD;
    }
    return SONUC_YANLIS;
}

inline void onaltili(const uint8_t* p, uint32_t n, char* h)
{
    static constexpr char H[] = "0123456789abcdef";
    for (uint32_t i = 0; i < n; i++) {
        h[2 * i] = H[p[i] >> 4];
        h[2 * i + 1] = H[p[i] & 15];
    }
    h[2 * n] = 0;
}

inline bool belirtec_dogru(const Durum& d, const char* s)
{
    if (!d.eslendi) return false;
    uint8_t b[BELIRTEC_BOY];
    for (uint32_t i = 0; i < 2 * BELIRTEC_BOY; i++) {
        const char c = s[i];
        uint8_t v;
        if (c >= '0' && c <= '9') v = static_cast<uint8_t>(c - '0');
        else if (c >= 'a' && c <= 'f') v = static_cast<uint8_t>(c - 'a' + 10);
        else return false;
        if (i & 1) b[i / 2] = static_cast<uint8_t>(b[i / 2] | v);
        else b[i / 2] = static_cast<uint8_t>(v << 4);
    }
    if (s[2 * BELIRTEC_BOY]) return false;
    const bool iyi = kripto::esit(b, d.belirtec, BELIRTEC_BOY);
    kripto::sil(b, sizeof b);
    return iyi;
}

}

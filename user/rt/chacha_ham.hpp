#pragma once
#include "kripto_ortak.hpp"

namespace kripto {

constexpr uint32_t ANAHTAR_BOY = 32, NONCE_BOY = 12, ETIKET_BOY = 16;

class ChaCha20 {
public:
    ChaCha20(const uint8_t* anahtar, const uint8_t* nonce, uint32_t sayac)
    {
        durum_[0] = 0x61707865;
        durum_[1] = 0x3320646E;
        durum_[2] = 0x79622D32;
        durum_[3] = 0x6B206574;
        for (int i = 0; i < 8; i++) durum_[4 + i] = oku32(anahtar + 4 * i);
        durum_[12] = sayac;
        for (int i = 0; i < 3; i++) durum_[13 + i] = oku32(nonce + 4 * i);
    }
    ~ChaCha20()
    {
        sil(durum_, sizeof durum_);
        sil(akis_, sizeof akis_);
    }
    void blok(uint8_t* cikti)
    {
        uint32_t d[16];
        for (int i = 0; i < 16; i++) d[i] = durum_[i];
        for (int tur = 0; tur < 10; tur++) {
            ceyrek(d, 0, 4, 8, 12);
            ceyrek(d, 1, 5, 9, 13);
            ceyrek(d, 2, 6, 10, 14);
            ceyrek(d, 3, 7, 11, 15);
            ceyrek(d, 0, 5, 10, 15);
            ceyrek(d, 1, 6, 11, 12);
            ceyrek(d, 2, 7, 8, 13);
            ceyrek(d, 3, 4, 9, 14);
        }
        for (int i = 0; i < 16; i++) yaz32(cikti + 4 * i, d[i] + durum_[i]);
        durum_[12]++;
        sil(d, sizeof d);
    }
    void isle(const uint8_t* girdi, uint8_t* cikti, uint64_t boy)
    {
        for (uint64_t i = 0; i < boy; i++) {
            if (kalan_ == 0) {
                blok(akis_);
                kalan_ = 64;
            }
            cikti[i] = static_cast<uint8_t>(girdi[i] ^ akis_[64 - kalan_]);
            kalan_--;
        }
    }

private:
    static uint32_t sol(uint32_t x, int n) { return x << n | x >> (32 - n); }
    static void ceyrek(uint32_t* d, int a, int b, int c, int e)
    {
        d[a] += d[b]; d[e] = sol(d[e] ^ d[a], 16);
        d[c] += d[e]; d[b] = sol(d[b] ^ d[c], 12);
        d[a] += d[b]; d[e] = sol(d[e] ^ d[a], 8);
        d[c] += d[e]; d[b] = sol(d[b] ^ d[c], 7);
    }
    uint32_t durum_[16];
    uint8_t akis_[64];
    uint32_t kalan_ = 0;
};

class Poly1305 {
public:
    explicit Poly1305(const uint8_t* anahtar)
    {
        const uint64_t t0 = oku64(anahtar), t1 = oku64(anahtar + 8);
        r_[0] = t0 & 0xFFC0FFFFFFF;
        r_[1] = (t0 >> 44 | t1 << 20) & 0xFFFFFC0FFFF;
        r_[2] = t1 >> 24 & 0x00FFFFFFC0F;
        ek_[0] = oku64(anahtar + 16);
        ek_[1] = oku64(anahtar + 24);
    }
    ~Poly1305()
    {
        sil(r_, sizeof r_);
        sil(h_, sizeof h_);
        sil(ek_, sizeof ek_);
        sil(tampon_, sizeof tampon_);
    }
    void ekle(const uint8_t* veri, uint64_t boy)
    {
        if (dolu_) {
            while (boy && dolu_ < 16) {
                tampon_[dolu_++] = *veri++;
                boy--;
            }
            if (dolu_ < 16) return;
            bloklar(tampon_, 16, YUKSEK);
            dolu_ = 0;
        }
        const uint64_t tam = boy & ~15ull;
        if (tam) bloklar(veri, tam, YUKSEK);
        veri += tam;
        boy -= tam;
        while (boy--) tampon_[dolu_++] = *veri++;
    }
    void hizala()
    {
        static constexpr uint8_t SIFIR[16] = {};
        if (dolu_) ekle(SIFIR, 16 - dolu_);
    }
    void bitir(uint8_t* etiket)
    {
        constexpr uint64_t M44 = 0xFFFFFFFFFFF, M42 = 0x3FFFFFFFFFF;
        if (dolu_) {
            tampon_[dolu_++] = 1;
            while (dolu_ < 16) tampon_[dolu_++] = 0;
            bloklar(tampon_, 16, 0);
            dolu_ = 0;
        }
        uint64_t h0 = h_[0], h1 = h_[1], h2 = h_[2], c;
        c = h1 >> 44; h1 &= M44;
        h2 += c; c = h2 >> 42; h2 &= M42;
        h0 += c * 5; c = h0 >> 44; h0 &= M44;
        h1 += c; c = h1 >> 44; h1 &= M44;
        h2 += c; c = h2 >> 42; h2 &= M42;
        h0 += c * 5; c = h0 >> 44; h0 &= M44;
        h1 += c;
        uint64_t g0 = h0 + 5;
        c = g0 >> 44; g0 &= M44;
        uint64_t g1 = h1 + c;
        c = g1 >> 44; g1 &= M44;
        uint64_t g2 = h2 + c - (1ull << 42);
        c = (g2 >> 63) - 1;
        g0 &= c; g1 &= c; g2 &= c;
        c = ~c;
        h0 = (h0 & c) | g0;
        h1 = (h1 & c) | g1;
        h2 = (h2 & c) | g2;
        const uint64_t t0 = ek_[0], t1 = ek_[1];
        h0 += t0 & M44; c = h0 >> 44; h0 &= M44;
        h1 += ((t0 >> 44 | t1 << 20) & M44) + c; c = h1 >> 44; h1 &= M44;
        h2 += (t1 >> 24 & M42) + c; h2 &= M42;
        yaz64(etiket, h0 | h1 << 44);
        yaz64(etiket + 8, h1 >> 20 | h2 << 24);
    }

private:
    static constexpr uint64_t YUKSEK = 1ull << 40;
    void bloklar(const uint8_t* m, uint64_t boy, uint64_t ust)
    {
        constexpr uint64_t M44 = 0xFFFFFFFFFFF, M42 = 0x3FFFFFFFFFF;
        using U128 = unsigned __int128;
        const uint64_t r0 = r_[0], r1 = r_[1], r2 = r_[2];
        const uint64_t s1 = r1 * 20, s2 = r2 * 20;
        uint64_t h0 = h_[0], h1 = h_[1], h2 = h_[2];
        for (; boy >= 16; m += 16, boy -= 16) {
            const uint64_t t0 = oku64(m), t1 = oku64(m + 8);
            h0 += t0 & M44;
            h1 += (t0 >> 44 | t1 << 20) & M44;
            h2 += (t1 >> 24 & M42) | ust;
            U128 d0 = static_cast<U128>(h0) * r0 + static_cast<U128>(h1) * s2 + static_cast<U128>(h2) * s1;
            U128 d1 = static_cast<U128>(h0) * r1 + static_cast<U128>(h1) * r0 + static_cast<U128>(h2) * s2;
            U128 d2 = static_cast<U128>(h0) * r2 + static_cast<U128>(h1) * r1 + static_cast<U128>(h2) * r0;
            uint64_t c = static_cast<uint64_t>(d0 >> 44);
            h0 = static_cast<uint64_t>(d0) & M44;
            d1 += c;
            c = static_cast<uint64_t>(d1 >> 44);
            h1 = static_cast<uint64_t>(d1) & M44;
            d2 += c;
            c = static_cast<uint64_t>(d2 >> 42);
            h2 = static_cast<uint64_t>(d2) & M42;
            h0 += c * 5;
            c = h0 >> 44;
            h0 &= M44;
            h1 += c;
        }
        h_[0] = h0;
        h_[1] = h1;
        h_[2] = h2;
    }
    uint64_t r_[3], h_[3] = {}, ek_[2];
    uint8_t tampon_[16];
    uint32_t dolu_ = 0;
};

namespace aead_ic {

inline void etiketle(const uint8_t* anahtar, const uint8_t* nonce, const uint8_t* ek, uint64_t ek_boy, const uint8_t* kapali, uint64_t boy, uint8_t* etiket)
{
    uint8_t blok[64];
    ChaCha20 c(anahtar, nonce, 0);
    c.blok(blok);
    Poly1305 p(blok);
    sil(blok, sizeof blok);
    p.ekle(ek, ek_boy);
    p.hizala();
    p.ekle(kapali, boy);
    p.hizala();
    uint8_t uzunluk[16];
    yaz64(uzunluk, ek_boy);
    yaz64(uzunluk + 8, boy);
    p.ekle(uzunluk, 16);
    p.bitir(etiket);
}

}

inline void aead_sifrele(const uint8_t* anahtar, const uint8_t* nonce, const uint8_t* ek, uint64_t ek_boy, const uint8_t* acik, uint64_t boy, uint8_t* kapali, uint8_t* etiket)
{
    ChaCha20 c(anahtar, nonce, 1);
    c.isle(acik, kapali, boy);
    aead_ic::etiketle(anahtar, nonce, ek, ek_boy, kapali, boy, etiket);
}

inline bool aead_coz(const uint8_t* anahtar, const uint8_t* nonce, const uint8_t* ek, uint64_t ek_boy, const uint8_t* kapali, uint64_t boy, const uint8_t* etiket, uint8_t* acik)
{
    uint8_t beklenen[ETIKET_BOY];
    aead_ic::etiketle(anahtar, nonce, ek, ek_boy, kapali, boy, beklenen);
    const bool dogru = esit(beklenen, etiket, ETIKET_BOY);
    sil(beklenen, sizeof beklenen);
    if (!dogru) return false;
    ChaCha20 c(anahtar, nonce, 1);
    c.isle(kapali, acik, boy);
    return true;
}

}

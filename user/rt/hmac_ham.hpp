#pragma once
#include "kripto_ortak.hpp"
#include "sha256_ham.hpp"

namespace kripto {

constexpr uint32_t OZET_BOY = 32;

class Hmac {
public:
    Hmac(const void* anahtar, uint64_t boy)
    {
        uint8_t k[64] = {};
        if (boy > 64) {
            Sha256Ham h;
            h.ekle(anahtar, boy);
            h.bitir(k);
        } else {
            const uint8_t* p = static_cast<const uint8_t*>(anahtar);
            for (uint64_t i = 0; i < boy; i++) k[i] = p[i];
        }
        uint8_t ped[64];
        for (int i = 0; i < 64; i++) ped[i] = static_cast<uint8_t>(k[i] ^ 0x36);
        ic_.ekle(ped, 64);
        for (int i = 0; i < 64; i++) ped[i] = static_cast<uint8_t>(k[i] ^ 0x5C);
        dis_.ekle(ped, 64);
        sil(k, sizeof k);
        sil(ped, sizeof ped);
    }
    ~Hmac()
    {
        sil(&ic_, sizeof ic_);
        sil(&dis_, sizeof dis_);
    }
    void ekle(const void* veri, uint64_t boy) { ic_.ekle(veri, boy); }
    void bitir(uint8_t* cikti)
    {
        uint8_t ic[OZET_BOY];
        ic_.bitir(ic);
        dis_.ekle(ic, OZET_BOY);
        dis_.bitir(cikti);
        sil(ic, sizeof ic);
    }

private:
    Sha256Ham ic_, dis_;
};

inline void ozet(const void* veri, uint64_t boy, uint8_t* cikti)
{
    Sha256Ham h;
    h.ekle(veri, boy);
    h.bitir(cikti);
}

inline void hkdf_cikar(const uint8_t* tuz, uint64_t tuz_boy, const uint8_t* girdi, uint64_t girdi_boy, uint8_t* prk)
{
    Hmac h(tuz, tuz_boy);
    h.ekle(girdi, girdi_boy);
    h.bitir(prk);
}

inline bool hkdf_genislet(const uint8_t* prk, uint64_t prk_boy, const uint8_t* bilgi, uint64_t bilgi_boy, uint8_t* cikti, uint64_t boy)
{
    if (boy > 255 * OZET_BOY) return false;
    uint8_t t[OZET_BOY];
    uint64_t yazilan = 0;
    for (uint8_t sayac = 1; yazilan < boy; sayac++) {
        Hmac h(prk, prk_boy);
        if (sayac > 1) h.ekle(t, OZET_BOY);
        h.ekle(bilgi, bilgi_boy);
        h.ekle(&sayac, 1);
        h.bitir(t);
        for (uint32_t i = 0; i < OZET_BOY && yazilan < boy; i++) cikti[yazilan++] = t[i];
    }
    sil(t, sizeof t);
    return true;
}

inline bool hkdf_etiket(const uint8_t* sir, const char* etiket, const uint8_t* baglam, uint32_t baglam_boy, uint8_t* cikti, uint16_t boy)
{
    static constexpr char ON[] = "tls13 ";
    uint32_t etiket_boy = 0;
    while (etiket[etiket_boy]) {
        if (++etiket_boy > 255 - (sizeof ON - 1)) return false;
    }
    if (baglam_boy > 255) return false;
    uint8_t bilgi[2 + 1 + 255 + 1 + 255];
    uint32_t n = 0;
    bilgi[n++] = static_cast<uint8_t>(boy >> 8);
    bilgi[n++] = static_cast<uint8_t>(boy);
    bilgi[n++] = static_cast<uint8_t>(sizeof ON - 1 + etiket_boy);
    for (uint32_t i = 0; i < sizeof ON - 1; i++) bilgi[n++] = static_cast<uint8_t>(ON[i]);
    for (uint32_t i = 0; i < etiket_boy; i++) bilgi[n++] = static_cast<uint8_t>(etiket[i]);
    bilgi[n++] = static_cast<uint8_t>(baglam_boy);
    for (uint32_t i = 0; i < baglam_boy; i++) bilgi[n++] = baglam[i];
    return hkdf_genislet(sir, OZET_BOY, bilgi, n, cikti, boy);
}

}

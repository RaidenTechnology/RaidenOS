#pragma once
#include <stdint.h>
#include <stddef.h>
#include "../../user/rt/abi.hpp"

namespace fat32 {

constexpr uint64_t SEKTOR = 512;
constexpr uint64_t BIRIM_BOY = 768;
struct Aygit {
    void* baglam;
    bool (*oku)(void* baglam, uint64_t lba, uint8_t* hedef);
    bool (*yaz)(void* baglam, uint64_t lba, const uint8_t* kaynak);
    uint64_t sektor;
    bool salt;
};
struct Birim;
struct Girdi {
    uint64_t lba;
    uint32_t ilk_kume, boy, ofs, imlec_sira, imlec_kume;
    uint8_t dizin, salt;
    char ad[abi::AD_AZAMI];
    uint32_t zaman;
};

extern "C" {
size_t fat32_birim_boy();
size_t fat32_girdi_boy();
int fat32_bagla(Birim* b, const Aygit* a);
int fat32_bul(Birim* b, const char* yol, uint64_t n, Girdi* g);
int fat32_dizin_oku(Birim* b, const char* yol, uint64_t n, uint64_t sira, Girdi* g);
int fat32_olustur(Birim* b, const char* yol, uint64_t n, bool dizin, Girdi* g);
int fat32_sil(Birim* b, const char* yol, uint64_t n);
int fat32_adlandir(Birim* b, const char* yol, uint64_t n, const char* ad, uint64_t ad_n);
int fat32_tasi(Birim* b, const char* yol, uint64_t n, const char* hedef, uint64_t hedef_n);
int64_t fat32_oku(Birim* b, Girdi* g, uint64_t konum, uint8_t* hedef, uint64_t n);
int64_t fat32_ekle(Birim* b, Girdi* g, const uint8_t* kaynak, uint64_t n);
int fat32_kirp(Birim* b, Girdi* g);
int fat32_bicimle(const Aygit* a, uint32_t sek_kume);
}

void boylari_denetle();
void oz_sinama();

}

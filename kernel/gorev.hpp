#pragma once
#include <stdint.h>

namespace gorev {

using Islev = void (*)(void* arg);
void kur();
void ap_kur();
void bosta_bekle();
uint64_t olustur(const char* ad, Islev islev, void* arg);
uint64_t olustur_cekirdekte(const char* ad, Islev islev, void* arg, uint32_t sira);
bool vazgec();
bool uyu(uint64_t uyanma_tsc);
void durt(uint64_t kimlik);
void durt_oncelikli(uint64_t kimlik);
void tik();
void alan_kur(uint64_t kok);
void fpu_kur(void* alan);
bool yasiyor_mu(uint64_t kimlik);
const char* simdiki_ad();
uint64_t simdiki_kimlik();
uint64_t gecis_sayisi();
void oz_sinama();

}

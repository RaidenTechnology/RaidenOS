#pragma once
#include <stdint.h>
#include "../../boot/bootinfo.h"

namespace vmm {

constexpr uint64_t HHDM_TABAN = 0xFFFF800000000000;
inline uint64_t kayma = 0;
template <typename T>
T* fiz(uint64_t fiziksel) { return reinterpret_cast<T*>(fiziksel + kayma); }

enum : uint64_t {
    VAR            = 1ULL << 0,
    YAZILIR        = 1ULL << 1,
    KULLANICI      = 1ULL << 2,
    YAZ_BIRLESTIR  = 1ULL << 3,
    ONBELLEKSIZ    = 3ULL << 3,
    BUYUK          = 1ULL << 7,
    CALISTIRILAMAZ = 1ULL << 63,
};
constexpr uint64_t KULLANICI_UST = 0x00007FFFFFFFF000;
void kur(const BootInfo& bi);
bool cevir(uint64_t sanal, uint64_t& fiziksel, uint64_t& bayrak);
uint64_t tablo_sayisi();
void esle(uint64_t sanal, uint64_t fiziksel, uint64_t boyut, uint64_t bayrak);
uint64_t kaldir(uint64_t sanal);
uint64_t cekirdek_koku();
uint64_t alan_olustur();
bool alan_sayfa_ekle(uint64_t kok, uint64_t sanal, uint64_t bayrak, uint64_t& fiziksel);
bool alan_cevir(uint64_t kok, uint64_t sanal, uint64_t& fiziksel, uint64_t& bayrak);
void alan_yok_et(uint64_t kok);
uint64_t alan_sayfa_sayisi();

}

#pragma once
#include <stdint.h>
#include "../../user/rt/abi.hpp"

namespace dosya {

constexpr uint64_t DOSYA_AZAMI = 16ull * 1024 * 1024, TOPLAM_AZAMI = 64ull * 1024 * 1024;
long ac(const char* yol, uint64_t boy, uint64_t kip);
void kapat(int dugum, uint64_t kip);
long uzunluk(int dugum);
long oku(int dugum, uint64_t konum, uint8_t* hedef, uint64_t boy);
long yaz(int dugum, const uint8_t* kaynak, uint64_t boy);
long sil(const char* yol, uint64_t boy);
long adlandir(const char* yol, uint64_t boy, const char* ad, uint64_t ad_boy);
long tasi(const char* yol, uint64_t boy, const char* hedef, uint64_t hedef_boy);
long dizin_olustur(const char* yol, uint64_t boy);
long bilgi(const char* yol, uint64_t boy, abi::DizinGirdisi& g);
long dizin_oku(const char* yol, uint64_t boy, uint64_t sira, abi::DizinGirdisi& g);
void kur();
void oz_sinama();
void disk_bagla();
bool denetim_koru(const char* yol, uint64_t boy);
bool denetim_kaydi_mi(const char* yol, uint64_t boy);

}

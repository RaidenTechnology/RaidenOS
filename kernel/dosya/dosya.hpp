#pragma once

#include <stdint.h>
#include "../../user/rt/abi.hpp"

// RAM disk: açılışta imaja gömülü betikler salt okunur düğüm olur, kopyalanmaz; /veri
// yazılabilir, kapanınca gider. Bir dosyayı ya bir yazan ya da birçok okuyan tutar: bu
// sayede veri kopyalanırken kesme kapatmak gerekmez, yalnızca tablo korunur.
//
// Dönüşler: >= 0 başarı, negatif abi::Hata. Yollar mutlak; "." ve ".." yok.
namespace dosya {

constexpr uint64_t DOSYA_AZAMI = 16ull * 1024 * 1024, TOPLAM_AZAMI = 64ull * 1024 * 1024;

// Düğüm numarası döner; kapat ile aynı kiple bırakılır. Yetki denetimi çağıranda.
long ac(const char* yol, uint64_t boy, uint64_t kip);
void kapat(int dugum, uint64_t kip);
long uzunluk(int dugum);
long oku(int dugum, uint64_t konum, uint8_t* hedef, uint64_t boy);
long yaz(int dugum, const uint8_t* kaynak, uint64_t boy);   // dosyanın sonuna
long sil(const char* yol, uint64_t boy);
long dizin_olustur(const char* yol, uint64_t boy);
long bilgi(const char* yol, uint64_t boy, abi::DizinGirdisi& g);
long dizin_oku(const char* yol, uint64_t boy, uint64_t sira, abi::DizinGirdisi& g);   // 1 var, 0 bitti

void kur();
void oz_sinama();

// Disk FAT32 ise /disk altına bağlar; değilse dokunmaz. Kesmeler açık, disk kurulu olmalı.
void disk_bagla();

} // namespace dosya

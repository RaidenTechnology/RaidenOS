#pragma once

#include <stdint.h>

#include "../../boot/bootinfo.h"

// Fiziksel bellek ayırıcısı: 4 KiB'lık sayfaları dağıtır ve geri alır.
//
// Çekirdekteki her bellek (sayfa tabloları, yığınlar, heap, RaidenScript VM)
// en sonunda buradan gelir. Şimdilik bitmap; ileride buddy ayırıcıya dönecek,
// arayüz aynı kalacak.
//
// Açılış sırası iki adımlı, çünkü sayfa tabloları da buradan gelir:
//   pmm::kur()              yükleyicinin kimlik eşlemesiyle, yalnızca 4 GiB altı
//   vmm::kur()              tabloları bu sayfalardan kurar, HHDM'e geçer
//   pmm::ust_bellegi_ekle() 4 GiB üstündeki RAM'i de dağıtıma açar
//
// ayir/birak kesmeleri kapatarak çalışır (cpu::KesmesizBolge): önleyici
// zamanlayıcıya karşı güvenli, çok çekirdeğe karşı henüz değil.
namespace pmm {

constexpr uint64_t SAYFA = 4096;

// Bu UEFI bellek türü, çekirdeğin ayırıcıya verebileceği RAM mi?
bool kullanilabilir_mi(uint32_t efi_tipi);

void kur(const BootInfo& bi);
void ust_bellegi_ekle(const BootInfo& bi);

// Sıfırlanmamış bir sayfanın fiziksel adresi; bellek bittiyse 0.
// (0 güvenli bir işaret: ilk 1 MiB hiçbir zaman dağıtılmaz.)
uint64_t ayir();

// Hizasız, RAM dışı ya da zaten boş bir sayfa bırakmak panik sebebidir.
void birak(uint64_t fiziksel);

uint64_t bos_sayfa();
uint64_t yonetilen_sayfa();

// Bütün boş belleği ayırıp korunan bölgelere çarpmadığını doğrular, sonra
// hepsini geri bırakır. Kullanılabilirlik politikası yanlışsa burada yakalanır.
void oz_sinama(const BootInfo& bi);

} // namespace pmm

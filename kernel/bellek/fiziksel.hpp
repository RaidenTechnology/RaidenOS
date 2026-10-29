#pragma once

#include <stdint.h>

#include "../../boot/bootinfo.h"

// Fiziksel bellek ayırıcısı: 4 KiB'lık sayfaları dağıtır ve geri alır.
//
// Çekirdekteki her bellek (sayfa tabloları, yığınlar, heap, RaidenScript VM)
// en sonunda buradan gelir. Şimdilik bitmap; ileride buddy ayırıcıya dönecek,
// arayüz aynı kalacak.
//
// Sınırlar (bilinçli, sonraki adımlarda kalkacak):
//   - Yalnızca 4 GiB altını yönetir: çekirdek fiziksel belleğe yükleyicinin
//     kurduğu 0–4 GiB kimlik eşlemesiyle ulaşıyor.
//   - Kilit yok: tek çekirdek, kesmeler kapalı.
namespace pmm {

constexpr uint64_t SAYFA = 4096;

// Bu UEFI bellek türü, çekirdeğin ayırıcıya verebileceği RAM mi?
bool kullanilabilir_mi(uint32_t efi_tipi);

void kur(const BootInfo& bi);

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

#pragma once

#include <stdint.h>

// ELF64 yükleyici: statik bağlanmış x86-64 programını adres alanına yerleştirir.
//
// Dosya güvenilmez girdidir: disk gelince oradan okunacak. Her uzunluk ve adres
// taşmaya karşı denetlenir; W+X segment, alt yarı dışına taşan adres, ilk 64 KB'a
// (null) yerleşim, dinamik bağlama reddedilir.
namespace elf {

// Başarısızsa neden kısa bir açıklama. Yarım kalan eşlemeleri kaldırmak için
// çağıran alanı yıkar (vmm::alan_yok_et).
bool yukle(const uint8_t* veri, uint64_t boy, uint64_t kok, uint64_t& giris, const char*& neden);

// Elle kurulmuş geçerli ve bozuk dosyalarla sınar. Yanlışsa panik.
void oz_sinama();

} // namespace elf

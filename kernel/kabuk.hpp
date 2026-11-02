#pragma once

#include <stdint.h>

// Çekirdek içi küçük kabuk: terminale yazılan satırı komut olarak dener.
// Şimdilik geçici: kullanıcı modu ve RaidenScript gelince araçlar .rai olur.
namespace kabuk {

// Satır bilinen bir komutla başlıyorsa çalıştırır (görevi bloklayabilir, süresi
// sınırlıdır) ve true döner. Değilse hiçbir şey yazmadan false.
bool calistir(const uint32_t* satir, int uzunluk);

} // namespace kabuk

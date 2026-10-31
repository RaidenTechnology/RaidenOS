#pragma once

#include <stdint.h>

// COM1 (16550 UART). Çekirdeğin ilk ve en güvenilir çıktı kanalı:
// ekran sürücüsü çökse bile buradan konuşabiliriz.
namespace seri {

void baslat();
void yaz(char c);
void yaz(const char* s);
void yaz_sayi(uint64_t n);
void yaz_hex(uint64_t n);

// Unicode kod noktasını UTF-8 baytları olarak yazar (ğ → C4 9F).
void yaz_utf8(uint32_t kod_noktasi);

} // namespace seri

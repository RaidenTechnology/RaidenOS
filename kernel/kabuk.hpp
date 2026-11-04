#pragma once

#include <stdint.h>

// Çekirdek içi küçük kabuk: terminale yazılan satırı komut olarak dener.
// Yerleşik olmayan komut /bin'deki .rai araçlarına düşer.
namespace kabuk {

// Kod noktası olarak en uzun satır. Her harf dört bayt olsa da ön plan girdisine ve
// sürecin argüman sayfasına sığar.
constexpr int SATIR_AZAMI = 512;

// Satır bilinen bir komutla başlıyorsa çalıştırır (görevi bloklayabilir, süresi
// sınırlıdır) ve true döner. Değilse hiçbir şey yazmadan false.
bool calistir(const uint32_t* satir, int uzunluk);

// Kod noktasını yazar, bayt sayısını döner; h en az 4 bayt.
uint32_t utf8_yaz(uint32_t k, char* h);

} // namespace kabuk

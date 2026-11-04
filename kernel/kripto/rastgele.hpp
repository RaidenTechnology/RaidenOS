#pragma once
// Çekirdeğin rastgele üreteci: ChaCha20, her istekte anahtarı yenilenir (eski çıktılar
// sonradan geri hesaplanamaz). Tohum RDSEED ya da RDRAND'dan gelir; ikisi de yoksa ya da
// çıktıları bozuksa yalnızca zamanlama kalır ve kaynak Zayif olarak bildirilir.

#include <stdint.h>

namespace rastgele {

// Sayılar abi.hpp'deki RASTGELE_* ile aynı.
enum class Kaynak : uint8_t { Zayif = 0, Rdrand = 1, Rdseed = 2 };

void kur();
void doldur(void* hedef, uint64_t boy);
uint32_t u32();
Kaynak kaynak();

// Kesme anı gibi tahmini güç bir değeri havuza katar; kesme içinden çağrılabilir.
void olay(uint64_t deger);

// Bilinen vektörler ve sınırlar. Yanlışsa panik.
void oz_sinama();

} // namespace rastgele

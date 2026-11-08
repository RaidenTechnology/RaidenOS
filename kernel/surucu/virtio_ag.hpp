#pragma once
#include <stdint.h>

namespace virtio_ag {

using Alici = void (*)(const uint8_t* cerceve, uint32_t uzunluk);
struct Sayac {
    uint64_t alinan, alinan_bayt, gonderilen, gonderilen_bayt, dusen;
};
bool kur();
bool var_mi();
const uint8_t* mac();
void alici_kur(Alici a);

using Izleyici = void (*)(bool giden, const uint8_t* cerceve, uint32_t uzunluk);
void izleyici_kur(Izleyici i);
bool gonder(const void* cerceve, uint32_t uzunluk);
Sayac sayac();
uint64_t son_kesme_tsc();
void oz_sinama();

}

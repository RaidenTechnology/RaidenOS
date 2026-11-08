#pragma once
#include <stdint.h>

namespace virtio_disk {

constexpr uint32_t SEKTOR = 512;
bool kur();
bool var_mi();
uint64_t sektor_sayisi();
bool salt_okunur();
bool oku(uint64_t lba, uint32_t adet, void* hedef);
bool yaz(uint64_t lba, uint32_t adet, const void* kaynak);
bool bosalt();
void oz_sinama();

}

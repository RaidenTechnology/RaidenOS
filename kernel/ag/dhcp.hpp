#pragma once
#include <stdint.h>

namespace dhcp {

void kur();
void gelen(uint32_t kaynak, uint32_t hedef, const uint8_t* kesim, uint32_t n);
void durum_yaz();
void oz_sinama();

}

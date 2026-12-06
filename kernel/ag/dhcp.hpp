#pragma once
#include <stdint.h>

namespace dhcp {

void kur();
void gelen(uint32_t kaynak, uint32_t hedef, const uint8_t* kesim, uint32_t n);
struct KiraDurumu {
    bool var;
    uint32_t sunucu;
    uint64_t kalan_s;
};
KiraDurumu kira_durumu();
void oz_sinama();

}

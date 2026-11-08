#pragma once
#include <stdint.h>

namespace yetki {

bool root_mu();
bool parola_sina(const void* parola, uint32_t boy, bool gecerli);
void root_birak();
uint32_t ceza_ms();
bool varsayilan_parola();
void sil(void* hedef, uint32_t boy);
void oz_sinama();

}

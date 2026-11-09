#pragma once
#include <stdint.h>
#include "../../boot/bootinfo.h"

namespace gosteri {

void ekrani_devral(const BootFramebuffer& ekran, bool paket_paneli);
void baslat();
void paket_ekle(bool giden, const char* ozet);
void kalp_atisi(bool yanik);
void imlec_yaz();
uint64_t adim(int i);
void durum(uint64_t gecis_sayisi, uint64_t simdi_ms);

}

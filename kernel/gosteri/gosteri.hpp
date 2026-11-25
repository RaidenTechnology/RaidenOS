#pragma once
#include <stdint.h>
#include "../../boot/bootinfo.h"

namespace gosteri {

void ekrani_devral(const BootFramebuffer& ekran, bool paket_paneli);
void baslat();
void paket_ekle(bool giden, const char* ozet);
void kalp_atisi(bool yanik);
void yuzeye_harf(uint32_t* hedef, uint32_t adim, uint32_t x, uint32_t y, uint32_t kod, uint32_t on, uint32_t zemin);
uint32_t yuzeye_yaz(uint32_t* hedef, uint32_t adim, uint32_t x, uint32_t y, const char* metin, uint32_t on, uint32_t zemin, uint32_t sinir);
uint64_t adim(int i);
void yazi_oz_sinama();
void durum(uint64_t gecis_sayisi, uint64_t simdi_ms);

}

#pragma once
#include <stdint.h>
#include "../../boot/bootinfo.h"

namespace pmm {

constexpr uint64_t SAYFA = 4096;
constexpr unsigned AZAMI_DERECE = 10;
bool kullanilabilir_mi(uint32_t efi_tipi);
void kur(const BootInfo& bi);
void ust_bellegi_ekle(const BootInfo& bi);
uint64_t ayir(unsigned derece = 0);
void birak(uint64_t fiziksel);
uint64_t bos_sayfa();
uint64_t yonetilen_sayfa();
void oz_sinama(const BootInfo& bi);
void acpi_geri_kazan(const BootInfo& bi);

}

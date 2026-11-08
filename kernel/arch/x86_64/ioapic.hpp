#pragma once
#include <stdint.h>

namespace ioapic {

void kur();
void isa_ac(uint8_t irq);
void isa_maskele(uint8_t irq);
void oz_sinama();

}

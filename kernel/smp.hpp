#pragma once
#include <stdint.h>
#include "../boot/bootinfo.h"

namespace smp {

void kur(const BootInfo& bi);
int ayakta();
void oz_sinama();

}

#pragma once
#include "../boot/bootinfo.h"
#include "arch/x86_64/kesme.hpp"

namespace cokme {

void ekran_ayarla(const BootFramebuffer& ekran);
const char* istisna_adi(uint64_t vektor);
[[noreturn]] void istisna(const kesme::Cerceve& c);
[[noreturn]] void panik(const char* neden);

}

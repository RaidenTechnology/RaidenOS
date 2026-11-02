#pragma once

#include "../boot/bootinfo.h"
#include "arch/x86_64/kesme.hpp"

// Çekirdeğin "son sözü". Kurtarılamaz bir hata olduğunda ne olduğunu,
// nerede olduğunu ve oraya hangi çağrı zinciriyle gelindiğini seri porta
// döker, ekranı kırmızıya boyar ve makineyi durdurur.
//
// Seri çıktıdaki "iz #N 0x..." satırlarını tools/boot-testi.ps1 host
// tarafında llvm-symbolizer ile işlev adı ve dosya:satır'a çevirir.
namespace cokme {

// Ekran bilinirse çökmede görsel uyarı da verilir; bilinmezse yalnızca seri.
void ekran_ayarla(const BootFramebuffer& ekran);

const char* istisna_adi(uint64_t vektor);

[[noreturn]] void istisna(const kesme::Cerceve& c);
[[noreturn]] void panik(const char* neden);

} // namespace cokme

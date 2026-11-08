#pragma once
#include <stdint.h>

namespace udp {

constexpr int YUVA_AZAMI = 8;
constexpr uint32_t VERI_AZAMI = 1472;
enum class Sonuc { Tamam, AdresYok, AgYok, Gecersiz };
int ac(uint32_t uzak_ip, uint16_t uzak_port);
Sonuc gonder(int t, const void* veri, uint32_t boy);
bool al(int t, void* hedef, uint32_t boy, uint32_t& gelen);
void kapat(int t);
void gelen_kesim(uint32_t kaynak, const uint8_t* kesim, uint32_t boy);
void oz_sinama();

}

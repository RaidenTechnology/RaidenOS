#pragma once
#include <stdint.h>

namespace tcp {

enum class Sonuc { Tamam, Reddedildi, ZamanAsimi, AdresYok, AgYok, Dolu, Kapali, Iptal };
Sonuc bagla(uint32_t ip, uint16_t port, int& t);
Sonuc gonder(int t, const void* veri, uint32_t boy);

constexpr int32_t OKU_ZAMAN_ASIMI = -1, OKU_KOPTU = -2;
int32_t oku(int t, void* hedef, uint32_t boy, uint32_t zaman_asimi_ms);
void kapat(int t);
void birak(int t);

constexpr int DINLEYICI_AZAMI = 4;
struct Uc {
    uint32_t ip;
    uint16_t port;
};
Sonuc dinle(uint16_t port, int& d);
Sonuc kabul(int d, int& t, uint32_t zaman_asimi_ms, Uc* uc = nullptr);
void dinlemeyi_kapat(int d);

enum class PortDurumu { Acik, Kapali, Suzgecli };
struct TaramaOzeti {
    uint32_t acik, kapali, suzgecli;
};
using TaramaBildirimi = void (*)(void* baglam, uint16_t port, PortDurumu durum);
Sonuc tara(uint32_t hedef, uint16_t bas, uint16_t son, TaramaBildirimi bildirim, void* baglam, TaramaOzeti& ozet, const volatile bool* iptal = nullptr);
void al(uint32_t kaynak, const uint8_t* kesim, uint32_t boy);
void oz_sinama();

}

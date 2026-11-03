#pragma once

#include <stdint.h>

// UDP istemcisi: her yuva tek karşı uçla eşleşir. Başka adresten ya da porttan gelen
// paket sürece hiç ulaşmaz; DNS gibi soru-cevap işlerinde sahte cevabın ilk engeli bu.
// Dinleme ve yayın yok. Kuyruk dolunca gelen atılır: UDP zaten kayıp bilir.
//
// Yerel port TSC'den türer, tahmin edilebilir: çekirdekte henüz kriptografik üreteç yok.
namespace udp {

constexpr int YUVA_AZAMI = 8;
constexpr uint32_t VERI_AZAMI = 1472;       // 1500 - IP - UDP; parçalama yok

enum class Sonuc { Tamam, AdresYok, AgYok, Gecersiz };

// Tanıtıcı; boş yuva yoksa -1. Ağa çıkmaz, kart yokken de açılır.
int ac(uint32_t uzak_ip, uint16_t uzak_port);

// Hedef ARP tablosunda yoksa sorar, görevi uyutarak bekler. Alım görevinden çağrılmaz.
Sonuc gonder(int t, const void* veri, uint32_t boy);

// Kuyruktaki en eski paket: boy baytını geçen kısmı atılır. Kuyruk boşsa false; bloklamaz.
bool al(int t, void* hedef, uint32_t boy, uint32_t& gelen);

// Bloklamaz; sahibi ölen süreç için de güvenli. t bundan sonra geçersiz.
void kapat(int t);

// IP katmanından: bize gelmiş bir UDP kesimi (başlık + veri), henüz denetlenmemiş.
void gelen_kesim(uint32_t kaynak, const uint8_t* kesim, uint32_t boy);

// Kartsız, elle kurulmuş kesimlerle sınar. Yanlışsa panik.
void oz_sinama();

} // namespace udp

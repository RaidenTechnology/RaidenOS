#pragma once
#include <stdint.h>

namespace ag {

constexpr uint32_t ip_adresi(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    return static_cast<uint32_t>(a) << 24 | static_cast<uint32_t>(b) << 16 | static_cast<uint32_t>(c) << 8 | d;
}
void kur();
bool hazir();

enum class PingSonucu { Cevap, ZamanAsimi, AdresYok, AgYok, Mesgul, Iptal };
struct Ping {
    PingSonucu sonuc;
    uint64_t sure_us;
    uint8_t ttl;
};
struct Ayar {
    uint32_t ip, maske, gecit, dns;
};
void ayar_koy(const Ayar& a);
Ayar ayar();
uint32_t bizim_ip();
const uint8_t* mac();
uint32_t onek_boyu(uint32_t maske);
bool yerel_mi(uint32_t ip);
bool tarama_izinli(uint32_t ip);
bool adres_coz(uint32_t hedef);
bool ip_gonder(uint32_t hedef, uint8_t proto, const void* yuk, uint32_t boy);
bool yayin_gonder(uint8_t proto, const void* yuk, uint32_t boy);
uint16_t saglama_sozde(uint32_t kaynak, uint32_t hedef, uint8_t proto, const uint8_t* p, uint32_t n);
Ping ping(uint32_t hedef, uint16_t sira, uint32_t zaman_asimi_ms, const volatile bool* iptal = nullptr);
void ip_yaz(uint32_t ip);
constexpr uint32_t ARP_GIRDI = 16;
struct ArpKaydi {
    uint32_t ip;
    uint8_t mac[6];
};
uint32_t arp_listele(ArpKaydi* hedef, uint32_t azami);
void oz_sinama();

}

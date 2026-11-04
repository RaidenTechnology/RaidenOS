#pragma once

#include <stdint.h>

// Ağ yığını: Ethernet üstünde ARP, IPv4 ve ICMP. Adres DHCP'den gelir (dhcp.hpp);
// gelene dek makinenin adresi yoktur ve IP gönderilemez.
//
// Gelen çerçeve güvenilmezdir: her uzunluk ve sağlama toplamı denetlenir,
// tutarsız olan sessizce atılır. Parçalanmış IP şimdilik kabul edilmez.
// ARP tablosuna yalnızca kendi sorduğumuzun cevabı ve bize yöneltilmiş soru
// girer; istenmemiş cevap (ARP zehirlemesinin en kolay yolu) yok sayılır.
//
// IP adresleri makine sırasında uint32_t: 10.0.2.15 == 0x0A00020F.
namespace ag {

constexpr uint32_t ip_adresi(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    return static_cast<uint32_t>(a) << 24 | static_cast<uint32_t>(b) << 16 | static_cast<uint32_t>(c) << 8 | d;
}

// virtio_ag::kur() ve onun öz sınamasından sonra. Kart yoksa etkisizdir.
void kur();
bool hazir();

enum class PingSonucu { Cevap, ZamanAsimi, AdresYok, AgYok };

struct Ping {
    PingSonucu sonuc;
    uint64_t sure_us;
    uint8_t ttl;
};

struct Ayar {
    uint32_t ip, maske, gecit, dns;         // 0: yok
};

// DHCP'den: adres değişince ARP tablosu boşalır, eski ağın kayıtları kalmasın.
void ayar_koy(const Ayar& a);
Ayar ayar();

uint32_t bizim_ip();
const uint8_t* mac();
uint32_t onek_boyu(uint32_t maske);

// Bizimle aynı alt ağda mı. Adres yokken hiçbir şey yerel değildir.
bool yerel_mi(uint32_t ip);

// Tarama için yerel ağ: alt ağımız, en çok /16. Ağın verdiği maske güvenilmez, geniş bir
// maske tarayıcıyı yerel ağın dışına çıkarmasın.
bool tarama_izinli(uint32_t ip);

// Hedefe giden ilk sıçramanın MAC'ini ARP tablosuna getirir; gerekirse sorar ve
// görevi uyutarak bekler. Alım görevinden çağrılmaz.
bool adres_coz(uint32_t hedef);

// IPv4 paketi gönderir. Sonraki sıçrama ARP tablosunda yoksa false; bloklamaz,
// alım görevinden de çağrılır.
bool ip_gonder(uint32_t hedef, uint8_t proto, const void* yuk, uint32_t boy);

// Bu ağdaki herkese: 255.255.255.255, yayın MAC'i. Adres yokken de gider (kaynak 0.0.0.0).
bool yayin_gonder(uint8_t proto, const void* yuk, uint32_t boy);

// Sözde başlıklı internet sağlaması (TCP). Doğru bir kesimde 0.
uint16_t saglama_sozde(uint32_t kaynak, uint32_t hedef, uint8_t proto, const uint8_t* p, uint32_t n);

// Yankı isteği gönderir, cevabı bekler (görevi uyutarak; işlemci başkalarına
// kalır). Aynı anda tek ping: yalnızca kabuk görevinden çağrılır.
Ping ping(uint32_t hedef, uint16_t sira, uint32_t zaman_asimi_ms);

// "10.0.2.2" → adres. Tam dört sayı, 0-255; değilse false.
bool ip_coz(const char* s, uint32_t& ip);
void ip_yaz(uint32_t ip);

// Adresleri, ARP tablosunu ve kart sayaçlarını seriye yazar.
void durum_yaz();

// Gerçek kartı kullanmadan, elle kurulmuş çerçevelerle cevap ve reddetme
// yollarını sınar. Yanlışsa panik. kur()'dan önce çağrılır.
void oz_sinama();

} // namespace ag

#pragma once

#include <stdint.h>

// Paket özetleri: Ethernet çerçevesinden tek satırlık metin (ARP, IPv4, ICMP,
// TCP, UDP). Ekrandaki paket panelini besler.
//
// Çerçeve ağdan gelir, yani güvenilmez: her alan okunmadan önce uzunluğu
// denetlenir; kısa ya da tutarsız çerçeve "bozuk" diye özetlenir, taşma olmaz.
namespace paket {

// Özeti s'ye yazar (UTF-8, sonu 0, boy'a sığacak kadar).
void ozetle(const uint8_t* cerceve, uint32_t uzunluk, char* s, uint32_t boy);

// Ağ kartının izleme noktasına bağlanır: her giden ve gelen çerçevenin özeti
// gosteri::paket_ekle'ye gider. Kart yoksa etkisizdir.
void izle();

// Elle kurulmuş çerçevelerle (kısa ve bozuk olanlar dahil) ozetle'yi sınar.
void oz_sinama();

} // namespace paket

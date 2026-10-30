#pragma once

#include <stdint.h>

#include "../arch/x86_64/io.hpp"

// 8254 PIT (programlanabilir aralık zamanlayıcısı). Kesme kaynağı olarak
// kullanmıyoruz; yalnızca frekansı her makinede aynı olan bir cetvel:
// APIC zamanlayıcısının ve TSC'nin hızını bununla ölçüyoruz.
//
// Kanal 2 kullanılır: çıkışı kesme denetleyicisine değil hoparlör kapısına
// bağlı ve 0x61 portundan okunabilir. Kanal 0'a (eski IRQ0) dokunmuyoruz.
namespace pit {

constexpr uint32_t FREKANS = 1193182;    // Hz; orijinal IBM PC kristali / 12

// Tek atışlık geri sayımı başlatır. 16 bit sayaç: en fazla ~54 ms.
inline void geri_say(uint32_t mikrosaniye)
{
    const uint32_t sayac = static_cast<uint32_t>(static_cast<uint64_t>(FREKANS) * mikrosaniye / 1000000);
    // Kapı (bit 0) açık, hoparlör (bit 1) kapalı.
    io::outb(0x61, static_cast<uint8_t>((io::inb(0x61) & ~0x02) | 0x01));
    // Kanal 2, önce düşük sonra yüksek bayt, kip 0 (sayınca çıkış yükselir), ikili.
    io::outb(0x43, 0xB0);
    io::outb(0x42, static_cast<uint8_t>(sayac));
    io::outb(0x42, static_cast<uint8_t>(sayac >> 8));
}

// Kip 0'da çıkış, sayaç sıfıra varınca 1 olur; 0x61'in 5. bitinden okunur.
inline bool bitti() { return io::inb(0x61) & 0x20; }

} // namespace pit

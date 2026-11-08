#pragma once
#include <stdint.h>
#include "../arch/x86_64/io.hpp"

namespace pit {

constexpr uint32_t FREKANS = 1193182;
inline void geri_say(uint32_t mikrosaniye)
{
    const uint32_t sayac = static_cast<uint32_t>(static_cast<uint64_t>(FREKANS) * mikrosaniye / 1000000);
    io::outb(0x61, static_cast<uint8_t>((io::inb(0x61) & ~0x02) | 0x01));
    io::outb(0x43, 0xB0);
    io::outb(0x42, static_cast<uint8_t>(sayac));
    io::outb(0x42, static_cast<uint8_t>(sayac >> 8));
}
inline bool bitti() { return io::inb(0x61) & 0x20; }

}

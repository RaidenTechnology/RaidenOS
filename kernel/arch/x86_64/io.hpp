#pragma once

#include <stdint.h>

// x86 G/Ç portları. Seri port, PIC, PIT, PS/2 gibi eski aygıtlar
// bellek yerine bu ayrı 64 KiB'lık adres alanında yaşar.
namespace io {

inline void outb(uint16_t port, uint8_t deger)
{
    __asm__ volatile("outb %0, %1" : : "a"(deger), "Nd"(port));
}

inline uint8_t inb(uint16_t port)
{
    uint8_t deger;
    __asm__ volatile("inb %1, %0" : "=a"(deger) : "Nd"(port));
    return deger;
}

inline void outw(uint16_t port, uint16_t deger)
{
    __asm__ volatile("outw %0, %1" : : "a"(deger), "Nd"(port));
}

inline void outl(uint16_t port, uint32_t deger)
{
    __asm__ volatile("outl %0, %1" : : "a"(deger), "Nd"(port));
}

inline uint32_t inl(uint16_t port)
{
    uint32_t deger;
    __asm__ volatile("inl %1, %0" : "=a"(deger) : "Nd"(port));
    return deger;
}

[[noreturn]] inline void durdur()
{
    for (;;) __asm__ volatile("cli; hlt");
}

} // namespace io

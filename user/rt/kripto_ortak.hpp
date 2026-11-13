#pragma once
#include <stdint.h>

namespace kripto {

inline void sil(void* p, uint64_t boy)
{
    volatile uint8_t* b = static_cast<volatile uint8_t*>(p);
    for (uint64_t i = 0; i < boy; i++) b[i] = 0;
}

inline bool esit(const uint8_t* a, const uint8_t* b, uint64_t boy)
{
    uint8_t fark = 0;
    for (uint64_t i = 0; i < boy; i++) fark |= static_cast<uint8_t>(a[i] ^ b[i]);
    return fark == 0;
}

inline uint32_t oku32(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 | static_cast<uint32_t>(p[3]) << 24;
}

inline uint64_t oku64(const uint8_t* p) { return static_cast<uint64_t>(oku32(p)) | static_cast<uint64_t>(oku32(p + 4)) << 32; }

inline void yaz32(uint8_t* p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

inline void yaz64(uint8_t* p, uint64_t v)
{
    for (int i = 0; i < 8; i++) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

}

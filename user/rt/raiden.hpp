#pragma once

#include <stdint.h>

// Kullanıcı programlarının çekirdekle konuştuğu tek yer. Numaralar ve hata kodları
// kernel/surec/surec.cpp ile aynı olmalı.
namespace raiden {

constexpr long HATA_ADRES = -14, HATA_DEGER = -22, HATA_CAGRI = -38;

inline long cagri(long no, uint64_t a = 0, uint64_t b = 0)
{
    // Çekirdek rdi, rsi, rdx, r8-r10'u sıfırlar; rcx ve r11'i işlemci bozar.
    long sonuc = no;
    __asm__ volatile("syscall" : "+a"(sonuc), "+D"(a), "+S"(b) : : "rcx", "r11", "rdx", "r8", "r9", "r10", "memory");
    return sonuc;
}

[[noreturn]] inline void cikis(long kod)
{
    cagri(0, static_cast<uint64_t>(kod));
    __builtin_unreachable();
}

inline long yaz(const void* veri, uint64_t boy) { return cagri(1, reinterpret_cast<uint64_t>(veri), boy); }
inline long uyu(uint64_t ms) { return cagri(2, ms); }
inline uint64_t saat_ms() { return static_cast<uint64_t>(cagri(3)); }
inline uint64_t kimlik() { return static_cast<uint64_t>(cagri(4)); }

inline uint64_t uzunluk(const char* s)
{
    uint64_t n = 0;
    while (s[n]) n++;
    return n;
}

inline bool ayni(const char* a, const char* b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

inline void yaz(const char* s) { yaz(s, uzunluk(s)); }

inline void yaz_sayi(uint64_t d)
{
    char b[20];
    int n = 0;
    do {
        b[n++] = static_cast<char>('0' + d % 10);
        d /= 10;
    } while (d);
    char t[20];
    for (int i = 0; i < n; i++) t[i] = b[n - 1 - i];
    yaz(t, static_cast<uint64_t>(n));
}

} // namespace raiden

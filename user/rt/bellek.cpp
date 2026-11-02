// Derleyici yapı kopyalamak için bunları çağırabilir. rep ile: döngü yazılsaydı
// derleyici döngüyü yine memset çağrısına çevirip sonsuz özyineleme kurabilirdi.
#include <stddef.h>

extern "C" void* memset(void* h, int d, size_t n)
{
    void* s = h;
    __asm__ volatile("rep stosb" : "+D"(h), "+c"(n) : "a"(d) : "memory");
    return s;
}

extern "C" void* memcpy(void* h, const void* k, size_t n)
{
    void* s = h;
    __asm__ volatile("rep movsb" : "+D"(h), "+S"(k), "+c"(n) : : "memory");
    return s;
}

// Hedef kaynağın üstünde örtüşüyorsa geriye doğru; DF'yi işi bitince geri alır.
extern "C" void* memmove(void* h, const void* k, size_t n)
{
    const auto hedef = reinterpret_cast<unsigned long>(h), kaynak = reinterpret_cast<unsigned long>(k);
    if (hedef <= kaynak || kaynak + n <= hedef) return memcpy(h, k, n);
    if (!n) return h;
    char* hs = static_cast<char*>(h) + n - 1;
    const char* ks = static_cast<const char*>(k) + n - 1;
    __asm__ volatile("std\n\trep movsb\n\tcld" : "+D"(hs), "+S"(ks), "+c"(n) : : "memory", "cc");
    return h;
}

extern "C" int memcmp(const void* a, const void* b, size_t n)
{
    const auto* x = static_cast<const volatile unsigned char*>(a);
    const auto* y = static_cast<const volatile unsigned char*>(b);
    for (size_t i = 0; i < n; i++)
        if (x[i] != y[i]) return x[i] < y[i] ? -1 : 1;
    return 0;
}

extern "C" size_t strlen(const char* s)
{
    const volatile char* p = s;
    while (*p) p++;
    return static_cast<size_t>(p - s);
}

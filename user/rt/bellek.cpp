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

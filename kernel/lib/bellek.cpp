#include <stddef.h>
#include <stdint.h>

extern "C" {

void* memset(void* hedef, int deger, size_t n)
{
    void* p = hedef;
    asm volatile("rep stosb" : "+D"(p), "+c"(n) : "a"(deger) : "memory");
    return hedef;
}
void* memcpy(void* __restrict hedef, const void* __restrict kaynak, size_t n)
{
    void* p = hedef;
    const void* q = kaynak;
    asm volatile("rep movsb" : "+D"(p), "+S"(q), "+c"(n) : : "memory");
    return hedef;
}
void* memmove(void* hedef, const void* kaynak, size_t n)
{
    auto* p = static_cast<uint8_t*>(hedef);
    const auto* q = static_cast<const uint8_t*>(kaynak);
    if (p < q) {
        while (n--) *p++ = *q++;
    } else {
        p += n;
        q += n;
        while (n--) *--p = *--q;
    }
    return hedef;
}
int memcmp(const void* a, const void* b, size_t n)
{
    const auto* x = static_cast<const uint8_t*>(a);
    const auto* y = static_cast<const uint8_t*>(b);
    for (; n; n--, x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}

}

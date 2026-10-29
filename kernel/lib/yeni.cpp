// C++'ın new/delete işleçleri çekirdek öbeğine bağlanır.
// Çekirdekte istisna yok: bellek bitince std::bad_alloc yerine panik.

#include <stddef.h>

#include "../bellek/obek.hpp"
#include "../cokme.hpp"

void* operator new(size_t boyut)
{
    void* p = obek::ayir(boyut);
    if (!p) cokme::panik("new: bellek bitti");
    return p;
}

void* operator new[](size_t boyut) { return operator new(boyut); }

void operator delete(void* p) noexcept { obek::birak(p); }
void operator delete[](void* p) noexcept { obek::birak(p); }

// Derleyici boyutu bildiğinde bunları çağırır; öbek boyutu başlıktan bilir.
void operator delete(void* p, size_t) noexcept { obek::birak(p); }
void operator delete[](void* p, size_t) noexcept { obek::birak(p); }

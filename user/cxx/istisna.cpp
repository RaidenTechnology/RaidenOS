// C++ istisna çalışma zamanı: __cxa_* ve kişilik işlevi (Itanium C++ ABI, 15. ve 1.
// düzey). Süreç tek iş parçacıklı: "şu an yakalanan" listesi tek bir globaldir.
#include <exception>
#include <new>
#include <stddef.h>
#include <typeinfo>

#include "../rt/raiden.hpp"
#include "cozucu.hpp"
#include "tur_ic.hpp"

using namespace cozucu;

extern "C" Kod _Unwind_RaiseException(IstisnaBasligi*);
extern "C" [[noreturn]] void _Unwind_Resume(IstisnaBasligi*);

namespace {

constexpr uint64_t BIZIM = 0x524149444E4F5300;     // "RAIDNOS\0": yabancı istisna olmaz

struct Istisna {
    const std::type_info* tur;
    void (*yikici)(void*);
    Istisna* sonraki;           // yakalanan iç içe istisnalar
    int yakalayan;              // eksiyse yeniden fırlatılıyor
    int secici;                 // arama aşamasının buldukları: temizlikte yeniden hesaplanmaz
    uint64_t atlama;
    void* ayarli;
    IstisnaBasligi baslik;
};
static_assert(sizeof(Istisna) % 16 == 0, "nesne 16'ya hizalı olmalı");

Istisna* yakalanan = nullptr;
unsigned yakalanmamis = 0;

Istisna* istisna_of(IstisnaBasligi* b)
{
    return reinterpret_cast<Istisna*>(reinterpret_cast<char*>(b) - offsetof(Istisna, baslik));
}

void* nesne_of(Istisna* i) { return i + 1; }

// LSDA değeri. Sıfır "yok" demektir: göreli kodlamada da sıfır kalır.
uint64_t kodlu(const uint8_t*& p, uint8_t kod)
{
    if (kod == 0xFF) return 0;
    const uint8_t* konum = p;
    uint64_t d = 0;
    switch (kod & 0x0F) {
    case 0x00:
    case 0x04: d = ham_oku<uint64_t>(p); break;
    case 0x01: d = uleb(p); break;
    case 0x02: d = ham_oku<uint16_t>(p); break;
    case 0x03: d = ham_oku<uint32_t>(p); break;
    case 0x09: d = static_cast<uint64_t>(sleb(p)); break;
    case 0x0A: d = static_cast<uint64_t>(static_cast<int64_t>(ham_oku<int16_t>(p))); break;
    case 0x0B: d = static_cast<uint64_t>(static_cast<int64_t>(ham_oku<int32_t>(p))); break;
    case 0x0C: d = ham_oku<uint64_t>(p); break;
    default: std::terminate();
    }
    if (!d) return 0;
    if ((kod & 0x70) == 0x10) d += reinterpret_cast<uint64_t>(konum);
    else if (kod & 0x70) std::terminate();
    if (kod & 0x80) d = *reinterpret_cast<const uint64_t*>(d);
    return d;
}

uint64_t kod_boyu(uint8_t kod)
{
    switch (kod & 0x07) {
    case 0x00:
    case 0x04: return 8;
    case 0x02: return 2;
    case 0x03: return 4;
    default: std::terminate();      // tür tablosunda değişken boylu kodlama olmaz
    }
}

const std::type_info* tur_oku(const uint8_t* tablo, int64_t indeks, uint8_t kod)
{
    const uint8_t* p = tablo - static_cast<uint64_t>(indeks) * kod_boyu(kod);
    return reinterpret_cast<const std::type_info*>(kodlu(p, kod));
}

// Bu tür bu yakalayıcıya uyuyor mu? Uyarsa nesne, yakalayıcının göreceği adres olur.
bool uyar(const std::type_info* yakalayan_tur, Istisna* i, void*& nesne)
{
    nesne = nesne_of(i);
    if (__raiden_tur::isaretci_mi(i->tur)) nesne = *static_cast<void**>(nesne);
    return !yakalayan_tur || __raiden_tur::esle(yakalayan_tur, i->tur, nesne);
}

} // namespace

extern "C" Kod __gxx_personality_v0(int surum, int eylem, uint64_t, IstisnaBasligi* b, Baglam* c)
{
    if (surum != 1 || !b || !c) return KOD_HATA;
    Istisna* i = istisna_of(b);

    // Arama aşaması bu çerçeveyi seçtiyse sonuç bellidir.
    if (eylem & EYLEM_YAKALAYICI_CERCEVESI) {
        c->y[RAX] = reinterpret_cast<uint64_t>(b);
        c->y[RDX] = static_cast<uint64_t>(static_cast<int64_t>(i->secici));
        c->y[RIP] = i->atlama;
        return KOD_KUR;
    }

    const uint8_t* p = c->lsda;
    if (!p) return KOD_DEVAM;

    const uint8_t lp_kod = *p++;
    uint64_t lp_taban = c->islev_bas;
    if (lp_kod != 0xFF) lp_taban = kodlu(p, lp_kod);

    const uint8_t tur_kod = *p++;
    const uint8_t* tur_tablosu = nullptr;
    if (tur_kod != 0xFF) {
        const uint64_t ofs = uleb(p);
        tur_tablosu = p + ofs;
    }
    const uint8_t cs_kod = *p++;
    const uint64_t cs_boy = uleb(p);
    const uint8_t* cs_son = p + cs_boy;
    const uint8_t* eylem_tablosu = cs_son;

    const uint64_t pc = c->y[RIP] - 1 - c->islev_bas;
    while (p < cs_son) {
        const uint64_t bas = kodlu(p, cs_kod), boy = kodlu(p, cs_kod), lp = kodlu(p, cs_kod), ey = uleb(p);
        if (pc < bas) break;    // tablo sıralı
        if (pc >= bas + boy) continue;

        if (!lp) return KOD_DEVAM;
        const uint64_t atlama = lp_taban + lp;
        if (!ey) {
            // Yalnızca temizlik: yakalamaz, ikinci aşamada çalışır.
            if (eylem & EYLEM_ARA) return KOD_DEVAM;
            c->y[RAX] = reinterpret_cast<uint64_t>(b);
            c->y[RDX] = 0;
            c->y[RIP] = atlama;
            return KOD_KUR;
        }

        const uint8_t* a = eylem_tablosu + (ey - 1);
        bool temizlik_var = false;
        for (;;) {
            const int64_t filtre = sleb(a);
            const uint8_t* sonraki_yer = a;
            const int64_t sonraki = sleb(a);
            if (filtre > 0) {
                void* nesne;
                if (uyar(tur_oku(tur_tablosu, filtre, tur_kod), i, nesne)) {
                    i->secici = static_cast<int>(filtre);
                    i->atlama = atlama;
                    i->ayarli = nesne;
                    return KOD_YAKALAYICI_VAR;
                }
            } else if (filtre < 0) {
                // Dinamik istisna belirtimi (throw(...)) C++20'de yok; derleyici üretmez.
                std::terminate();
            } else {
                temizlik_var = true;
            }
            if (!sonraki) break;
            a = sonraki_yer + sonraki;
        }
        if (!temizlik_var || (eylem & EYLEM_ARA)) return KOD_DEVAM;
        c->y[RAX] = reinterpret_cast<uint64_t>(b);
        c->y[RDX] = 0;
        c->y[RIP] = atlama;
        return KOD_KUR;
    }
    // Tablonun kapsamadığı çağrıdan istisna geçemez (Itanium ABI: sonlandır).
    std::terminate();
}

extern "C" void* __cxa_allocate_exception(size_t boy) noexcept
{
    auto* i = static_cast<Istisna*>(::operator new(sizeof(Istisna) + boy));
    __builtin_memset(i, 0, sizeof(Istisna));
    return nesne_of(i);
}

extern "C" void __cxa_free_exception(void* n) noexcept
{
    ::operator delete(static_cast<Istisna*>(n) - 1);
}

extern "C" [[noreturn]] void __cxa_throw(void* n, std::type_info* tur, void (*yikici)(void*))
{
    Istisna* i = static_cast<Istisna*>(n) - 1;
    i->tur = tur;
    i->yikici = yikici;
    i->baslik.sinif = BIZIM;
    yakalanmamis++;
    _Unwind_RaiseException(&i->baslik);
    // Yalnızca yakalayıcı bulunamazsa döner; yığın hâlâ bozulmamış.
    __raiden_tur::yakalanmadi(tur);
}

extern "C" void* __cxa_get_exception_ptr(IstisnaBasligi* b) noexcept
{
    return istisna_of(b)->ayarli;
}

extern "C" void* __cxa_begin_catch(IstisnaBasligi* b) noexcept
{
    Istisna* i = istisna_of(b);
    i->yakalayan = i->yakalayan < 0 ? -i->yakalayan + 1 : i->yakalayan + 1;
    if (yakalanan != i) {
        i->sonraki = yakalanan;
        yakalanan = i;
    }
    yakalanmamis--;
    return i->ayarli;
}

extern "C" void __cxa_end_catch()
{
    Istisna* i = yakalanan;
    if (!i) return;
    if (i->yakalayan < 0) {
        // Yeniden fırlatılıyor: nesne yaşamalı, listeden iner, sonraki yakalayan alır.
        if (++i->yakalayan == 0) yakalanan = i->sonraki;
        return;
    }
    if (--i->yakalayan == 0) {
        yakalanan = i->sonraki;
        if (i->yikici) i->yikici(nesne_of(i));
        ::operator delete(i);
    }
}

extern "C" [[noreturn]] void __cxa_rethrow()
{
    Istisna* i = yakalanan;
    if (!i) std::terminate();
    i->yakalayan = -i->yakalayan;
    yakalanmamis++;
    _Unwind_RaiseException(&i->baslik);
    __raiden_tur::yakalanmadi(i->tur);
}

extern "C" [[noreturn]] void __cxa_call_unexpected(void*) { std::terminate(); }

extern "C" [[noreturn]] void __cxa_pure_virtual() { std::terminate(); }

extern "C" [[noreturn]] void __cxa_deleted_virtual() { std::terminate(); }

extern "C" void __raiden_cikis_kancasi() __attribute__((weak));

namespace std {

[[noreturn]] void terminate() noexcept
{
    if (__raiden_cikis_kancasi) __raiden_cikis_kancasi();
    raiden::yaz("terminate: islenmeyen C++ hatasi\n");
    raiden::cikis(134);
}

int uncaught_exceptions() noexcept { return static_cast<int>(yakalanmamis); }

exception::~exception() {}
const char* exception::what() const noexcept { return "std::exception"; }
bad_exception::~bad_exception() {}
const char* bad_exception::what() const noexcept { return "std::bad_exception"; }
bad_alloc::~bad_alloc() {}
const char* bad_alloc::what() const noexcept { return "std::bad_alloc"; }

} // namespace std

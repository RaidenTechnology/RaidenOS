// Kullanıcı öbeği: boy sınıflı boş listeler. Yorumlayıcı çok sayıda küçük ve aynı
// boyda nesne (paylaşımlı işaretçi denetim bloğu, kapsam) açıp kapatır; sınıfına dönen
// blok aynen yeniden kullanılır, iki yanındaki boşlukla birleştirme gerekmez.
#include <new>
#include <stddef.h>

#include "../rt/raiden.hpp"
#include "obek.hpp"

namespace {

using namespace raiden;

constexpr uint64_t HIZA = 16, KUCUK_AZAMI = 1024, SAYFA = 4096, ASGARI_BUYUME = 1024 * 1024;
constexpr uint32_t DOLU = 0xA110CA7E, BOS = 0xF4EEF4EE;
constexpr unsigned KUCUK_SINIF = KUCUK_AZAMI / HIZA + 1, BUYUK_SINIF = 40;

// Bloğun hemen önünde: ayrıldığı sınıf ve durumu. Boş blokta yük alanı listedir.
struct Baslik {
    uint32_t sinif;
    uint32_t imza;
    uint64_t kapasite;
};
static_assert(sizeof(Baslik) == HIZA);

struct Bos {
    Bos* sonraki;
};

Bos* listeler[KUCUK_SINIF + BUYUK_SINIF];
uint64_t tepe, son;
uint64_t canli;

[[noreturn]] void bitti(uint64_t istenen)
{
    yaz("obek: bellek bitti, istenen ");
    yaz_sayi(istenen);
    yaz(" bayt\n");
    cikis(12);
}

[[noreturn]] void bozuk(const char* neden)
{
    yaz("obek: ");
    yaz(neden);
    yaz("\n");
    cikis(127);
}

void sinif_bul(uint64_t boy, unsigned& sinif, uint64_t& kapasite)
{
    if (boy <= KUCUK_AZAMI) {
        sinif = static_cast<unsigned>((boy + HIZA - 1) / HIZA);
        kapasite = sinif * HIZA;
        return;
    }
    unsigned u = 11;
    while (u < 63 && (1ull << u) < boy) u++;
    sinif = KUCUK_SINIF + (u - 11);
    kapasite = 1ull << u;
    if (sinif >= KUCUK_SINIF + BUYUK_SINIF) bitti(boy);
}

// Çekirdek parça başına en çok OBEK_PARCA_AZAMI verir.
void buyu(uint64_t gereken, uint64_t istenen)
{
    if (!son) {
        const long r = obek_buyut(0);
        if (r < 0) bitti(istenen);
        tepe = son = static_cast<uint64_t>(r);
    }
    uint64_t kalan = gereken < ASGARI_BUYUME ? ASGARI_BUYUME : (gereken + SAYFA - 1) & ~(SAYFA - 1);
    while (kalan) {
        const uint64_t parca = kalan < OBEK_PARCA_AZAMI ? kalan : OBEK_PARCA_AZAMI;
        const long r = obek_buyut(parca);
        if (r == HATA_BELLEK && gereken <= son - tepe) return;  // asgari büyüme alınamadı ama yeter
        if (r < 0) bitti(istenen);
        son += parca;
        kalan -= parca;
    }
}

void* ayir(uint64_t boy)
{
    if (boy > (1ull << 40)) bitti(boy);
    unsigned sinif;
    uint64_t kapasite;
    sinif_bul(boy ? boy : 1, sinif, kapasite);

    Baslik* b;
    if (Bos* b0 = listeler[sinif]) {
        listeler[sinif] = b0->sonraki;
        b = reinterpret_cast<Baslik*>(b0) - 1;
        if (b->imza != BOS || b->sinif != sinif) bozuk("bos liste bozuk");
    } else {
        const uint64_t gereken = sizeof(Baslik) + kapasite;
        if (son - tepe < gereken) {
            buyu(gereken - (son - tepe), boy);
            if (son - tepe < gereken) bitti(boy);
        }
        b = reinterpret_cast<Baslik*>(tepe);
        tepe += gereken;
        b->sinif = sinif;
        b->kapasite = kapasite;
    }
    b->imza = DOLU;
    canli++;
    return b + 1;
}

void birak(void* p)
{
    if (!p) return;
    Baslik* b = static_cast<Baslik*>(p) - 1;
    if (b->imza != DOLU) bozuk(b->imza == BOS ? "cift birakma" : "gecersiz birakma");
    b->imza = BOS;
    auto* s = static_cast<Bos*>(p);
    s->sonraki = listeler[b->sinif];
    listeler[b->sinif] = s;
    canli--;
}

} // namespace

uint64_t obek_canli() { return canli; }
uint64_t obek_tepe() { return tepe; }

void* operator new(size_t boy) { return ayir(boy); }
void* operator new[](size_t boy) { return ayir(boy); }
void operator delete(void* p) noexcept { birak(p); }
void operator delete[](void* p) noexcept { birak(p); }
void operator delete(void* p, size_t) noexcept { birak(p); }
void operator delete[](void* p, size_t) noexcept { birak(p); }

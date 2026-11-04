#pragma once

#include <stdint.h>

// Paket yakalama: kartın izleme noktasından geçen çerçeveler, sahibi okuyana dek halkada
// bekler. Kart karışık kipte değil: yalnızca bu makinenin trafiği ve yayınlar görünür.
// Tek sahip olur; başka süreçlerin bağlantıları da göründüğü için abi::YET_YAKALA ister.
namespace yakala {

constexpr uint32_t CERCEVE_AZAMI = 1514;

struct Cerceve {
    uint64_t zaman_ms;
    uint16_t boy;
    bool giden;
    uint32_t onceki_kayip;      // bu çerçeveden hemen önce atılan
    uint8_t veri[CERCEVE_AZAMI];
};

// Halka boşalır: önceki sahibin çerçeveleri yenisine geçmez. Başkası tutuyorsa false.
bool ac(uint64_t sahip);
void kapat(uint64_t sahip);             // sahibi değilse bir şey yapmaz
bool sahip_mi(uint64_t sahip);

// İzleme noktasından, kesmesiz bölgede de: sahip yoksa hemen döner. Halka doluysa ya da
// çerçeve fazla büyükse sayılıp atılır; yenisi eskisini ezmez.
void ekle(bool giden, const uint8_t* cerceve, uint32_t boy);

// En eski çerçeve ve ondan hemen önce atılan sayısı. Atılanlar kendilerinden sonra gelen çerçeveyle
// bildirilir: alım anında söylenseydi halkadaki eski çerçevelerin önünde çıkardı. Halka boşsa false;
// arkasından çerçeve gelmemiş atılanlar 'kayip'a yazılır, bir daha söylenmez.
bool al(uint64_t sahip, Cerceve& c, uint32_t& kayip);

void oz_sinama();

} // namespace yakala

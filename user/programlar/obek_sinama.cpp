// Öbek çağrısının sınaması.
//   obek_sinama        büyür, yazılıp okunur, kötü boy reddedilir; sonunda öbekte kod
//                      çalıştırmayı dener: süreç #PF ile ölmeli (öz sınama bunu ister)
//   obek_sinama tas    reddedilene dek büyür ve belleği tutar: o sırada başka süreç
//                      başlayabilmeli, öldürülünce bellek geri dönmeli
#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr uint64_t SAYFA = 4096, PARCA = 1024 * 1024;

long tas()
{
    uint64_t toplam = 0;
    // Önce büyük parçalarla, sonra tek sayfayla: son bayta kadar ne verilirse alınır.
    for (uint64_t parca = PARCA; parca >= SAYFA; parca = parca == PARCA ? SAYFA : 0) {
        for (;;) {
            const long r = obek_buyut(parca);
            if (r == HATA_BELLEK) break;
            if (r < 0) return 3;
            if (static_cast<uint64_t>(r) != OBEK_TABAN + toplam) return 4;
            // Her parçanın ilk ve son baytı: eşleme gerçekten yazılır mı?
            auto* p = reinterpret_cast<volatile uint8_t*>(r);
            p[0] = 0x5A;
            p[parca - 1] = 0xA5;
            toplam += parca;
        }
    }
    // Reddedilince son yerinde kalmalı.
    if (static_cast<uint64_t>(obek_buyut(0)) != OBEK_TABAN + toplam) return 5;
    if (!toplam) return 6;
    yaz("obek_sinama: sinirda durdu, ");
    yaz_sayi(toplam / PARCA);
    yaz(" MB\n");
    uyu(60000);
    return 7;
}

} // namespace

extern "C" long ana(long argc, char** argv)
{
    if (argc == 2 && ayni(argv[1], "tas")) return tas();

    if (static_cast<uint64_t>(obek_buyut(0)) != OBEK_TABAN) return 1;
    if (obek_buyut(1) != HATA_DEGER) return 2;
    if (obek_buyut(SAYFA + 1) != HATA_DEGER) return 3;
    if (obek_buyut(OBEK_PARCA_AZAMI + SAYFA) != HATA_DEGER) return 4;
    if (obek_buyut(~0ull & ~(SAYFA - 1)) != HATA_DEGER) return 5;
    if (static_cast<uint64_t>(obek_buyut(0)) != OBEK_TABAN) return 6;

    constexpr uint64_t BOY = 16 * SAYFA;
    if (static_cast<uint64_t>(obek_buyut(BOY)) != OBEK_TABAN) return 7;
    if (static_cast<uint64_t>(obek_buyut(0)) != OBEK_TABAN + BOY) return 8;
    auto* p = reinterpret_cast<volatile uint8_t*>(OBEK_TABAN);
    for (uint64_t i = 0; i < BOY; i += 509) {
        if (p[i]) return 9;     // sıfır gelmeli: başka sürecin izi olmaz
        p[i] = static_cast<uint8_t>(i);
    }
    for (uint64_t i = 0; i < BOY; i += 509)
        if (p[i] != static_cast<uint8_t>(i)) return 10;

    // Çekirdek öbekten okuyabilmeli, sınırın bir bayt ötesinden okumamalı.
    if (yaz(reinterpret_cast<const void*>(OBEK_TABAN), 1) != 1) return 11;
    if (yaz(reinterpret_cast<const void*>(OBEK_TABAN + BOY - 1), 2) != HATA_ADRES) return 12;

    // W^X: öbek çalışmaz. Buradan geri dönülmez.
    p[0] = 0xC3;
    reinterpret_cast<void (*)()>(OBEK_TABAN)();
    return 13;
}

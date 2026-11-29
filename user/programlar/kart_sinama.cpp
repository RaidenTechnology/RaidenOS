#include "../rt/raiden.hpp"

using namespace raiden;

namespace {

constexpr uint64_t CEKIRDEK = 0xFFFFFFFF80000000;
uint8_t tampon[64];
uint64_t tasan = 0;
long sayac = 0;

bool dogru(bool b)
{
    sayac++;
    return b;
}

}

extern "C" long ana(long argc, char** argv)
{
    if (argc != 2) return 1;
    if (ayni(argv[1], "mesgul")) {
        if (!dogru(kart_ac() == HATA_MESGUL)) return 10;
        if (!dogru(kart_yaz("x", 1, 0) == HATA_TANITICI)) return 11;
        if (!dogru(kart_oku(tampon, sizeof tampon, 0, &tasan) == HATA_TANITICI)) return 12;
        if (!dogru(kart_kapat() == HATA_TANITICI)) return 13;
    } else if (ayni(argv[1], "bos")) {
        if (!dogru(kart_yaz("x", 1, 0) == HATA_TANITICI)) return 20;
        if (!dogru(kart_ac() == 0)) return 21;
        if (!dogru(kart_ac() == HATA_MESGUL)) return 22;
        if (!dogru(kart_yaz(reinterpret_cast<const void*>(CEKIRDEK), 1, 0) == HATA_ADRES)) return 23;
        if (!dogru(kart_yaz(tampon, 0, 0) == HATA_DEGER)) return 24;
        if (!dogru(kart_oku(tampon, sizeof tampon, 3600001, &tasan) == HATA_DEGER)) return 25;
        if (!dogru(kart_oku(tampon, sizeof tampon, 0, reinterpret_cast<uint64_t*>(CEKIRDEK)) == HATA_ADRES)) return 26;
        if (!dogru(kart_oku(reinterpret_cast<void*>(CEKIRDEK), 1, 0, &tasan) == HATA_ADRES)) return 27;
        tasan = 7;
        if (!dogru(kart_oku(tampon, sizeof tampon, 0, &tasan) == 0 && tasan == 0)) return 28;
        if (!dogru(kart_kapat() == 0)) return 29;
        if (!dogru(kart_kapat() == HATA_TANITICI)) return 30;
        if (!dogru(kart_ac() == 0 && kart_kapat() == 0)) return 31;
    } else {
        return 1;
    }
    yaz("kart_sinama: ");
    yaz(argv[1]);
    yaz(" ");
    yaz_sayi(static_cast<uint64_t>(sayac));
    yaz(" durum dogru\n");
    return 0;
}

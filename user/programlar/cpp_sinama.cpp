#include "../rt/raiden.hpp"

namespace {

int veri = 41;
int bos[2048];
const char metin[] = "C++ ve ELF, halka 3'te calisiyor\n";
volatile double d = 1.5;

bool takvim(uint64_t sn, uint32_t yil, uint32_t ay, uint32_t gun, uint32_t saat, uint32_t dakika, uint32_t saniye)
{
    const raiden::Takvim t = raiden::takvim_coz(sn);
    return t.yil == yil && t.ay == ay && t.gun == gun && t.saat == saat && t.dakika == dakika && t.saniye == saniye;
}

}

extern "C" long ana(long argc, char** argv)
{
    if (veri != 41) return 1;
    veri++;
    if (veri != 42) return 2;
    if (bos[0] || bos[2047]) return 3;
    bos[2047] = 7;
    if (bos[2047] != 7) return 4;
    if (d * d + 2 != 4.25) return 5;
    if (argc < 1 || !raiden::ayni(argv[0], "cpp_sinama") || argv[argc]) return 6;
    if (argc == 3 && (!raiden::ayni(argv[1], "bir") || !raiden::ayni(argv[2], "iki"))) return 7;
    if (argc != 1 && argc != 3) return 8;
    if (raiden::yaz(reinterpret_cast<const void*>(0xFFFFFFFF80000000), 8) != raiden::HATA_ADRES) return 9;
    if (!takvim(0, 1970, 1, 1, 0, 0, 0) || !takvim(951865205, 2000, 2, 29, 23, 0, 5)) return 10;
    if (!takvim(4107587696, 2100, 3, 1, 12, 34, 56) || !takvim(946684799, 1999, 12, 31, 23, 59, 59)) return 11;
    raiden::KatalogGirdisi g;
    if (raiden::katalog_oku(raiden::KATALOG_DIL + 1, 0, &g) != raiden::HATA_DEGER) return 12;
    if (raiden::katalog_oku(raiden::KATALOG_DIL, 0, reinterpret_cast<raiden::KatalogGirdisi*>(0xFFFFFFFF80000000)) != raiden::HATA_ADRES) return 13;
    if (raiden::katalog_oku(raiden::KATALOG_DIL, 0, &g) != 1 || !g.varsayilan || !raiden::ayni(g.calistirici, "rs") || raiden::katalog_oku(raiden::KATALOG_DIL, 1, &g) != 1 || g.varsayilan) return 14;
    if (raiden::katalog_oku(raiden::KATALOG_DIL, 9, &g) != 0 || raiden::katalog_oku(raiden::KATALOG_SINAMA, 1000, &g) != 0 || raiden::katalog_oku(raiden::KATALOG_ELF, 1000, &g) != 0) return 15;
    uint64_t sinama = 0;
    while (raiden::katalog_oku(raiden::KATALOG_SINAMA, sinama, &g) == 1 && g.ad[0]) sinama++;
    if (sinama != 28 || raiden::katalog_oku(raiden::KATALOG_SINAMA, sinama, &g) != 0) return 16;
    raiden::yaz(metin);
    return 0;
}

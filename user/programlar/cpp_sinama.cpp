// ELF yükleyicinin ve çalışma zamanının sınaması: her segment türü, argümanlar,
// kayan nokta. Çıkış kodu tutmayan adımın numarası; öz sınama 0 bekler.
#include "../rt/raiden.hpp"

namespace {

int veri = 41;                  // .data
int bos[2048];                  // .bss, birkaç sayfaya taşar
const char metin[] = "C++ ve ELF, halka 3'te calisiyor\n";     // .rodata
volatile double d = 1.5;

} // namespace

extern "C" long ana(long argc, char** argv)
{
    if (veri != 41) return 1;
    veri++;
    if (veri != 42) return 2;
    if (bos[0] || bos[2047]) return 3;
    bos[2047] = 7;
    if (bos[2047] != 7) return 4;
    if (d * d + 2 != 4.25) return 5;        // SSE
    if (argc < 1 || !raiden::ayni(argv[0], "cpp_sinama") || argv[argc]) return 6;
    if (argc == 3 && (!raiden::ayni(argv[1], "bir") || !raiden::ayni(argv[2], "iki"))) return 7;
    if (argc != 1 && argc != 3) return 8;
    if (raiden::yaz(reinterpret_cast<const void*>(0xFFFFFFFF80000000), 8) != raiden::HATA_ADRES) return 9;

    raiden::yaz(metin);
    return 0;
}

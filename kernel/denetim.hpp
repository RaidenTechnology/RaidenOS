#pragma once
#include <stdint.h>

namespace denetim {

enum class Olay : uint8_t {
    RootGiris,
    RootYanlis,
    RootCikis,
    YetkiReddi,
    CagriReddi,
    DosyaReddi,
    Cokme,
    Sinama,
    Uygulama,
    UygulamaSiniri,
};
void kaydet(Olay olay, uint64_t surec, const char* ad, uint64_t deger = 0, uint64_t deger2 = 0, const char* ek = nullptr, uint32_t ek_boy = 0);
uint64_t liste(char* hedef, uint64_t azami);
void disk_baslat();
void oz_sinama();

}

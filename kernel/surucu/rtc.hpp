#pragma once
#include <stdint.h>

namespace rtc {

struct Tarih {
    uint32_t yil, ay, gun, saat, dakika, saniye;
};
void kur();
uint64_t simdi();
uint64_t birlestir(const Tarih& t);
void coz(uint64_t sn, Tarih& t);
uint32_t fat(uint64_t sn);
uint64_t fattan(uint32_t f);
uint32_t metin(uint64_t sn, char* h, uint32_t azami);
void oz_sinama();

}

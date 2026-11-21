#pragma once
#include <stdint.h>

namespace seri {

void baslat();

class YazimKilidi {
public:
    YazimKilidi();
    ~YazimKilidi();
    YazimKilidi(const YazimKilidi&) = delete;
    YazimKilidi& operator=(const YazimKilidi&) = delete;
};
void yaz(char c);
void yaz(const char* s);
void yaz_sayi(uint64_t n);
void yaz_hex(uint64_t n);
void yaz_utf8(uint32_t kod_noktasi);
enum : uint32_t {
    OK_YUKARI = 0x110000,
    OK_ASAGI  = 0x110001,
};
void alim_ac();
bool oku(uint32_t& kod_noktasi);

using Ayna = void (*)(uint8_t bayt);
void ayna_kur(Ayna ayna);
uint64_t gecmis_sayaci();
uint32_t gecmisten(uint64_t bas, uint8_t* hedef, uint32_t azami);

}

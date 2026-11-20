#pragma once
#include <stdint.h>

namespace kabuk {

constexpr int SATIR_AZAMI = 512;
bool calistir(const uint32_t* satir, int uzunluk);
bool parola_kipinde();
void parola_bitti(const uint32_t* satir, int uzunluk, bool asti, const char* kaynak);
void parola_vazgec();
const char* istem();
void masaustunden_ac();
uint32_t utf8_yaz(uint32_t k, char* h);
int tamamla(uint32_t* satir, int n, int azami, int& sabit);
void tamamla_oz_sinama();

}

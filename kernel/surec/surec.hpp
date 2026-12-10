#pragma once
#include <stdint.h>

namespace surec {

void kur();
uint64_t baslat(const char* program, uint32_t yetenek = 0, int arg_adet = 0, const char* const* arg = nullptr);
uint64_t baslat_on_plan(const char* program, uint32_t yetenek = 0, int arg_adet = 0, const char* const* arg = nullptr, bool gizli = false);
uint64_t baslat_gecici(const char* program, uint32_t yetenek = 0, int arg_adet = 0, const char* const* arg = nullptr);
uint64_t on_plan_kimlik();
int kabuk_ilet(const uint32_t* satir, int n, bool klavye);
bool on_plan_yasiyor();
void on_plan_birak();
bool on_plan_gizli();
bool on_plan_satir(const char* metin, uint32_t boy, const char* kaynak = "", bool asti = false);
void on_plan_girdi_bitti();
bool oldur(uint64_t kimlik);
uint64_t ada_gore_bul(const char* ad);
bool bitmesini_bekle(uint64_t kimlik, uint32_t zaman_asimi_ms);
const char* program_adi(uint32_t sira);

struct KesmeBilgisi {
    uint64_t vektor, hata_kodu, rip, rsp;
};
[[noreturn]] void istisna(const KesmeBilgisi& b);
void donus_denetimi();
void oz_sinama();

}

#pragma once
#include <stdint.h>
#include "../../user/rt/abi.hpp"

namespace pencere {

constexpr uint32_t AZAMI = 8;
constexpr uint32_t BASLIK_AZAMI = 24;
constexpr uint32_t KALICI = 1, YERLI = 2;
struct Kurulum {
    volatile uint32_t* ekran;
    uint32_t* masaustu;
    uint32_t g, v, adim;
    uint32_t hg, hy;
    uint32_t kat;
    bool rgbx;
    uint32_t simge_x, simge_y;
};
struct Bilgi {
    uint32_t no;
    int32_t x, y;
    uint32_t g, v;
    bool odakta, kalici, gizli, buyuk, boyutlanir;
    uint64_t sahip;
    char baslik[BASLIK_AZAMI];
};
bool kur(const Kurulum& k);
bool etkin();
void kirlet(uint32_t x, uint32_t y, uint32_t g, uint32_t v);
uint32_t ac(const char* baslik, uint32_t sutun, uint32_t satir, uint32_t ozellik = 0, int32_t ic_x = 0, int32_t ic_y = 0);
uint32_t sistem_ac();
int64_t surec_ac(const char* baslik, uint32_t g, uint32_t v, uint64_t sahip, bool boyutlanir = false);
bool sahibi_mi(uint32_t no, uint64_t sahip);
bool ciz(uint32_t no, uint64_t sahip, uint32_t x, uint32_t y, const uint32_t* rgb, uint32_t n);
bool tazele(uint32_t no, uint64_t sahip, uint32_t x, uint32_t y, uint32_t g, uint32_t v);
bool sahip_kapat(uint32_t no, uint64_t sahip);
void sahibinkileri_kapat(uint64_t sahip);
uint32_t sahip_sayisi(uint64_t sahip);
bool tus_ilet(uint32_t karakter, uint32_t tus, uint32_t degistirici);
int32_t olay_al(uint32_t no, uint64_t sahip, abi::PencereOlayi& o);
bool kapat(uint32_t no);
bool tasi(uint32_t no, int32_t x, int32_t y);
bool one_al(uint32_t no);
bool kucult(uint32_t no);
bool buyut(uint32_t no);
bool yaz(uint32_t no, uint32_t sutun, uint32_t satir, const char* metin, uint32_t rgb);
bool harf(uint32_t no, uint32_t sutun, uint32_t satir, uint32_t kod, uint32_t rgb);
uint32_t listele(Bilgi* b, uint32_t azami);
void simge_islevi(void (*islev)());
bool sahibinkini_one_al(uint64_t sahip);
bool imlec(int32_t& x, int32_t& y);
void oz_sinama();

}

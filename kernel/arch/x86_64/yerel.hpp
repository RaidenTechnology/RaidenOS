#pragma once
#include <stddef.h>
#include <stdint.h>

namespace yerel {

constexpr int AZAMI = 8;
struct [[gnu::packed]] Tss {
    uint32_t _ayrilmis0;
    uint64_t rsp[3];
    uint64_t _ayrilmis1;
    uint64_t ist[7];
    uint64_t _ayrilmis2;
    uint16_t _ayrilmis3;
    uint16_t iopb;
};
static_assert(sizeof(Tss) == 104);

struct alignas(64) Veri {
    Veri* oz;
    uint64_t kullanici_rsp;
    uint64_t yigin_ust;
    uint32_t sira;
    uint32_t apic;
    void* simdiki;
    volatile uint64_t tik;
    bool ayakta;
    uint32_t tlb_var;
    uint64_t tlb_adres;
    alignas(16) uint64_t gdt[7];
    Tss tss;
    alignas(16) uint8_t cift_hata_yigini[16 * 1024];
};
static_assert(offsetof(Veri, oz) == 0);
static_assert(offsetof(Veri, kullanici_rsp) == 8);
static_assert(offsetof(Veri, yigin_ust) == 16);
inline Veri& bu()
{
    Veri* v;
    __asm__ volatile("movq %%gs:0, %0" : "=r"(v));
    return *v;
}
void kur(uint32_t sira);
Veri& al(uint32_t sira);
bool onar();
uint64_t gs_tabani();

}

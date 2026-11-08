#pragma once
#include <stdint.h>

namespace kesme {

struct Cerceve {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vektor;
    uint64_t hata_kodu;
    uint64_t rip, cs, rflags, rsp, ss;
};
static_assert(sizeof(Cerceve) == 22 * 8);

constexpr int ISTISNA_SAYISI = 32;
constexpr uint8_t VEKTOR_ZAMANLAYICI = 0x30;
constexpr uint8_t VEKTOR_ISA_TABANI  = 0x40;
constexpr uint8_t VEKTOR_AG          = 0x50;
constexpr uint8_t VEKTOR_DISK        = 0x51;
constexpr uint8_t VEKTOR_PIC_TABANI  = 0xE0;
constexpr uint8_t VEKTOR_TLB         = 0xF0;
constexpr uint8_t VEKTOR_DURT        = 0xF1;
constexpr uint8_t VEKTOR_DUR         = 0xF2;
constexpr uint8_t VEKTOR_APIC_SAHTE  = 0xFF;
using Isleyici = void (*)(Cerceve& c);
void kur();
void yukle();
void isleyici_kaydet(uint8_t vektor, Isleyici isleyici);
inline void ac() { __asm__ volatile("sti" ::: "memory"); }
inline void kapat() { __asm__ volatile("cli" ::: "memory"); }

}

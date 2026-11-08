#pragma once

#include <stdint.h>

namespace kesme {

// kesme.S'teki kesme_ortak'ın yığında bıraktığı düzen. Alan sırası
// assembly'deki push sırasının tersidir; birini değiştirirsen ikisini de değiştir.
struct Cerceve {
    uint64_t r15, r14, r13, r12, r11, r10, r9, r8;
    uint64_t rbp, rdi, rsi, rdx, rcx, rbx, rax;
    uint64_t vektor;
    uint64_t hata_kodu;
    // CPU'nun ittikleri:
    uint64_t rip, cs, rflags, rsp, ss;
};
static_assert(sizeof(Cerceve) == 22 * 8);

constexpr int ISTISNA_SAYISI = 32;

// Vektör yerleşimi. 8259 PIC kapatılır ama yine de sahte (spurious) IRQ7/15
// üretebilir; onları istisnalardan ve APIC vektörlerinden uzağa alıyoruz.
constexpr uint8_t VEKTOR_ZAMANLAYICI = 0x30;
constexpr uint8_t VEKTOR_ISA_TABANI  = 0x40;   // ISA IRQ n → 0x40 + n (I/O APIC)
constexpr uint8_t VEKTOR_AG          = 0x50;   // ağ kartı, MSI-X
constexpr uint8_t VEKTOR_DISK        = 0x51;   // disk, MSI-X
constexpr uint8_t VEKTOR_PIC_TABANI  = 0xE0;   // 0xE0–0xEF, hepsi maskeli
constexpr uint8_t VEKTOR_TLB         = 0xF0;   // TLB vurusu IPI'si (tlb.cpp)
constexpr uint8_t VEKTOR_DURT        = 0xF1;   // boştaki çekirdeği uyandırma IPI'si (gorev.cpp)
constexpr uint8_t VEKTOR_DUR         = 0xF2;   // çöken çekirdek öbürlerini durdurur (cokme.cpp)
constexpr uint8_t VEKTOR_APIC_SAHTE  = 0xFF;

// Bir donanım kesmesinin işleyicisi. Kesmeler kapalı çalışır; APIC'ten
// gelen bir kesmeyse işini bitirince apic::eoi() çağırmak işleyicinin görevi.
using Isleyici = void (*)(Cerceve& c);

void kur();

// AP'de: kur()'un doldurduğu aynı IDT'yi yükler (tablo bütün çekirdeklerde ortak).
void yukle();
void isleyici_kaydet(uint8_t vektor, Isleyici isleyici);

inline void ac() { __asm__ volatile("sti" ::: "memory"); }
inline void kapat() { __asm__ volatile("cli" ::: "memory"); }

} // namespace kesme

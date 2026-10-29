#pragma once

#include <stdint.h>

// Yalnızca assembly ile yapılabilen CPU işlemleri (gerçekleri cpu.S'te) ve
// kontrol yazmaçlarını okuyan küçük yardımcılar.
namespace cpu {

// lgdt / lidt'nin beklediği 10 baytlık yapı.
struct [[gnu::packed]] TabloIsaretcisi {
    uint16_t sinir;     // bayt cinsinden boyut - 1
    uint64_t taban;
};

extern "C" {
// GDT'yi yükler, veri segmentlerini ve CS'yi (uzak dönüşle) yeniler.
void gdt_yukle(const TabloIsaretcisi* gdt, uint16_t kod, uint16_t veri);
void tss_yukle(uint16_t secici);
void idt_yukle(const TabloIsaretcisi* idt);
}

inline uint64_t cr0() { uint64_t d; __asm__ volatile("mov %%cr0, %0" : "=r"(d)); return d; }
inline uint64_t cr2() { uint64_t d; __asm__ volatile("mov %%cr2, %0" : "=r"(d)); return d; }
inline uint64_t cr3() { uint64_t d; __asm__ volatile("mov %%cr3, %0" : "=r"(d)); return d; }
inline uint64_t cr4() { uint64_t d; __asm__ volatile("mov %%cr4, %0" : "=r"(d)); return d; }

} // namespace cpu

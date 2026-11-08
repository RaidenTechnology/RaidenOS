#pragma once
#include <stdint.h>

namespace cpu {

struct [[gnu::packed]] TabloIsaretcisi {
    uint16_t sinir;
    uint64_t taban;
};

extern "C" {
void gdt_yukle(const TabloIsaretcisi* gdt, uint16_t kod, uint16_t veri);
void tss_yukle(uint16_t secici);
void idt_yukle(const TabloIsaretcisi* idt);
}

inline uint64_t cr0() { uint64_t d; __asm__ volatile("mov %%cr0, %0" : "=r"(d)); return d; }
inline uint64_t cr2() { uint64_t d; __asm__ volatile("mov %%cr2, %0" : "=r"(d)); return d; }
inline uint64_t cr3() { uint64_t d; __asm__ volatile("mov %%cr3, %0" : "=r"(d)); return d; }
inline uint64_t cr4() { uint64_t d; __asm__ volatile("mov %%cr4, %0" : "=r"(d)); return d; }
inline void cr0_yaz(uint64_t d) { __asm__ volatile("mov %0, %%cr0" :: "r"(d) : "memory"); }
inline void cr4_yaz(uint64_t d) { __asm__ volatile("mov %0, %%cr4" :: "r"(d) : "memory"); }
inline void cr3_yaz(uint64_t d) { __asm__ volatile("mov %0, %%cr3" :: "r"(d) : "memory"); }
inline void fxsave(void* alan) { __asm__ volatile("fxsave64 (%0)" :: "r"(alan) : "memory"); }
inline void fxrstor(const void* alan) { __asm__ volatile("fxrstor64 (%0)" :: "r"(alan) : "memory"); }
inline void clts() { __asm__ volatile("clts" ::: "memory"); }
inline void invlpg(uint64_t sanal) { __asm__ volatile("invlpg (%0)" :: "r"(sanal) : "memory"); }
inline uint64_t msr_oku(uint32_t no)
{
    uint32_t alt, ust;
    __asm__ volatile("rdmsr" : "=a"(alt), "=d"(ust) : "c"(no));
    return static_cast<uint64_t>(ust) << 32 | alt;
}
inline void msr_yaz(uint32_t no, uint64_t d)
{
    __asm__ volatile("wrmsr" :: "c"(no), "a"(static_cast<uint32_t>(d)), "d"(static_cast<uint32_t>(d >> 32)) : "memory");
}
inline uint64_t tsc()
{
    uint32_t alt, ust;
    __asm__ volatile("rdtsc" : "=a"(alt), "=d"(ust));
    return static_cast<uint64_t>(ust) << 32 | alt;
}
inline bool kesmeler_acik()
{
    uint64_t rflags;
    __asm__ volatile("pushfq; popq %0" : "=r"(rflags));
    return rflags & (1 << 9);
}

class KesmesizBolge {
public:
    KesmesizBolge() : acikti_(kesmeler_acik()) { __asm__ volatile("cli" ::: "memory"); }
    ~KesmesizBolge() { if (acikti_) __asm__ volatile("sti" ::: "memory"); }
    KesmesizBolge(const KesmesizBolge&) = delete;
    KesmesizBolge& operator=(const KesmesizBolge&) = delete;
private:
    bool acikti_;
};
struct CpuidSonucu { uint32_t eax, ebx, ecx, edx; };
inline CpuidSonucu cpuid(uint32_t yaprak)
{
    CpuidSonucu s;
    __asm__ volatile("cpuid" : "=a"(s.eax), "=b"(s.ebx), "=c"(s.ecx), "=d"(s.edx) : "a"(yaprak), "c"(0));
    return s;
}

constexpr uint32_t MSR_EFER = 0xC0000080;
constexpr uint32_t MSR_PAT  = 0x277;
constexpr uint32_t MSR_STAR  = 0xC0000081;
constexpr uint32_t MSR_LSTAR = 0xC0000082;
constexpr uint32_t MSR_FMASK = 0xC0000084;
constexpr uint64_t EFER_SCE = 1ULL << 0;
constexpr uint64_t EFER_NXE = 1ULL << 11;
constexpr uint64_t CR0_WP   = 1ULL << 16;
constexpr uint64_t CR0_MP   = 1ULL << 1;
constexpr uint64_t CR0_EM   = 1ULL << 2;
constexpr uint64_t CR0_TS   = 1ULL << 3;
constexpr uint64_t CR0_NE   = 1ULL << 5;
constexpr uint64_t CR4_OSFXSR     = 1ULL << 9;
constexpr uint64_t CR4_OSXMMEXCPT = 1ULL << 10;
constexpr uint64_t CR4_UMIP = 1ULL << 11;
constexpr uint64_t CR4_SMEP = 1ULL << 20;
constexpr uint64_t CR4_SMAP = 1ULL << 21;

}

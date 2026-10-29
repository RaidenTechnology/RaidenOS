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

void kur();

} // namespace kesme

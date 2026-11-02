/*
 * Çözücünün yazmaçlara değen iki ucu. Giriş yazmaçları Baglam.y'ye yazar: bu,
 * çağıranın işlev dönünce göreceği durumdur. Çağıran kaydeder yazmaçlar (rax, rcx,
 * r8-r11...) bilinmez sayılır; zaten hiçbir çerçeve onlara güvenmez.
 * Numaralar DWARF'ın: rbx 3, rbp 6, rsp 7, r12-15 12-15, dönüş 16.
 */
    .text

.macro GIRIS ad, ic
    .global \ad
\ad:
    subq    $136, %rsp              /* 17 yazmaç; girişte rsp+8 16'nın katıydı */
    movq    %rbx, 3*8(%rsp)
    movq    %rbp, 6*8(%rsp)
    movq    %r12, 12*8(%rsp)
    movq    %r13, 13*8(%rsp)
    movq    %r14, 14*8(%rsp)
    movq    %r15, 15*8(%rsp)
    leaq    144(%rsp), %rax
    movq    %rax, 7*8(%rsp)         /* ret'ten sonraki rsp */
    movq    136(%rsp), %rax
    movq    %rax, 16*8(%rsp)        /* dönüş adresi */
    movq    %rsp, %rsi
    call    \ic
    addq    $136, %rsp
    ret
.endm

GIRIS _Unwind_RaiseException, cozucu_firlat
GIRIS _Unwind_Resume, cozucu_surdur

/* void cozucu_kur(const Baglam*): yakalama noktasına atlar, dönmez. */
    .global cozucu_kur
cozucu_kur:
    movq    0*8(%rdi), %rax
    movq    1*8(%rdi), %rdx
    movq    3*8(%rdi), %rbx
    movq    6*8(%rdi), %rbp
    movq    12*8(%rdi), %r12
    movq    13*8(%rdi), %r13
    movq    14*8(%rdi), %r14
    movq    15*8(%rdi), %r15
    movq    16*8(%rdi), %r11
    movq    7*8(%rdi), %rsp
    jmpq    *%r11

/* Büyük yığın: cxx programları buna geçer; altındaki sayfa eşlenmez (kullanici.ld). */
    .section .yigin, "aw", @nobits
    .skip   8 * 1024 * 1024

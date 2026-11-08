    .text

.macro GIRIS ad, ic
    .global \ad
\ad:
    subq    $136, %rsp
    movq    %rbx, 3*8(%rsp)
    movq    %rbp, 6*8(%rsp)
    movq    %r12, 12*8(%rsp)
    movq    %r13, 13*8(%rsp)
    movq    %r14, 14*8(%rsp)
    movq    %r15, 15*8(%rsp)
    leaq    144(%rsp), %rax
    movq    %rax, 7*8(%rsp)
    movq    136(%rsp), %rax
    movq    %rax, 16*8(%rsp)
    movq    %rsp, %rsi
    call    \ic
    addq    $136, %rsp
    ret
.endm
GIRIS _Unwind_RaiseException, cozucu_firlat
GIRIS _Unwind_Resume, cozucu_surdur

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

    .section .yigin, "aw", @nobits
    .skip   8 * 1024 * 1024

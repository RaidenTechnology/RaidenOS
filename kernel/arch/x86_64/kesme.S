.macro HATA_KODSUZ n
kesme_\n:
    pushq   $0
    pushq   $\n
    jmp     kesme_ortak
.endm

.macro HATA_KODLU n
kesme_\n:
    pushq   $\n
    jmp     kesme_ortak
.endm

    .section .text
HATA_KODSUZ 0
HATA_KODSUZ 1
HATA_KODSUZ 2
HATA_KODSUZ 3
HATA_KODSUZ 4
HATA_KODSUZ 5
HATA_KODSUZ 6
HATA_KODSUZ 7
HATA_KODLU  8
HATA_KODSUZ 9
HATA_KODLU  10
HATA_KODLU  11
HATA_KODLU  12
HATA_KODLU  13
HATA_KODLU  14
HATA_KODSUZ 15
HATA_KODSUZ 16
HATA_KODLU  17
HATA_KODSUZ 18
HATA_KODSUZ 19
HATA_KODSUZ 20
HATA_KODLU  21
HATA_KODSUZ 22
HATA_KODSUZ 23
HATA_KODSUZ 24
HATA_KODSUZ 25
HATA_KODSUZ 26
HATA_KODSUZ 27
HATA_KODSUZ 28
HATA_KODLU  29
HATA_KODLU  30
HATA_KODSUZ 31
    .balign 16

    .global kesme_donanim_basi
kesme_donanim_basi:
    .set vektor, 32
    .rept 224
    .balign 16
    pushq   $0
    pushq   $vektor
    jmp     kesme_ortak
    .set vektor, vektor + 1
    .endr
kesme_ortak:
    testb   $3, 24(%rsp)
    jz      1f
    swapgs
1:
    pushq   %rax
    pushq   %rbx
    pushq   %rcx
    pushq   %rdx
    pushq   %rsi
    pushq   %rdi
    pushq   %rbp
    pushq   %r8
    pushq   %r9
    pushq   %r10
    pushq   %r11
    pushq   %r12
    pushq   %r13
    pushq   %r14
    pushq   %r15
    movq    %rsp, %rdi
    cld
    call    kesme_isle

    .global kesme_ortak_donus
kesme_ortak_donus:
    popq    %r15
    popq    %r14
    popq    %r13
    popq    %r12
    popq    %r11
    popq    %r10
    popq    %r9
    popq    %r8
    popq    %rbp
    popq    %rdi
    popq    %rsi
    popq    %rdx
    popq    %rcx
    popq    %rbx
    popq    %rax
    addq    $16, %rsp
    testb   $3, 8(%rsp)
    jz      1f
    swapgs
1:
    iretq

    .section .rodata
    .balign 8

    .global kesme_girisleri
kesme_girisleri:
    .quad kesme_0,  kesme_1,  kesme_2,  kesme_3,  kesme_4,  kesme_5,  kesme_6,  kesme_7
    .quad kesme_8,  kesme_9,  kesme_10, kesme_11, kesme_12, kesme_13, kesme_14, kesme_15
    .quad kesme_16, kesme_17, kesme_18, kesme_19, kesme_20, kesme_21, kesme_22, kesme_23
    .quad kesme_24, kesme_25, kesme_26, kesme_27, kesme_28, kesme_29, kesme_30, kesme_31

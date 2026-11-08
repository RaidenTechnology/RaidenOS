    .text

    .global baglam_degistir
    .type baglam_degistir, @function
baglam_degistir:
    pushq   %rbp
    pushq   %rbx
    pushq   %r12
    pushq   %r13
    pushq   %r14
    pushq   %r15
    movq    %rsp, (%rdi)
    movq    %rsi, %rsp
    popq    %r15
    popq    %r14
    popq    %r13
    popq    %r12
    popq    %rbx
    popq    %rbp
    ret
    .size baglam_degistir, . - baglam_degistir

    .global gorev_baslangic
    .type gorev_baslangic, @function
gorev_baslangic:
    sti
    movq    %r12, %rdi
    call    *%r13
    call    gorev_bitti
    ud2
    .size gorev_baslangic, . - gorev_baslangic

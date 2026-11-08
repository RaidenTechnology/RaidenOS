    .section .bss
    .balign 4096

    .global yigin_koruma
yigin_koruma:
    .skip 4096
yigin_alt:
    .skip 64 * 1024
yigin_ust:

    .section .text.giris, "ax"
    .global _start
    .type _start, @function
_start:
    cli
    leaq    yigin_ust(%rip), %rsp
    xorl    %ebp, %ebp
    call    cekirdek_main
1:  cli
    hlt
    jmp     1b
    .size _start, . - _start

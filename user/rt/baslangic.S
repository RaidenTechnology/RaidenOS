/*
 * Program girişi. Çekirdek yığına argc, argv[], NULL ve metinleri dizer;
 * rsp argc'yi gösterir ve 16'ya hizalıdır. ana() dönerse çıkış kodu onun değeri.
 */
    .section .text.giris, "ax"
    .global _start
_start:
    xorl    %ebp, %ebp
    movq    (%rsp), %rdi
    leaq    8(%rsp), %rsi
    andq    $-16, %rsp
    call    ana
    movq    %rax, %rdi
    xorl    %eax, %eax
    syscall
    ud2

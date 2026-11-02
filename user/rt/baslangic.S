/*
 * Program girişi. Çekirdek yığına argc, argv[], NULL ve metinleri dizer;
 * rsp argc'yi gösterir ve 16'ya hizalıdır. ana() dönerse çıkış kodu onun değeri.
 * Program büyük yığın istediyse (.yigin bölümü) ona geçilir, kurucular çalışır.
 * r12 ve r13 korunan yazmaçlar: kurucular argc ve argv'yi bozamaz.
 * C++ çalışma zamanı bağlıysa çıkış kancası tamponlu çıktıyı boşaltır.
 */
    .section .text.giris, "ax"
    .global _start
    .weak   __raiden_cikis_kancasi
_start:
    xorl    %ebp, %ebp
    movq    (%rsp), %r12
    leaq    8(%rsp), %r13
    movq    $__yigin_son, %rax
    cmpq    $__yigin_bas, %rax
    je      1f
    movq    %rax, %rsp
1:  andq    $-16, %rsp
    movq    $__init_array_bas, %rbx
2:  cmpq    $__init_array_son, %rbx
    jae     3f
    call    *(%rbx)
    addq    $8, %rbx
    jmp     2b
3:  movq    %r12, %rdi
    movq    %r13, %rsi
    call    ana
    movq    %rax, %r12
    movq    $__raiden_cikis_kancasi, %rax
    testq   %rax, %rax
    jz      4f
    call    *%rax
4:  movq    %r12, %rdi
    xorl    %eax, %eax
    syscall
    ud2

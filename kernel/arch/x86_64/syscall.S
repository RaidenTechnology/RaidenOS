    .text

    .global syscall_giris
    .type syscall_giris, @function
syscall_giris:
    swapgs
    movq    %rsp, %gs:8
    movq    %gs:16, %rsp
    pushq   %gs:8
    pushq   %rcx
    pushq   %r11
    pushq   %rbp
    xorl    %ebp, %ebp
    movq    %r10, %r8
    movq    %rdx, %rcx
    movq    %rsi, %rdx
    movq    %rdi, %rsi
    movq    %rax, %rdi
    sti
    call    syscall_isle
    cli
    xorl    %edi, %edi
    xorl    %esi, %esi
    xorl    %edx, %edx
    xorl    %r8d, %r8d
    xorl    %r9d, %r9d
    xorl    %r10d, %r10d
    popq    %rbp
    popq    %r11
    popq    %rcx
    popq    %rsp
    swapgs
    sysretq
    .size syscall_giris, . - syscall_giris

    .global kullaniciya_gir
    .type kullaniciya_gir, @function
kullaniciya_gir:
    cli
    pushq   $0x1B
    pushq   %rsi
    pushq   $0x202
    pushq   $0x23
    pushq   %rdi
    xorl    %eax, %eax
    xorl    %ebx, %ebx
    xorl    %ecx, %ecx
    xorl    %edx, %edx
    xorl    %esi, %esi
    xorl    %edi, %edi
    xorl    %ebp, %ebp
    xorl    %r8d, %r8d
    xorl    %r9d, %r9d
    xorl    %r10d, %r10d
    xorl    %r11d, %r11d
    xorl    %r12d, %r12d
    xorl    %r13d, %r13d
    xorl    %r14d, %r14d
    xorl    %r15d, %r15d
    swapgs
    iretq
    .size kullaniciya_gir, . - kullaniciya_gir

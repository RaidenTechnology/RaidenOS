    .section .rodata.trambolin, "a"
    .global trambolin_basi
    .global trambolin_param
    .global trambolin_sonu
    .code16
trambolin_basi:
    cli
    cld
    movw    %cs, %ax
    movw    %ax, %ds
    xorl    %ebx, %ebx
    movw    %ax, %bx
    shll    $4, %ebx
    leal    (t_gdt - trambolin_basi)(%ebx), %eax
    movl    %eax, (t_gdtr - trambolin_basi + 2)
    leal    (t_kip32 - trambolin_basi)(%ebx), %eax
    movl    %eax, (t_uzak32 - trambolin_basi)
    leal    (t_kip64 - trambolin_basi)(%ebx), %eax
    movl    %eax, (t_uzak64 - trambolin_basi)
    lgdtl   (t_gdtr - trambolin_basi)
    movl    %cr0, %eax
    orl     $1, %eax
    movl    %eax, %cr0
    ljmpl   *(t_uzak32 - trambolin_basi)
    .code32
t_kip32:
    movw    $0x10, %ax
    movw    %ax, %ds
    movw    %ax, %es
    movw    %ax, %ss
    movw    %ax, %fs
    movw    %ax, %gs
    movl    %cr4, %eax
    orl     $0x20, %eax
    movl    %eax, %cr4
    movl    (t_pml4 - trambolin_basi)(%ebx), %eax
    movl    %eax, %cr3
    movl    $0xC0000080, %ecx
    rdmsr
    orl     $0x900, %eax
    wrmsr
    movl    %cr0, %eax
    orl     $0x80010000, %eax
    movl    %eax, %cr0
    ljmpl   *(t_uzak64 - trambolin_basi)(%ebx)
    .code64
t_kip64:
    movl    %ebx, %ebx
    movq    (t_yigin - trambolin_basi)(%rbx), %rsp
    movq    (t_no - trambolin_basi)(%rbx), %rdi
    movq    (t_giris - trambolin_basi)(%rbx), %rax
    xorl    %ebp, %ebp
    pushq   $0
    jmpq    *%rax
    .balign 16
t_gdt:
    .quad   0
    .quad   0x00CF9A000000FFFF
    .quad   0x00CF92000000FFFF
    .quad   0x00AF9A000000FFFF
t_gdt_sonu:
t_gdtr:
    .word   t_gdt_sonu - t_gdt - 1
    .long   0
t_uzak32:
    .long   0
    .word   0x08
t_uzak64:
    .long   0
    .word   0x18
    .balign 8
trambolin_param:
t_pml4:
    .quad   0
t_yigin:
    .quad   0
t_giris:
    .quad   0
t_no:
    .quad   0
trambolin_sonu:

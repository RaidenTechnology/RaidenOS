    .section .text
    .global gdt_yukle
    .type gdt_yukle, @function
gdt_yukle:
    lgdt    (%rdi)
    movw    %dx, %ds
    movw    %dx, %es
    movw    %dx, %ss
    movw    %dx, %fs
    movw    %dx, %gs
    popq    %rax
    movzwq  %si, %rsi
    pushq   %rsi
    pushq   %rax
    lretq
    .size gdt_yukle, . - gdt_yukle

    .global tss_yukle
    .type tss_yukle, @function
tss_yukle:
    ltr     %di
    ret
    .size tss_yukle, . - tss_yukle

    .global idt_yukle
    .type idt_yukle, @function
idt_yukle:
    lidt    (%rdi)
    ret
    .size idt_yukle, . - idt_yukle

/*
 * C++'tan çağrılan, assembly dışında yazılamayan CPU işlemleri.
 * System V: argümanlar rdi, rsi, rdx...
 */

    .section .text

/* void gdt_yukle(const TabloIsaretcisi* gdt, uint16_t kod, uint16_t veri) */
    .global gdt_yukle
    .type gdt_yukle, @function
gdt_yukle:
    lgdt    (%rdi)

    movw    %dx, %ds
    movw    %dx, %es
    movw    %dx, %ss
    movw    %dx, %fs
    movw    %dx, %gs

    /* CS'ye mov ile yazılamaz. Yığına "seçici, dönüş adresi" koyup uzak
     * dönüş (lretq) yaparak CS'yi yeni GDT'den yükletiyoruz. */
    popq    %rax                /* bizi çağıranın dönüş adresi */
    movzwq  %si, %rsi
    pushq   %rsi
    pushq   %rax
    lretq
    .size gdt_yukle, . - gdt_yukle

/* void tss_yukle(uint16_t secici) */
    .global tss_yukle
    .type tss_yukle, @function
tss_yukle:
    ltr     %di
    ret
    .size tss_yukle, . - tss_yukle

/* void idt_yukle(const TabloIsaretcisi* idt) */
    .global idt_yukle
    .type idt_yukle, @function
idt_yukle:
    lidt    (%rdi)
    ret
    .size idt_yukle, . - idt_yukle

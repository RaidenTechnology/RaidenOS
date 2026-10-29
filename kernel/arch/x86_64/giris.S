/*
 * Çekirdeğin ilk komutu. Yükleyici buraya System V çağrı kuralıyla gelir:
 *   rdi = BootInfo* (kimlik eşlemeli fiziksel adres)
 * Kesmeler kapalı, sayfalama yükleyicinin tablolarıyla açık.
 *
 * Yükleyicinin yığını firmware belleğinde; ona güvenmeyip kendi yığınımıza
 * geçiyoruz.
 */

    .section .bss
    .balign 16
yigin_alt:
    .skip 64 * 1024
yigin_ust:

    .section .text.giris, "ax"
    .global _start
    .type _start, @function
_start:
    cli
    leaq    yigin_ust(%rip), %rsp
    xorl    %ebp, %ebp              /* yığın izi burada bitsin */
    call    cekirdek_main           /* rdi hâlâ BootInfo* */

    /* cekirdek_main dönmemeli; dönerse güvenle dur. */
1:  cli
    hlt
    jmp     1b
    .size _start, . - _start

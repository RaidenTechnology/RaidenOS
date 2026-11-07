/*
 * Halka 3 ile çekirdek arasındaki iki kapı.
 *
 * syscall yığın değiştirmez: rsp hâlâ sürecin (ve süreç oraya ne isterse koyar).
 * Bu yüzden çekirdek yığınına geçene kadar hiçbir şey itilmez; FMASK IF'i
 * temizlediği için arada kesme de gelemez. Geçici alan ve yığın tepesi çekirdek
 * başına (yerel.hpp): swapgs ile gs çekirdeğin bloğunu gösterir, gs:8 sürecin
 * rsp'si için geçici yer, gs:16 şu anki görevin çekirdek yığını. Dönüşte
 * swapgs sürecin GS tabanını (hep 0) geri koyar.
 *
 * Çağrı düzeni: rax numara, rdi rsi rdx r10 argüman, rax sonuç. rcx ve r11'i
 * işlemci bozar (dördüncü argüman bu yüzden rcx'te değil); rdi, rsi, rdx, r8-r10
 * dönüşte sıfırlanır (çekirdek değeri sızmasın).
 * rbx, rbp, r12-r15 korunur.
 */
    .text
    .global syscall_giris
    .type syscall_giris, @function
syscall_giris:
    swapgs
    movq    %rsp, %gs:8
    movq    %gs:16, %rsp
    pushq   %gs:8
    pushq   %rcx                    /* sürecin rip'i */
    pushq   %r11                    /* sürecin rflags'i */
    pushq   %rbp
    xorl    %ebp, %ebp              /* yığın izi burada bitsin */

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
    /* rcx kanonik olmasaydı sysret halka 0'da, sürecin rsp'siyle #GP verirdi.
     * rcx, syscall komutundan sonraki adres; süreç KULLANICI_UST'ün üstünde kod
     * bulunduramaz (vmm::alan_sayfa_ekle reddeder), yani bu olamaz. */
    sysretq
    .size syscall_giris, . - syscall_giris

/*
 * void kullaniciya_gir(rip, rsp): halka 3'e ilk iniş. iretq'in beklediği
 * çerçeveyi kurar; yazmaçlarda çekirdekten bir şey kalmasın diye hepsi silinir.
 */
    .global kullaniciya_gir
    .type kullaniciya_gir, @function
kullaniciya_gir:
    cli
    pushq   $0x1B                   /* SS: gdt::KULLANICI_VERI */
    pushq   %rsi
    pushq   $0x202                  /* RFLAGS: IF açık, IOPL 0 */
    pushq   $0x23                   /* CS: gdt::KULLANICI_KOD */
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
    swapgs                          /* çekirdek bloğu KERNEL_GS_BASE'e, süreç tabanı 0 */
    iretq
    .size kullaniciya_gir, . - kullaniciya_gir

/*
 * Uygulama işlemcisi (AP) başlangıç trambolini.
 *
 * Bu bayt dizisi çalıştırılmaz, kopyalanır: smp.cpp onu 1 MiB altındaki bir
 * sayfaya (T) yazar ve AP'ye SIPI ile o sayfanın numarasını yollar. AP gerçek
 * kipte (16 bit) CS = T >> 4, IP = 0 ile uyanır; buradan korumalı kipe (32 bit),
 * oradan uzun kipe (64 bit) geçip çekirdekteki smp_ap_giris'e atlar.
 *
 * Kod konumdan bağımsız: T derleme anında bilinmez. ebx = CS << 4 = T bir kez
 * hesaplanır, 32 ve 64 bit kipte bütün veri erişimleri T + ofset ile yapılır.
 * Mutlak adres isteyen üç alan (GDTR tabanı, iki uzak atlama hedefi) en başta
 * çalışırken doldurulur.
 *
 * Sayfalama açıldığı an sıradaki komut hâlâ T'nin fiziksel adresinde: bu adres
 * eşli olmalı. Bu yüzden trambolinin kendi PML4'ü var (smp.cpp kurar): [0]
 * ilk 2 MiB'ı kimlik eşler, [256–511] çekirdeğin üst yarısıdır. Çekirdeğe
 * atlandıktan sonra AP asıl çekirdek köküne geçer; kimlik eşlemesi yalnızca
 * burada yaşar.
 *
 * 32 bit kipte CR3'e 32 bitlik adres yazılabilir: trambolin PML4'ü 1 MiB
 * altında olduğu için sorun değil.
 */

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
    shll    $4, %ebx                            /* ebx = T (fiziksel) */

    leal    (t_gdt - trambolin_basi)(%ebx), %eax
    movl    %eax, (t_gdtr - trambolin_basi + 2)
    leal    (t_kip32 - trambolin_basi)(%ebx), %eax
    movl    %eax, (t_uzak32 - trambolin_basi)
    leal    (t_kip64 - trambolin_basi)(%ebx), %eax
    movl    %eax, (t_uzak64 - trambolin_basi)

    lgdtl   (t_gdtr - trambolin_basi)
    movl    %cr0, %eax
    orl     $1, %eax                            /* PE: korumalı kip */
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
    orl     $0x20, %eax                         /* PAE: uzun kipin ön koşulu */
    movl    %eax, %cr4
    movl    (t_pml4 - trambolin_basi)(%ebx), %eax
    movl    %eax, %cr3

    /* EFER.LME (uzun kip) ve NXE: NXE kapalıyken çekirdek tablolarındaki
     * bit 63 "ayrılmış bit" sayfa hatası verirdi. */
    movl    $0xC0000080, %ecx
    rdmsr
    orl     $0x900, %eax
    wrmsr

    movl    %cr0, %eax
    orl     $0x80010000, %eax                   /* PG | WP */
    movl    %eax, %cr0
    ljmpl   *(t_uzak64 - trambolin_basi)(%ebx)

    .code64
t_kip64:
    movl    %ebx, %ebx                          /* üst 32 bit kip geçişinde tanımsız */
    movq    (t_yigin - trambolin_basi)(%rbx), %rsp
    movq    (t_no - trambolin_basi)(%rbx), %rdi
    movq    (t_giris - trambolin_basi)(%rbx), %rax
    xorl    %ebp, %ebp                          /* yığın izi burada bitsin */
    pushq   $0                                  /* sahte dönüş adresi: rsp+8 16'ya hizalı */
    jmpq    *%rax

    .balign 16
t_gdt:
    .quad   0
    .quad   0x00CF9A000000FFFF                  /* 0x08: 32 bit kod */
    .quad   0x00CF92000000FFFF                  /* 0x10: veri */
    .quad   0x00AF9A000000FFFF                  /* 0x18: 64 bit kod */
t_gdt_sonu:
t_gdtr:
    .word   t_gdt_sonu - t_gdt - 1
    .long   0                                   /* taban: çalışırken T + t_gdt */
t_uzak32:
    .long   0
    .word   0x08
t_uzak64:
    .long   0
    .word   0x18

    /* smp.cpp'deki TramParam ile aynı düzen. */
    .balign 8
trambolin_param:
t_pml4:
    .quad   0                                   /* trambolin PML4'ünün fiziksel adresi */
t_yigin:
    .quad   0                                   /* AP'nin ilk rsp'si (çekirdek sanal) */
t_giris:
    .quad   0                                   /* smp_ap_giris */
t_no:
    .quad   0                                   /* çekirdek sırası, rdi olarak geçer */
trambolin_sonu:

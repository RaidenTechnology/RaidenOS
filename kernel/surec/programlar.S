/*
 * Gömülü kullanıcı programları. Çekirdek için bunlar yalnızca veridir (.rodata,
 * NX): surec.cpp baytları sürecin kod sayfasına kopyalar, süreç 0x400000'den
 * çalıştırır. Bu yüzden her program konumdan bağımsız ve yazılabilir verisi yok;
 * bellek olarak yalnızca yığını var. İlk bayt giriş noktası.
 *
 * Dosya sistemi ve ELF yükleyici gelince bu dosya gider.
 */

.macro CAGRI no
    movl    $\no, %eax
    syscall
.endm

.macro BITIR kod
    movl    $\kod, %edi
    CAGRI   0
    ud2
.endm

.macro YAZ_METIN
    leaq    1f(%rip), %rdi
    movl    $(2f - 1f), %esi
    CAGRI   1
.endm

.macro BAS ad
    .global prog_\ad
prog_\ad:
.endm

.macro SON ad
    .global prog_\ad\()_son
prog_\ad\()_son:
.endm

/* Her biri tek komutla ölen programlar. */
.macro COKEN ad komut:vararg
BAS \ad
    \komut
    BITIR   99
SON \ad
.endm

    .section .rodata

BAS merhaba
    YAZ_METIN
    BITIR   0
1:  .ascii  "Merhaba, halka 3'ten!\n"
2:
SON merhaba

BAS sayac
    movl    $5, %ebx
3:  YAZ_METIN
    movl    $500, %edi
    CAGRI   2
    decl    %ebx
    jnz     3b
    BITIR   0
1:  .ascii  "sayac: tik\n"
2:
SON sayac

BAS dongu
    jmp     prog_dongu
SON dongu

/* Yığına kendi kimliğini koyar, uyur, geri okur. Aynı sanal adres süreçler
 * arasında paylaşılsaydı öteki sürecin kimliğini görürdü. */
BAS ayni_adres
    CAGRI   4
    movq    %rax, %rbx
    pushq   %rbx
    movl    $5, %r12d
3:  movl    $20, %edi
    CAGRI   2
    cmpq    %rbx, (%rsp)
    jne     4f
    decl    %r12d
    jnz     3b
    BITIR   0
4:  BITIR   1
SON ayni_adres

/* Kötü sistem çağrıları süreci de çekirdeği de düşürmemeli, hata kodu dönmeli.
 * Çıkış kodu, tutmayan adımın numarası. */
BAS cagri_sinama
    movl    $1, %ebx
    movabsq $0xFFFFFFFF80000000, %rdi   /* çekirdek metni */
    movl    $8, %esi
    CAGRI   1
    cmpq    $-14, %rax
    jne     9f

    movl    $2, %ebx
    xorl    %edi, %edi                  /* null */
    movl    $1, %esi
    CAGRI   1
    cmpq    $-14, %rax
    jne     9f

    movl    $3, %ebx
    movabsq $0x00007FFFFFFFFFFF, %rdi   /* kullanıcı sınırını aşan */
    movl    $2, %esi
    CAGRI   1
    cmpq    $-14, %rax
    jne     9f

    movl    $4, %ebx
    movq    $-1, %rdi                   /* adres + boy taşması */
    movl    $2, %esi
    CAGRI   1
    cmpq    $-14, %rax
    jne     9f

    movl    $5, %ebx
    leaq    prog_cagri_sinama(%rip), %rdi
    movl    $0x100000, %esi             /* boy sınırı */
    CAGRI   1
    cmpq    $-22, %rax
    jne     9f

    movl    $6, %ebx
    leaq    -1(%rsp), %rdi              /* yığının sonundan eşlenmemişe taşıyor */
    movl    $2, %esi
    CAGRI   1
    cmpq    $-14, %rax
    jne     9f

    movl    $7, %ebx
    movl    $999, %edi
    CAGRI   999                         /* olmayan çağrı */
    cmpq    $-38, %rax
    jne     9f

    movl    $8, %ebx
    movq    $-1, %rdi                   /* uyku sınırı */
    CAGRI   2
    cmpq    $-22, %rax
    jne     9f

    /* Çekirdek değeri yazmaçlarda kalmamalı. */
    movl    $9, %ebx
    movq    $-1, %r8
    movq    $-1, %r9
    movq    $-1, %r10
    movq    $-1, %rdx
    CAGRI   4
    orq     %r8, %rdx
    orq     %r9, %rdx
    orq     %r10, %rdx
    orq     %rdi, %rdx
    orq     %rsi, %rdx
    jnz     9f

    /* Korunması gerekenler korunmalı. */
    movl    $10, %ebx
    movabsq $0x1122334455667788, %r12
    movq    %r12, %r13
    movl    $3, %edi
    CAGRI   2
    cmpq    %r12, %r13
    jne     9f
    movabsq $0x1122334455667788, %rax
    cmpq    %rax, %r12
    jne     9f

    BITIR   0
9:  movl    %ebx, %edi
    CAGRI   0
    ud2
SON cagri_sinama

/* Kimliğini XMM0, XMM15 ve x87'ye koyar, uyur, geri okur. Süreç geçişi yazmaçları
 * saklamasaydı öteki sürecin değerini görürdü. */
BAS fpu_sakla
    CAGRI   4
    movq    %rax, %rbx
    movq    %rax, %xmm0
    movq    %rax, %xmm15
    pushq   %rax
    fildq   (%rsp)
    movl    $20, %r12d
3:  movl    $3, %edi
    CAGRI   2
    movq    %xmm0, %rax
    cmpq    %rbx, %rax
    jne     4f
    movq    %xmm15, %rax
    cmpq    %rbx, %rax
    jne     4f
    fistpq  (%rsp)
    cmpq    %rbx, (%rsp)
    jne     5f
    fildq   (%rsp)
    decl    %r12d
    jnz     3b
    BITIR   0
4:  BITIR   1
5:  BITIR   2
SON fpu_sakla

/* Yeni süreçte bütün XMM'ler sıfır, MXCSR varsayılan olmalı. */
.macro XMM_TOPLA n
    movdqu  %xmm\n, -16(%rsp)
    orq     -16(%rsp), %rbx
    orq     -8(%rsp), %rbx
.endm

BAS fpu_temiz
    xorl    %ebx, %ebx
    XMM_TOPLA 0
    XMM_TOPLA 1
    XMM_TOPLA 2
    XMM_TOPLA 3
    XMM_TOPLA 4
    XMM_TOPLA 5
    XMM_TOPLA 6
    XMM_TOPLA 7
    XMM_TOPLA 8
    XMM_TOPLA 9
    XMM_TOPLA 10
    XMM_TOPLA 11
    XMM_TOPLA 12
    XMM_TOPLA 13
    XMM_TOPLA 14
    XMM_TOPLA 15
    testq   %rbx, %rbx
    jnz     4f
    stmxcsr -4(%rsp)
    cmpl    $0x1F80, -4(%rsp)
    jne     5f
    BITIR   0
4:  BITIR   1
5:  BITIR   2
SON fpu_temiz

BAS sse_istisna
    movl    $0, -4(%rsp)                /* bütün SSE hataları maskesiz */
    ldmxcsr -4(%rsp)
    pxor    %xmm0, %xmm0
    pxor    %xmm1, %xmm1
    divsd   %xmm1, %xmm0
    BITIR   99
SON sse_istisna

BAS x87_istisna
    movw    $0x0040, -2(%rsp)           /* bütün x87 hataları maskesiz */
    fldcw   -2(%rsp)
    fldz
    fldz
    fdivrp
    fwait
    BITIR   99
SON x87_istisna

COKEN null_oku          movq 0, %rax
BAS cekirdek_oku
    movabsq $0xFFFFFFFF80000000, %rax
    movq    (%rax), %rbx
    BITIR   99
SON cekirdek_oku
BAS hhdm_yaz
    movabsq $0xFFFF800000100000, %rax   /* bütün fiziksel bellek buradan görünür */
    movq    %rax, (%rax)
    BITIR   99
SON hhdm_yaz
BAS cekirdek_calistir
    movabsq $0xFFFFFFFF80000000, %rax
    jmp     *%rax
SON cekirdek_calistir
BAS kod_yaz
    leaq    prog_kod_yaz(%rip), %rax
    movq    %rax, (%rax)
    BITIR   99
SON kod_yaz
BAS yigin_calistir
    pushq   $0xC3                       /* ret */
    jmp     *%rsp
SON yigin_calistir
BAS yigin_tasma
    pushq   $0
    jmp     prog_yigin_tasma
SON yigin_tasma
BAS kotu_rsp
    movabsq $0xFFFFFFFF80001000, %rsp   /* push çekirdek metninin içine denk gelsin */
    movl    $1, %edi
    CAGRI   2
    pushq   $0
    BITIR   99
SON kotu_rsp
BAS kanonik_olmayan_rsp
    movabsq $0x0000800000001000, %rsp   /* push'tan sonra da kanonik değil */
    movl    $1, %edi
    CAGRI   2
    pushq   $0
    BITIR   99
SON kanonik_olmayan_rsp

/* swapgs sınaması (yerel.hpp): süreç gs'ye kendi seçicisini yükler, bir syscall
 * yapar, sonra halka 3'te döner ki zamanlayıcı kesmeleri burada yakalasın.
 * Çekirdek her girişte kendi bloğunu, her çıkışta sürecin tabanını (0) geri
 * koymalı: gs:0x10 okuması 0x10 adresinde sayfa hatası verir. Çekirdek bloğunun
 * adresi sızsaydı hata başka (çekirdek) bir adreste olurdu. */
BAS gs_oku
    movw    $0x1B, %ax                  /* gdt::KULLANICI_VERI: taban 0 */
    movw    %ax, %gs
    movl    $1, %edi
    CAGRI   2                           /* SYS_UYU 1 ms */
    movl    $20000000, %ecx
1:  decl    %ecx
    jnz     1b
    movq    %gs:0x10, %rax
    BITIR   99
SON gs_oku

COKEN cli_dene          cli
COKEN hlt_dene          hlt
COKEN port_dene         outb %al, $0x80
COKEN cr3_dene          movq %cr3, %rax
COKEN sysret_dene       sysretq
COKEN int_dene          int $0x30
COKEN int3_dene         int3
COKEN gecersiz_komut    ud2
BAS sifira_bol
    xorl    %ecx, %ecx
    xorl    %edx, %edx
    movl    $1, %eax
    divl    %ecx
    BITIR   99
SON sifira_bol

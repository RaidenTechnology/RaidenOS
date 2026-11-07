/*
 * Kesme ve istisna girişleri.
 *
 * Her vektörün kendi küçük girişi var; hepsi yığını aynı biçime getirip
 * kesme_ortak'a atlar. CPU bazı istisnalarda bir hata kodu iter, bazılarında
 * itmez: yığın her durumda aynı görünsün diye itmeyenler için 0 itiyoruz.
 *
 * kesme_ortak'tan sonra yığın, kesme.hpp'deki KesmeCercevesi ile birebir aynı:
 *   (düşük adres) r15 ... rax, vektor, hata_kodu, rip, cs, rflags, rsp, ss
 */

.macro HATA_KODSUZ n
kesme_\n:
    pushq   $0
    pushq   $\n
    jmp     kesme_ortak
.endm

.macro HATA_KODLU n
kesme_\n:
    pushq   $\n
    jmp     kesme_ortak
.endm

    .section .text

HATA_KODSUZ 0       /* #DE bölme */
HATA_KODSUZ 1       /* #DB hata ayıklama */
HATA_KODSUZ 2       /* NMI */
HATA_KODSUZ 3       /* #BP kesme noktası */
HATA_KODSUZ 4       /* #OF taşma */
HATA_KODSUZ 5       /* #BR sınır */
HATA_KODSUZ 6       /* #UD geçersiz komut */
HATA_KODSUZ 7       /* #NM aygıt yok */
HATA_KODLU  8       /* #DF çift hata (kod hep 0) */
HATA_KODSUZ 9       /* eski: yardımcı işlemci segment aşımı */
HATA_KODLU  10      /* #TS geçersiz TSS */
HATA_KODLU  11      /* #NP segment yok */
HATA_KODLU  12      /* #SS yığın segmenti */
HATA_KODLU  13      /* #GP genel koruma */
HATA_KODLU  14      /* #PF sayfa hatası */
HATA_KODSUZ 15
HATA_KODSUZ 16      /* #MF x87 */
HATA_KODLU  17      /* #AC hizalama */
HATA_KODSUZ 18      /* #MC makine denetimi */
HATA_KODSUZ 19      /* #XM SIMD */
HATA_KODSUZ 20      /* #VE sanallaştırma */
HATA_KODLU  21      /* #CP denetim koruması */
HATA_KODSUZ 22
HATA_KODSUZ 23
HATA_KODSUZ 24
HATA_KODSUZ 25
HATA_KODSUZ 26
HATA_KODSUZ 27
HATA_KODSUZ 28      /* #HV */
HATA_KODLU  29      /* #VC */
HATA_KODLU  30      /* #SX güvenlik */
HATA_KODSUZ 31

/*
 * Donanım ve yazılım kesmeleri (32–255): hiçbiri hata kodu itmez. 224 ayrı
 * ad yerine her giriş 16 bayta hizalı; vektör v'nin girişi
 * kesme_donanim_basi + (v - 32) * 16 (kesme.cpp böyle hesaplar).
 */
    .balign 16
    .global kesme_donanim_basi
kesme_donanim_basi:
    .set vektor, 32
    .rept 224
    .balign 16
    pushq   $0
    pushq   $vektor
    jmp     kesme_ortak
    .set vektor, vektor + 1
    .endr

/*
 * Buraya gelindiğinde CPU'nun ittiği 5 sözcük + hata kodu + vektör = 56 bayt.
 * 15 yazmaç daha (120 bayt) → 176 bayt; CPU girişte yığını 16'ya hizaladığı
 * için call anında rsp yine 16'nın katı, System V'nin istediği gibi.
 */
kesme_ortak:
    /* Halka 3'ten geldiysek gs sürecin: çekirdek bloğunu geri al (yerel.hpp).
     * Yığında: vektör, hata kodu, rip, cs. */
    testb   $3, 24(%rsp)
    jz      1f
    swapgs
1:
    pushq   %rax
    pushq   %rbx
    pushq   %rcx
    pushq   %rdx
    pushq   %rsi
    pushq   %rdi
    pushq   %rbp
    pushq   %r8
    pushq   %r9
    pushq   %r10
    pushq   %r11
    pushq   %r12
    pushq   %r13
    pushq   %r14
    pushq   %r15

    movq    %rsp, %rdi          /* KesmeCercevesi* */
    cld                         /* System V: yön bayrağı temiz */
    call    kesme_isle
    /* Yığın izinde bu dönüş adresi görülürse altında bir Cerceve vardır:
     * cokme.cpp oradan kesilen kodun RIP'ini de basar. */
    .global kesme_ortak_donus
kesme_ortak_donus:

    popq    %r15
    popq    %r14
    popq    %r13
    popq    %r12
    popq    %r11
    popq    %r10
    popq    %r9
    popq    %r8
    popq    %rbp
    popq    %rdi
    popq    %rsi
    popq    %rdx
    popq    %rcx
    popq    %rbx
    popq    %rax
    addq    $16, %rsp           /* vektör + hata kodu */
    testb   $3, 8(%rsp)         /* halka 3'e dönüyorsak gs yine sürecin */
    jz      1f
    swapgs
1:
    iretq

    .section .rodata
    .balign 8
    .global kesme_girisleri
kesme_girisleri:
    .quad kesme_0,  kesme_1,  kesme_2,  kesme_3,  kesme_4,  kesme_5,  kesme_6,  kesme_7
    .quad kesme_8,  kesme_9,  kesme_10, kesme_11, kesme_12, kesme_13, kesme_14, kesme_15
    .quad kesme_16, kesme_17, kesme_18, kesme_19, kesme_20, kesme_21, kesme_22, kesme_23
    .quad kesme_24, kesme_25, kesme_26, kesme_27, kesme_28, kesme_29, kesme_30, kesme_31

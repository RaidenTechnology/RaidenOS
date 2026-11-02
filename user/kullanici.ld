/*
 * Kullanıcı programları: alt yarıda, 4 MiB'tan başlar. Her segment kendi
 * sayfalarında: çekirdek bir sayfaya tek izin verir (W^X), iki segmentin aynı
 * sayfayı paylaştığı dosyayı reddeder (kernel/surec/elf.cpp).
 */
ENTRY(_start)

PHDRS
{
    metin   PT_LOAD FLAGS(5);   /* R-X */
    salt    PT_LOAD FLAGS(4);   /* R-- */
    veri    PT_LOAD FLAGS(6);   /* RW- */
}

SECTIONS
{
    . = 0x400000;
    .text : { *(.text.giris) *(.text .text.*) } :metin

    . = ALIGN(4096);
    .rodata : { *(.rodata .rodata.*) } :salt

    . = ALIGN(4096);
    .data : { *(.data .data.*) } :veri
    .bss : { *(.bss .bss.* COMMON) } :veri

    /DISCARD/ : { *(.comment) *(.note .note.*) *(.eh_frame .eh_frame_hdr) }
}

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
    yigin   PT_LOAD FLAGS(6);   /* RW-: büyük yığın isteyen programlarda */
}

SECTIONS
{
    . = 0x400000;
    .text : { *(.text.giris) *(.text .text.*) } :metin

    . = ALIGN(4096);
    .rodata : {
        *(.rodata .rodata.*)
        . = ALIGN(8);
        __init_array_bas = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) .init_array))
        __init_array_son = .;
    } :salt
    .eh_frame_hdr : { __eh_frame_hdr_bas = .; *(.eh_frame_hdr) } :salt
    .eh_frame : { KEEP(*(.eh_frame)) } :salt
    .gcc_except_table : { *(.gcc_except_table .gcc_except_table.*) } :salt

    . = ALIGN(4096);
    .data : { *(.data .data.*) } :veri
    .bss : { *(.bss .bss.* COMMON) } :veri

    /* Aradaki sayfa eşlenmez: taşan yığın .bss'i ezmek yerine #PF ile ölür. */
    . = ALIGN(4096) + 4096;
    __yigin_bas = .;
    .yigin (NOLOAD) : { *(.yigin) } :yigin
    __yigin_son = .;

    /DISCARD/ : { *(.comment) *(.note .note.*) }
}

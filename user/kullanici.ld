ENTRY(_start)
PHDRS
{
    metin   PT_LOAD FLAGS(5);
    salt    PT_LOAD FLAGS(4);
    veri    PT_LOAD FLAGS(6);
    yigin   PT_LOAD FLAGS(6);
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
    . = ALIGN(4096) + 4096;
    __yigin_bas = .;
    .yigin (NOLOAD) : { *(.yigin) } :yigin
    __yigin_son = .;
    /DISCARD/ : { *(.comment) *(.note .note.*) }
}

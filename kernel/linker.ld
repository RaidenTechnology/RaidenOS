/*
 * Çekirdek sanal adres alanının son 2 GiB'ına bağlanır ("higher half").
 * -mcmodel=kernel bu bölgeyi varsayar: tüm adresler işaretli 32 bit
 * yer değiştirmeyle (sign-extended) ulaşılabilir.
 *
 * Taban boot/bootinfo.h içindeki CEKIRDEK_SANAL_TABAN ile aynı olmalı.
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
    . = 0xFFFFFFFF80000000;
    __cekirdek_basi = .;

    .text : ALIGN(4096) {
        *(.text.giris)
        *(.text .text.*)
    } :metin

    /* Bölüm sınırları sayfa hizalı: kernel/bellek/sanal.cpp her bölgeye
     * ayrı izin (W^X) veriyor, bir sayfa iki bölgeye bölünemez. */
    . = ALIGN(4096);
    __metin_sonu = .;

    .rodata : ALIGN(4096) {
        *(.rodata .rodata.*)
        *(.got .got.plt)    /* Rust'ın core'u dış çağrıları GOT'tan yapar; bağlantıda dolar, salt okunur */
    } :salt

    .init_array : ALIGN(8) {
        __init_array_basi = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_sonu = .;
    } :salt

    . = ALIGN(4096);
    __salt_sonu = .;

    .data : ALIGN(4096) {
        *(.data .data.*)
    } :veri

    .bss : ALIGN(16) {
        *(COMMON)
        *(.bss .bss.*)
    } :veri

    . = ALIGN(4096);
    __cekirdek_sonu = .;

    /DISCARD/ : {
        *(.comment)
        *(.note .note.*)
        *(.eh_frame .eh_frame_hdr)
    }
}

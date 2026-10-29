/*
 * Yükleyici → çekirdek sözleşmesi.
 *
 * Bu başlık hem C yükleyicide (mingw, MS ABI) hem C++ çekirdekte (clang,
 * System V) derlenir. Yalnızca sabit genişlikli tamsayılar kullan; alan
 * eklersen BOOTINFO_SURUM'u artır. Boyut her iki tarafta da derleme anında
 * denetlenir, tek tarafı güncellemek derlemeyi kırar.
 */
#ifndef RAIDEN_BOOTINFO_H
#define RAIDEN_BOOTINFO_H

#include <stdint.h>

#define BOOTINFO_IMZA   0x4E45444941520A0AULL   /* "\n\nRAIDEN" küçük-endian */
#define BOOTINFO_SURUM  1

/* Çekirdeğin bağlandığı sanal adres (linker.ld ile aynı olmalı). */
#define CEKIRDEK_SANAL_TABAN 0xFFFFFFFF80000000ULL

/* Piksel biçimi: 32 bit sözcükte bayt 0 hangi renk? */
enum {
    PIKSEL_BGRX = 0,   /* bayt 0 = mavi    (QEMU/OVMF, çoğu donanım) */
    PIKSEL_RGBX = 1    /* bayt 0 = kırmızı */
};

typedef struct {
    uint64_t taban;           /* fiziksel adres; çekirdeğe kimlik eşlemeli verilir */
    uint64_t boyut;           /* bayt */
    uint32_t genislik;
    uint32_t yukseklik;
    uint32_t satir_piksel;    /* bir satırdaki piksel sayısı (>= genislik) */
    uint32_t bicim;           /* PIKSEL_* */
} BootFramebuffer;

/* UEFI EFI_MEMORY_DESCRIPTOR ile aynı yerleşim. Çekirdek UEFI başlıklarını
 * görmesin diye burada kopyası var. */
typedef struct {
    uint32_t tip;             /* EFI_MEMORY_TYPE */
    uint32_t _bosluk;
    uint64_t fiziksel;
    uint64_t sanal;
    uint64_t sayfa_sayisi;    /* 4 KiB sayfa */
    uint64_t ozellik;
} BootBellekKaydi;

typedef struct {
    uint64_t imza;            /* BOOTINFO_IMZA */
    uint32_t surum;           /* BOOTINFO_SURUM */
    uint32_t _bosluk;

    BootFramebuffer ekran;

    /* ExitBootServices anındaki son bellek haritası. Kayıtlar arasında
     * sizeof(BootBellekKaydi) değil kayit_boyutu kadar ilerle. */
    uint64_t bellek_haritasi;  /* fiziksel adres, kimlik eşlemeli */
    uint64_t harita_boyutu;    /* bayt */
    uint64_t kayit_boyutu;

    /* Çekirdek imajının fiziksel yeri ve sanal karşılığı. */
    uint64_t cekirdek_fiziksel;
    uint64_t cekirdek_sanal;
    uint64_t cekirdek_boyut;

    uint64_t acpi_rsdp;        /* 0: bulunamadı */
} BootInfo;

#ifdef __cplusplus
static_assert(sizeof(BootBellekKaydi) == 40, "BootBellekKaydi yerlesimi");
static_assert(sizeof(BootInfo) == 104, "BootInfo yerlesimi");
#else
_Static_assert(sizeof(BootBellekKaydi) == 40, "BootBellekKaydi yerlesimi");
_Static_assert(sizeof(BootInfo) == 104, "BootInfo yerlesimi");
#endif

#endif

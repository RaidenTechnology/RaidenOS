/* ELF64: yükleyicinin çekirdek imajını okumak için ihtiyaç duyduğu kadarı. */
#ifndef RAIDEN_ELF_H
#define RAIDEN_ELF_H

#include <stdint.h>

#define ELF_SINIF_64      2
#define ELF_KUCUK_ENDIAN  1
#define ELF_TIP_EXEC      2
#define ELF_MAKINE_X86_64 62
#define PT_LOAD           1

typedef struct {
    uint8_t  e_ident[16];      /* 0x7F 'E' 'L' 'F', sınıf, bayt sırası, ... */
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;          /* program başlıkları dosyanın neresinde */
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;         /* dosyadaki bayt */
    uint64_t p_memsz;          /* bellekteki bayt; fazlası .bss, sıfırlanır */
    uint64_t p_align;
} Elf64_Phdr;

#endif

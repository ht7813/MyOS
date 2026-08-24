// SPDX-License-Identifier: GPL-2.0-only
/* elf64.h - Minimal ELF64 definitions for kernel loader */
#ifndef _ELF64_H
#define _ELF64_H

#include <stdint.h>

/* ELF identification indices */
#define EI_MAG0         0
#define EI_MAG1         1
#define EI_MAG2         2
#define EI_MAG3         3
#define EI_CLASS        4
#define EI_DATA         5
#define EI_VERSION      6
#define EI_OSABI        7
#define EI_ABIVERSION   8
#define EI_PAD          9
#define EI_NIDENT       16

/* ELF magic numbers */
#define ELFMAG0         0x7f
#define ELFMAG1         'E'
#define ELFMAG2         'L'
#define ELFMAG3         'F'

/* ELF class */
#define ELFCLASS64      2

/* ELF data encoding */
#define ELFDATA2LSB     1

/* ELF file types */
#define ET_EXEC         2
#define ET_DYN          3

/* Program header types */
#define PT_LOAD         1

/* ELF64 header */
typedef struct {
    unsigned char   e_ident[EI_NIDENT];
    uint16_t        e_type;
    uint16_t        e_machine;
    uint32_t        e_version;
    uint64_t        e_entry;
    uint64_t        e_phoff;
    uint64_t        e_shoff;
    uint32_t        e_flags;
    uint16_t        e_ehsize;
    uint16_t        e_phentsize;
    uint16_t        e_phnum;
    uint16_t        e_shentsize;
    uint16_t        e_shnum;
    uint16_t        e_shstrndx;
} Elf64_Ehdr;

/* ELF64 program header */
typedef struct {
    uint32_t        p_type;
    uint32_t        p_flags;
    uint64_t        p_offset;
    uint64_t        p_vaddr;
    uint64_t        p_paddr;
    uint64_t        p_filesz;
    uint64_t        p_memsz;
    uint64_t        p_align;
} Elf64_Phdr;

#endif /* _ELF64_H */

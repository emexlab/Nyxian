/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 emexlab
 *
 * This file is part of emex64.
 *
 * emex64 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * emex64 is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with emex64. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <sys/syslimits.h>

#define MAX_ALIGN_DEFAULT       0x1000

/*
 * the maximum length for a runpath
 * will be the PATH_MAX, since
 * UNIX...
 * also RPATH_MAX defines the maximum
 * size of the buffer including the
 * null terminator.
 */
#define RPATH_MAX               PATH_MAX

/*
 * the default shall always be the
 * loader path.
 */
#define RPATH_DEFAULT           "@loader_path"

#define EI_NIDENT               16
#define EI_CLASS                4
#define EI_DATA                 5

#define ELFCLASS64              2
#define ELFDATA2LSB             1
#define ET_EXEC                 2
#define ET_DYN                  3

#define EM_EMEX64               0x0E64

#define R_EMEX64_NONE           0
#define R_EMEX64_64             1
#define R_EMEX64_GLOB_DAT       8
#define R_EMEX64_JUMP_SLOT      9
#define R_EMEX64_RELATIVE       10

#define PT_LOAD                 1
#define PT_DYNAMIC              2
#define PF_X                    1

#define SHT_DYNSYM              11

#define SHN_UNDEF               0
#define SHN_ABS                 0xFFF1

#define STB_LOCAL               0
#define STB_GLOBAL              1
#define STB_WEAK                2

#define DT_NULL                 0
#define DT_NEEDED               1
#define DT_PLTRELSZ             2
#define DT_HASH                 4
#define DT_STRTAB               5
#define DT_SYMTAB               6
#define DT_RELA                 7
#define DT_RELASZ               8
#define DT_RELAENT              9
#define DT_STRSZ                10
#define DT_SYMENT               11
#define DT_INIT                 12
#define DT_FINI                 13
#define DT_RPATH                15
#define DT_PLTREL               20
#define DT_JMPREL               23
#define DT_INIT_ARRAY           25
#define DT_FINI_ARRAY           26
#define DT_INIT_ARRAYSZ         27
#define DT_RUNPATH              29
#define DT_GNU_HASH             0x6ffffef5

#define ELF64_R_SYM(i)          ((uint32_t)((i) >> 32))
#define ELF64_R_TYPE(i)         ((uint32_t)((i) & 0xffffffffUL))
#define ELF64_ST_BIND(i)        ((uint8_t)((i) >> 4))

#define ELF_SYMTAB_MAX_IMAGES   16
#define ELF_SYMTAB_MAX_MANUAL   32

#define E64_NATIVE_MASK         UINT64_C(0xFFFF000000000000)
#define E64_NATIVE_ARM64        UINT64_C(0xAA64000000000000)
#define E64_ADDRESS_MASK        UINT64_C(0x0000FFFFFFFFFFFF)

typedef struct {
    uint8_t e_ident[EI_NIDENT];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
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
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} Elf64_Phdr;

typedef struct {
    uint32_t sh_name;
    uint32_t sh_type;
    uint64_t sh_flags;
    uint64_t sh_addr;
    uint64_t sh_offset;
    uint64_t sh_size;
    uint32_t sh_link;
    uint32_t sh_info;
    uint64_t sh_addralign;
    uint64_t sh_entsize;
} Elf64_Shdr;

typedef struct {
    int64_t d_tag;
    uint64_t d_val;
} Elf64_Dyn;

typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t r_addend;
} Elf64_Rela;

typedef struct {
    uint32_t st_name;
    uint8_t st_info;
    uint8_t st_other;
    uint16_t st_shndx;
    uint64_t st_value;
    uint64_t st_size;
} Elf64_Sym;

typedef struct {
    /* paths for orientation */
    char executable_path[PATH_MAX]; /* the exact path of the binary */
    char loader_path[PATH_MAX];     /* the exact path of the loader */
    char rpath[PATH_MAX];           /* the exact path of the rpath */
    
    /* main properties */
    uint64_t allocation_base;
    uint64_t base;
    uint64_t span;
    uint64_t load_bias;
    uint64_t entry;
    
    /*
     * init array stuffs
     * yk constructors and shit.
     */
    uint64_t init_vaddr;
    uint64_t init_array_vaddr;
    size_t init_array_size;
    
    /* also needed sometimes */
    const Elf64_Sym *dynsym;
    size_t dynsym_count;
    const char *dynstr;
    size_t dynstr_size;
} elf_image_t;

typedef struct {
    const char *name;
    uint64_t addr;
} elf_manual_sym_t;

typedef struct {
    const elf_image_t *images[ELF_SYMTAB_MAX_IMAGES];
    size_t image_count;
    elf_manual_sym_t manual[ELF_SYMTAB_MAX_MANUAL];
    size_t manual_count;
} elf_symtab_t;

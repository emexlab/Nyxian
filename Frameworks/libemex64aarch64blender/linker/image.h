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

#include <sys/syslimits.h>
#include "elf.h"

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

/*
 * API to manage symbol table of emex64
 * ELF's.
 */
void elf_symtab_init(elf_symtab_t *tab);
bool elf_symtab_add_image(elf_symtab_t *tab, const elf_image_t *img);
bool elf_symtab_add_symbol(elf_symtab_t *tab, const char *name, uint64_t addr);
bool elf_symtab_lookup(const elf_symtab_t *tab, const char *name, uint64_t *addr_out);

/* API to load emex64 ELF's. */
const char *elf_load(const uint8_t *elf, size_t size, const elf_symtab_t *imports, elf_image_t *image_out, const char **missing_sym_out);

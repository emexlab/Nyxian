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

#include <stddef.h>
#include <stdint.h>
#include "types.h"
#include "image.h"

/*
 * API to manage symbol table of emex64
 * ELF's.
 */
void elf_symtab_init(elf_symtab_t *tab);
bool elf_symtab_add_image(elf_symtab_t *tab, const elf_image_t *img);
bool elf_symtab_add_symbol(elf_symtab_t *tab, const char *name, uint64_t addr);
bool elf_symtab_lookup(const elf_symtab_t *tab, const char *name, uint64_t *addr_out);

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
#include <os/lock.h>
#include "image.h"
#include "types.h"

typedef struct {
    elf_image_t *image;
    uint32_t refcnt;
} elf_handle_t;

typedef struct {
    /*
     * makes sure it is synchronized
     * properly for reference counts
     * and so on.
     */
    os_unfair_lock lock;
    
    /*
     * stores the info if initialized
     * if not then the API has to
     * initialize this entire structure.
     */
    bool initialized;
    
    /*
     * this holds all the handles
     * and their index.
     */
    struct {
        size_t count;
        size_t capacity;
        elf_handle_t **handles;
    } handle_storage;
    
    /*
     * has all symbols every image
     * in the list has registered.
     */
    elf_symtab_t symtab;
} elf_state_t;

elf_handle_t *elf_state_register_image(elf_image_t *image);
bool elf_state_unregister_image(elf_handle_t *handle);

elf_handle_t *elf_state_get_image_for_lib_rpath(const char *rpath);

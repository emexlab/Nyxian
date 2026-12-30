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

#include <stdlib.h>
#include <string.h>
#include "state.h"
#include "types.h"
#include "symtab.h"

#define kELFStateSlotChunkSize  16

static elf_state_t global_state = {
    .lock = OS_UNFAIR_LOCK_INIT,
    .initialized = false,
    .handle_storage = {
        .count = 0,
        .capacity = 0,
        .handles = NULL,
    },
    .symtab = {},
};

/* lock must be locked */
static bool __elf_state_init(void)
{
    if(global_state.initialized)
    {
        return true;
    }
    
    /*
     * we need a symbol table lol
     * so we can register symbols
     * and APIs and have other
     * shared objects import and
     * export API to eachother.
     */
    elf_symtab_init(&global_state.symtab);
    
    /* okay we are good. */
    global_state.initialized = true;
    return true;
}

/* lock must be locked */
static bool __elf_state_make_sure_slot(void)
{
    if(global_state.handle_storage.handles == NULL)
    {
        global_state.handle_storage.handles = calloc(kELFStateSlotChunkSize, sizeof(elf_handle_t*));
        if(global_state.handle_storage.handles == NULL)
        {
            /*
             * cause preparing failed and the caller
             * expects us to make sure one slot fits.
             */
            return false;
        }
        global_state.handle_storage.capacity += kELFStateSlotChunkSize;
    }
    else if(global_state.handle_storage.count == global_state.handle_storage.capacity)
    {
        /*
         * need new chunk of slots.
         */
        size_t new_capacity = global_state.handle_storage.capacity + kELFStateSlotChunkSize;
        void *new_handles = realloc(global_state.handle_storage.handles, new_capacity * sizeof(elf_handle_t*));
        if(new_handles == NULL)
        {
            /*
             * cause preparing failed and the caller
             * expects us to make sure one slot fits.
             */
            return false;
        }
        global_state.handle_storage.handles = new_handles;
        global_state.handle_storage.capacity = new_capacity;
    }
    else if(global_state.handle_storage.count > global_state.handle_storage.capacity)
    {
        /*
         * shall never happen, it means the
         * state is corrupted.
         */
        __builtin_trap();
    }
    return true;
}

elf_handle_t *elf_state_register_image(elf_image_t *image)
{
    if(image == NULL)
    {
        return NULL;
    }
    
    os_unfair_lock_lock(&global_state.lock);
    if(!__elf_state_init() ||
       !__elf_state_make_sure_slot())
    {
        os_unfair_lock_unlock(&global_state.lock);
        return NULL;
    }
    
    /* need a brand new handle */
    elf_handle_t *handle = calloc(1, sizeof(elf_handle_t));
    if(handle == NULL)
    {
        os_unfair_lock_unlock(&global_state.lock);
        return NULL;
    }
    handle->image = image;
    handle->refcnt = 1;
    
    /* this is the handle index */
    size_t index = global_state.handle_storage.count++;
    
    /* insert the handle */
    global_state.handle_storage.handles[index] = handle;
    os_unfair_lock_unlock(&global_state.lock);

    return handle;
}

bool elf_state_unregister_image(elf_handle_t *handle)
{
    if(handle == NULL)
    {
        return false;
    }
    
    os_unfair_lock_lock(&global_state.lock);
    if(!__elf_state_init())
    {
        os_unfair_lock_unlock(&global_state.lock);
        return false;
    }
    os_unfair_lock_unlock(&global_state.lock);
    
    return true;
}

elf_handle_t *elf_state_get_image_for_lib_rpath(const char *rpath)
{
    /* look if the rpath is empty */
    if(rpath == NULL || rpath[0] == '\0')
    {
        return NULL;
    }
    
    /* have to look it up */
    elf_handle_t *handle = NULL;
    
    os_unfair_lock_lock(&global_state.lock);
    if(!__elf_state_init())
    {
        os_unfair_lock_unlock(&global_state.lock);
        return NULL;
    }
    
    for(size_t index = 0; index < global_state.handle_storage.count; index++)
    {
        if(strncmp(rpath, global_state.handle_storage.handles[index]->image->rpath, sizeof(global_state.handle_storage.handles[index]->image->rpath)) == 0)
        {
            os_unfair_lock_unlock(&global_state.lock);
            return global_state.handle_storage.handles[index];
        }
    }
    
    os_unfair_lock_unlock(&global_state.lock);
    
    return handle;
}

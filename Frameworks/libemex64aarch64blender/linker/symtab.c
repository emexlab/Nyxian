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

#include <dlfcn.h>
#include "symtab.h"

static const char *get_dynstr_name(const char *dynstr,
                                   size_t dynstr_size,
                                   uint32_t offset)
{
    if(dynstr == 0 || (size_t)offset >= dynstr_size)
    {
        return 0;
    }
    for(size_t i = offset; i < dynstr_size; i++)
    {
        if(dynstr[i] == '\0')
        {
            return dynstr + offset;
        }
    }
    return 0;
}

static int sym_streq(const char *a,
                     const char *b)
{
    while(*a != '\0' && *b != '\0')
    {
        if(*a != *b)
        {
            return 0;
        }
        a++;
        b++;
    }
    return (*a == '\0' && *b == '\0');
}

void elf_symtab_init(elf_symtab_t *tab)
{
    if(tab == 0)
    {
        return;
    }
    tab->image_count = 0;
    tab->manual_count = 0;
}

bool elf_symtab_add_image(elf_symtab_t *tab,
                          const elf_image_t *img)
{
    if(tab == 0 || img == 0 || tab->image_count >= ELF_SYMTAB_MAX_IMAGES)
    {
        return false;
    }
    tab->images[tab->image_count++] = img;
    return true;
}

bool elf_symtab_add_symbol(elf_symtab_t *tab,
                           const char *name,
                           uint64_t addr)
{
    if(tab == 0 || name == 0 || tab->manual_count >= ELF_SYMTAB_MAX_MANUAL)
    {
        return false;
    }
    tab->manual[tab->manual_count].name = name;
    tab->manual[tab->manual_count].addr = addr;
    tab->manual_count++;
    return true;
}

static inline uintptr_t elf_native_lookup(const char *name)
{
    for(;;)
    {
        /* first raw */
        void *sym = dlsym(RTLD_DEFAULT, name);
        if(sym != NULL)
        {
            return ((uintptr_t)sym & E64_ADDRESS_MASK) | E64_NATIVE_ARM64;
        }
        
        /*
         * it could be prefixed with "_"
         * the prefix is deadly! >:3
         */
        if(name[0] == '_')
        {
            name++;
        }
        else
        {
            return 0;
        }
    }
}

bool elf_symtab_lookup(const elf_symtab_t *tab,
                       const char *name,
                       uint64_t *addr_out)
{
    if(tab == 0 || name == 0 || addr_out == 0)
    {
        return false;
    }
    
    for(size_t i = 0; i < tab->manual_count; i++)
    {
        if(sym_streq(tab->manual[i].name, name))
        {
            *addr_out = tab->manual[i].addr;
            return true;
        }
    }
    
    int found_weak = 0;
    uint64_t weak_addr = 0;
    
    for(size_t img_idx = 0; img_idx < tab->image_count; img_idx++)
    {
        const elf_image_t *img = tab->images[img_idx];
        const Elf64_Sym *syms = (const Elf64_Sym *)img->dynsym;
        if(syms == NULL || img->dynstr == NULL || img->dynsym_count <= 1)
        {
            continue;
        }
        
        for(size_t s = 1; s < img->dynsym_count; s++)
        {
            const Elf64_Sym *sym = &syms[s];
            if(sym->st_shndx == SHN_UNDEF)
            {
                continue;
            }
            
            uint8_t bind = ELF64_ST_BIND(sym->st_info);
            if(bind != STB_GLOBAL && bind != STB_WEAK)
            {
                continue;
            }
            
            const char *sym_name = get_dynstr_name(img->dynstr, img->dynstr_size, sym->st_name);
            if(sym_name == 0 || !sym_streq(sym_name, name))
            {
                continue;
            }
            
            uint64_t resolved = (sym->st_shndx == SHN_ABS) ? sym->st_value : (img->load_bias + sym->st_value);
            if(bind == STB_GLOBAL)
            {
                *addr_out = resolved;
                return true;
            }
            if(!found_weak)
            {
                found_weak = 1;
                weak_addr = resolved;
            }
        }
    }
    
    if(found_weak)
    {
        *addr_out = weak_addr;
        return true;
    }
    
    /* symbol must be resolved */
    *addr_out = elf_native_lookup(name);
    if(*addr_out != 0x0)
    {
        return true;
    }
    
    return false;
}

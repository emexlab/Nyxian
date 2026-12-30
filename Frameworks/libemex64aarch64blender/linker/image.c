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

#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/syslimits.h>
#include "dlopen.h"
#include "image.h"
#include "../engine/core.h"

static uint64_t align_up(uint64_t val,
                         uint64_t align)
{
    if(align <= 1)
    {
        return val;
    }
    return (val + align - 1) & ~(align - 1);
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

static size_t count_dynsym_gnu_hash(uint64_t load_bias,
                                    uint64_t gnu_hash_vaddr,
                                    uint64_t min_vaddr,
                                    uint64_t max_vaddr)
{
    if(gnu_hash_vaddr < min_vaddr || gnu_hash_vaddr + 16 > max_vaddr)
    {
        return 0;
    }

    const uint32_t *hdr = (const uint32_t *)(load_bias + gnu_hash_vaddr);
    uint32_t nbuckets = hdr[0];
    uint32_t symoffset = hdr[1];
    uint32_t bloom_size = hdr[2];

    uint64_t header_bytes = 16 + (uint64_t)bloom_size * sizeof(uint64_t) + (uint64_t)nbuckets * sizeof(uint32_t);
    if(header_bytes > max_vaddr - gnu_hash_vaddr)
    {
        return 0;
    }

    const uint32_t *buckets = (const uint32_t *)(load_bias + gnu_hash_vaddr + 16 + (uint64_t)bloom_size * sizeof(uint64_t));
    const uint32_t *chains  = buckets + nbuckets;

    uint32_t max_sym = 0;
    for(uint32_t i = 0; i < nbuckets; i++)
    {
        if(buckets[i] > max_sym)
        {
            max_sym = buckets[i];
        }
    }

    if(max_sym < symoffset)
    {
        return (size_t)symoffset;
    }

    uint64_t chains_vaddr = gnu_hash_vaddr + header_bytes;
    uint32_t chain_idx = max_sym - symoffset;

    while(1)
    {
        uint64_t entry_vaddr = chains_vaddr + (uint64_t)chain_idx * sizeof(uint32_t);
        if(entry_vaddr + sizeof(uint32_t) > max_vaddr)
        {
            return 0;
        }
        if(chains[chain_idx] & 1U)
        {
            return (size_t)symoffset + (size_t)chain_idx + 1;
        }
        chain_idx++;
    }
}

static size_t count_dynsym_shdr(const uint8_t *elf,
                               size_t size,
                               const Elf64_Ehdr *ehdr)
{
    if(ehdr->e_shoff == 0 || ehdr->e_shnum == 0 || ehdr->e_shentsize != sizeof(Elf64_Shdr))
    {
        return 0;
    }

    if(ehdr->e_shoff > size || (uint64_t)ehdr->e_shnum * sizeof(Elf64_Shdr) > size - ehdr->e_shoff)
    {
        return 0;
    }

    const uint8_t *shdrs = elf + ehdr->e_shoff;
    for(uint16_t i = 0; i < ehdr->e_shnum; i++)
    {
        Elf64_Shdr sh;
        memcpy(&sh, shdrs + (size_t)i * ehdr->e_shentsize, sizeof(sh));
        if(sh.sh_type == SHT_DYNSYM && sh.sh_entsize == sizeof(Elf64_Sym))
        {
            return (size_t)(sh.sh_size / sizeof(Elf64_Sym));
        }
    }

    return 0;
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

static const char *apply_rela_table(const Elf64_Rela *rela,
                                    size_t count,
                                    uint64_t load_bias,
                                    uint64_t min_vaddr,
                                    uint64_t max_vaddr,
                                    const Elf64_Sym *dynsym,
                                    size_t dynsym_count,
                                    const char *dynstr,
                                    size_t dynstr_size,
                                    const elf_symtab_t *imports,
                                    const char **missing_sym_out)
{
    for(size_t i = 0; i < count; i++)
    {
        uint32_t r_type = ELF64_R_TYPE(rela[i].r_info);
        uint32_t r_sym  = ELF64_R_SYM(rela[i].r_info);

        if(r_type == R_EMEX64_NONE)
        {
            continue;
        }
        if(rela[i].r_offset < min_vaddr || rela[i].r_offset + sizeof(uint64_t) > max_vaddr)
        {
            return "has an out-of-bounds relocation offset";
        }

        uint64_t *target = (uint64_t *)(load_bias + rela[i].r_offset);

        if(r_type == R_EMEX64_RELATIVE)
        {
            if(r_sym != 0)
            {
                return "has a symbol-indexed RELATIVE relocation";
            }
            *target = load_bias + (uint64_t)rela[i].r_addend;
            continue;
        }

        if(r_type != R_EMEX64_64 &&
           r_type != R_EMEX64_GLOB_DAT &&
           r_type != R_EMEX64_JUMP_SLOT)
        {
            return "contains an unsupported dynamic relocation";
        }

        if(dynsym == 0 || r_sym == 0 || (size_t)r_sym >= dynsym_count)
        {
            return "references an out-of-bounds dynamic symbol";
        }

        const Elf64_Sym *sym = &dynsym[r_sym];
        const char *sym_name = get_dynstr_name(dynstr, dynstr_size, sym->st_name);
        if(sym_name == 0)
        {
            return "has a corrupt symbol string offset";
        }

        uint64_t sym_addr = 0;
        bool resolved = false;

        if(ELF64_ST_BIND(sym->st_info) == STB_GLOBAL && imports != 0)
        {
            resolved = elf_symtab_lookup(imports, sym_name, &sym_addr);
        }

        if(!resolved)
        {
            if(sym->st_shndx != SHN_UNDEF)
            {
                sym_addr = (sym->st_shndx == SHN_ABS) ? sym->st_value : (load_bias + sym->st_value);
                resolved = true;
            }
            else if(imports != 0)
            {
                resolved = elf_symtab_lookup(imports, sym_name, &sym_addr);
            }
        }

        if(!resolved)
        {
            if(ELF64_ST_BIND(sym->st_info) == STB_WEAK)
            {
                sym_addr = 0;
            }
            else
            {
                if(missing_sym_out != 0)
                {
                    *missing_sym_out = sym_name;
                }
                return "has an unresolved symbol";
            }
        }

        *target = sym_addr + (uint64_t)rela[i].r_addend;
    }

    return NULL;
}

static const char *resolve_entry_vaddr(const Elf64_Ehdr *ehdr,
                                       const uint8_t *phdrs,
                                       uint64_t *entry_vaddr)
{
    int has_dynamic = 0;
    int has_delta = 0;
    int uniform_delta = 1;
    uint64_t delta = 0;
    unsigned int physical_matches = 0;
    uint64_t physical_entry = 0;

    for(uint16_t i = 0; i < ehdr->e_phnum; i++)
    {
        Elf64_Phdr phdr;
        memcpy(&phdr, phdrs + (size_t)i * ehdr->e_phentsize, sizeof(phdr));
        const Elf64_Phdr *ph = &phdr;

        if(ph->p_type == PT_DYNAMIC)
        {
            has_dynamic = 1;
        }
        if(ph->p_type != PT_LOAD || ph->p_memsz == 0)
        {
            continue;
        }

        if(!has_delta)
        {
            delta = ph->p_vaddr - ph->p_paddr;
            has_delta = 1;
        }
        else if(ph->p_vaddr - ph->p_paddr != delta)
        {
            uniform_delta = 0;
        }

        if(!(ph->p_flags & PF_X))
        {
            continue;
        }

        if(ehdr->e_entry >= ph->p_vaddr &&
           ehdr->e_entry - ph->p_vaddr < ph->p_filesz)
        {
            *entry_vaddr = ehdr->e_entry;
            return 0;
        }

        if(ehdr->e_entry >= ph->p_paddr &&
           ehdr->e_entry - ph->p_paddr < ph->p_filesz)
        {
            physical_entry = ph->p_vaddr + (ehdr->e_entry - ph->p_paddr);
            physical_matches++;
        }
    }

    if(!has_dynamic && has_delta && uniform_delta && delta != 0 &&
       physical_matches == 1)
    {
        *entry_vaddr = physical_entry;
        return 0;
    }

    return "has an invalid entry point";
}

static void get_dir_name(const char *file_path,
                         char *out,
                         size_t out_sz)
{
    if(file_path == NULL || out_sz == 0)
    {
        if(out_sz > 0)
        {
            out[0] = '\0';
        }
        return;
    }
    const char *slash = strrchr(file_path, '/');
    if(slash == NULL)
    {
        snprintf(out, out_sz, ".");
    }
    else if(slash == file_path)
    {
        snprintf(out, out_sz, "/");
    }
    else
    {
        size_t len = (size_t)(slash - file_path);
        if(len >= out_sz) len = out_sz - 1;
        memcpy(out, file_path, len);
        out[len] = '\0';
    }
}

static void expand_loader_token(const char *str, const char *loader_dir, char *out, size_t out_sz)
{
    if(strncmp(str, "@loader_path", 12) == 0 && (str[12] == '/' || str[12] == '\0'))
    {
        snprintf(out, out_sz, "%s%s", loader_dir, str + 12);
    }
    else
    {
        snprintf(out, out_sz, "%s", str);
    }
}

static int resolve_dep_path(const char *needed,
                            const char *runpath,
                            const char *loader_path,
                            char *out_path,
                            size_t out_sz)
{
    char loader_dir[PATH_MAX];
    get_dir_name(loader_path, loader_dir, sizeof(loader_dir));
    if(strncmp(needed, "@loader_path/", 13) == 0)
    {
        expand_loader_token(needed, loader_dir, out_path, out_sz);
        return (access(out_path, R_OK) == 0);
    }
    if(strncmp(needed, "@rpath/", 7) == 0)
    {
        const char *lib_subpath = needed + 7;
        if(runpath != NULL)
        {
            const char *p = runpath;
            while(*p != '\0')
            {
                const char *colon = strchr(p, ':');
                size_t seg_len = colon ? (size_t)(colon - p) : strlen(p);
                if(seg_len > 0 && seg_len < PATH_MAX)
                {
                    char raw_dir[PATH_MAX];
                    memcpy(raw_dir, p, seg_len);
                    raw_dir[seg_len] = '\0';
                    char expanded_dir[PATH_MAX];
                    expand_loader_token(raw_dir, loader_dir, expanded_dir, sizeof(expanded_dir));
                    snprintf(out_path, out_sz, "%s/%s", expanded_dir, lib_subpath);
                    if(access(out_path, R_OK) == 0)
                    {
                        return 1;
                    }
                }
                if(colon == NULL)
                {
                    break;
                }
                p = colon + 1;
            }
        }
        snprintf(out_path, out_sz, "%s/%s", loader_dir, lib_subpath);
        return (access(out_path, R_OK) == 0);
    }
    snprintf(out_path, out_sz, "%s", needed);
    return (access(out_path, R_OK) == 0);
}

const char *elf_load(const uint8_t *elf,
                     size_t size,
                     const elf_symtab_t *imports,
                     elf_image_t *image_out,
                     const char **missing_sym_out)
{
    /* validate da untrusted data =3 */
    if(missing_sym_out != 0)
    {
        *missing_sym_out = 0;
    }
    if(elf == 0 || size < sizeof(Elf64_Ehdr))
    {
        return "is truncated";
    }

    const Elf64_Ehdr *ehdr = NULL;
    memcpy((void*)&ehdr, &elf, sizeof(const Elf64_Ehdr*));
    if(ehdr->e_ident[0] != 0x7F || ehdr->e_ident[1] != 'E' ||
       ehdr->e_ident[2] != 'L'  || ehdr->e_ident[3] != 'F')
    {
        return "is not an ELF image";
    }
    if(ehdr->e_ident[EI_CLASS] != ELFCLASS64 || ehdr->e_ident[EI_DATA] != ELFDATA2LSB)
    {
        return "is not a 64-bit little-endian ELF";
    }
    if(ehdr->e_type != ET_DYN &&
       ehdr->e_type != ET_EXEC)
    {
        return "is not a supported executable ELF";
    }
    if(ehdr->e_machine != EM_EMEX64)
    {
        return "targets the wrong CPU architecture";
    }
    if(ehdr->e_phentsize != sizeof(Elf64_Phdr) || ehdr->e_phnum == 0 ||
       ehdr->e_phoff > size ||
       (uint64_t)ehdr->e_phnum * sizeof(Elf64_Phdr) > size - ehdr->e_phoff)
    {
        return "has invalid program headers";
    }

    /*
     * calculating how large shit's gonna be..
     * (kinda like in DYLD) the counting I did
     * when writing KXLD, first seeing how much
     * memory I need.
     */
    const uint8_t *phdrs = elf + ehdr->e_phoff;
    uint64_t min_vaddr = UINT64_MAX;
    uint64_t max_vaddr = 0;
    uint64_t max_align = 0x1000;
    int has_load = 0;

    for(uint16_t i = 0; i < ehdr->e_phnum; i++)
    {
        Elf64_Phdr phdr;
        memcpy(&phdr, phdrs + (size_t)i * ehdr->e_phentsize, sizeof(phdr));
        const Elf64_Phdr *ph = &phdr;

        if(ph->p_type != PT_LOAD)
        {
            continue;
        }
        if(ph->p_memsz < ph->p_filesz || ph->p_offset > size || ph->p_filesz > size - ph->p_offset ||
           ph->p_memsz > UINT64_MAX - ph->p_vaddr ||
           ph->p_memsz > UINT64_MAX - ph->p_paddr ||
           (ph->p_align != 0 && (ph->p_align & (ph->p_align - 1)) != 0))
        {
            return "has a corrupt PT_LOAD segment";
        }
        if(ph->p_vaddr < min_vaddr)
        {
            min_vaddr = ph->p_vaddr;
        }
        if(ph->p_vaddr + ph->p_memsz > max_vaddr)
        {
            max_vaddr = ph->p_vaddr + ph->p_memsz;
        }
        if(ph->p_align > max_align)
        {
            max_align = ph->p_align;
        }
        has_load = 1;
    }

    if(!has_load || max_vaddr <= min_vaddr)
    {
        return "has no loadable segments";
    }

    uint64_t entry_vaddr = 0;
    const char *entry_err = resolve_entry_vaddr(ehdr, phdrs, &entry_vaddr);
    if(entry_err != 0)
    {
        return entry_err;
    }

    /* how much memory we need */
    uint64_t span = max_vaddr - min_vaddr;

    /* need some start memory */
    uintptr_t cursor_ptr;
    if(posix_memalign((void*)&cursor_ptr, EMEX64_PAGE_SIZE, span) != 0)
    {
        return "out of memory";
    }
    uintptr_t *cursor = &cursor_ptr;

    uint64_t base = align_up(*cursor, max_align);
    if(ehdr->e_type == ET_EXEC)
    {
        /* nono, cause those are not safe */
        return "ET_EXEC is unsupported, kernel must be ET_DYN.";
    }

    if(ehdr->e_type != ET_DYN)
    {
        return "unexpected type ELF binary type.";
    }

    /* now relocation can start */
    uint8_t *dst_base = (uint8_t *)base;
    for(uint64_t i = 0; i < span; i++)
    {
        dst_base[i] = 0;
    }

    uint64_t load_bias = base - min_vaddr;
    const Elf64_Phdr *dyn_phdr = NULL;
    Elf64_Phdr dyn_phdr_storage;

    for(uint16_t i = 0; i < ehdr->e_phnum; i++)
    {
        Elf64_Phdr phdr;
        memcpy(&phdr, phdrs + (size_t)i * ehdr->e_phentsize, sizeof(phdr));
        const Elf64_Phdr *ph = &phdr;

        if(ph->p_type == PT_LOAD)
        {
            const uint8_t *src = elf + ph->p_offset;
            uint8_t *dst = (uint8_t *)(load_bias + ph->p_vaddr);
            for(uint64_t b = 0; b < ph->p_filesz; b++)
            {
                dst[b] = src[b];
            }
        }
        else if(ph->p_type == PT_DYNAMIC)
        {
            dyn_phdr_storage = *ph;
            dyn_phdr = &dyn_phdr_storage;
        }
    }

    const Elf64_Sym *dynsym = 0;
    size_t dynsym_count = 0;
    const char *dynstr = 0;
    size_t dynstr_size = 0;
    uint64_t init_vaddr = 0;
    uint64_t init_array_vaddr = 0;
    uint64_t init_array_size = 0;
    const char *runpath = NULL;

    if(dyn_phdr != 0)
    {
        if(dyn_phdr->p_vaddr < min_vaddr || dyn_phdr->p_vaddr + dyn_phdr->p_memsz > max_vaddr)
        {
            return "has an out-of-bounds PT_DYNAMIC segment";
        }

        const Elf64_Dyn *dyn = (const Elf64_Dyn *)(load_bias + dyn_phdr->p_vaddr);
        size_t max_dyn = dyn_phdr->p_memsz / sizeof(Elf64_Dyn);

        uint64_t rela_vaddr = 0;
        uint64_t rela_size = 0;
        uint64_t rela_ent = sizeof(Elf64_Rela);
        uint64_t jmprel_vaddr = 0;
        uint64_t pltrel_size = 0;
        uint64_t pltrel_type = DT_RELA;
        uint64_t symtab_vaddr = 0;
        uint64_t syment = sizeof(Elf64_Sym);
        uint64_t strtab_vaddr = 0;
        uint64_t strsz = 0;
        uint64_t hash_vaddr = 0;
        uint64_t gnuhash_vaddr = 0;
        uint64_t needed_offsets[32];
        size_t needed_count = 0;
        uint64_t runpath_offset = 0;

        for(size_t i = 0; i < max_dyn && dyn[i].d_tag != DT_NULL; i++)
        {
            switch(dyn[i].d_tag)
            {
                case DT_RELA:
                    rela_vaddr = dyn[i].d_val;
                    break;
                case DT_RELASZ:
                    rela_size = dyn[i].d_val;
                    break;
                case DT_RELAENT:
                    rela_ent = dyn[i].d_val;
                    break;
                case DT_JMPREL:
                    jmprel_vaddr = dyn[i].d_val;
                    break;
                case DT_PLTRELSZ:
                    pltrel_size = dyn[i].d_val;
                    break;
                case DT_PLTREL:
                    pltrel_type = dyn[i].d_val;
                    break;
                case DT_SYMTAB:
                    symtab_vaddr = dyn[i].d_val;
                    break;
                case DT_SYMENT:
                    syment = dyn[i].d_val;
                    break;
                case DT_STRTAB:
                    strtab_vaddr = dyn[i].d_val;
                    break;
                case DT_STRSZ:
                    strsz = dyn[i].d_val;
                    break;
                case DT_HASH:
                    hash_vaddr = dyn[i].d_val;
                    break;
                case DT_GNU_HASH:
                    gnuhash_vaddr = dyn[i].d_val;
                    break;
                case DT_INIT:
                    init_vaddr = dyn[i].d_val;
                    break;
                case DT_INIT_ARRAY:
                    init_array_vaddr = dyn[i].d_val;
                    break;
                case DT_INIT_ARRAYSZ:
                    init_array_size = dyn[i].d_val;
                    break;
                case DT_NEEDED:
                    if(needed_count < 32)
                    {
                        needed_offsets[needed_count++] = dyn[i].d_val;
                    }
                    break;
                case DT_RUNPATH:
                case DT_RPATH:
                    runpath_offset = dyn[i].d_val;
                    break;
                default:
                    break;
            }
        }

        if(strtab_vaddr != 0 && strsz != 0)
        {
            if(strtab_vaddr < min_vaddr || strtab_vaddr + strsz > max_vaddr)
            {
                return "has an out-of-bounds .dynstr table";
            }
            dynstr = (const char *)(load_bias + strtab_vaddr);
            dynstr_size = (size_t)strsz;
        }
        
        if(runpath_offset != 0)
        {
            runpath = get_dynstr_name(dynstr, dynstr_size, (uint32_t)runpath_offset);
            if(runpath == NULL)
            {
                return "has a corrupt DT_RUNPATH offset";
            }
        }
        
        for(size_t i = 0; i < needed_count; i++)
        {
            const char *needed = get_dynstr_name(dynstr, dynstr_size, (uint32_t)needed_offsets[i]);
            if(needed == NULL)
            {
                return "has a corrupt DT_NEEDED offset";
            }

            char resolved_path[PATH_MAX];
            if(!resolve_dep_path(needed, runpath, image_out->path, resolved_path, sizeof(resolved_path)))
            {
                if(missing_sym_out != NULL)
                {
                    *missing_sym_out = needed;
                }
                return "could not find required shared library";
            }

            if(e64_dlopen(resolved_path, 0) == NULL)
            {
                return "failed to load required shared library";
            }
        }

        if(symtab_vaddr != 0)
        {
            if(syment != sizeof(Elf64_Sym) || symtab_vaddr < min_vaddr || symtab_vaddr >= max_vaddr)
            {
                return "has an invalid .dynsym table";
            }

            if(hash_vaddr != 0)
            {
                if(hash_vaddr < min_vaddr || hash_vaddr + 8 > max_vaddr)
                {
                    return "has an invalid DT_HASH table";
                }
                const uint32_t *sysv_hash = (const uint32_t *)(load_bias + hash_vaddr);
                dynsym_count = (size_t)sysv_hash[1];
            }
            else if(gnuhash_vaddr != 0)
            {
                dynsym_count = count_dynsym_gnu_hash(load_bias, gnuhash_vaddr, min_vaddr, max_vaddr);
            }

            if(dynsym_count == 0)
            {
                dynsym_count = count_dynsym_shdr(elf, size, ehdr);
            }

            if(dynsym_count > 0)
            {
                if((uint64_t)dynsym_count * sizeof(Elf64_Sym) > max_vaddr - symtab_vaddr)
                {
                    return "has an out-of-bounds .dynsym table";
                }
                dynsym = (const Elf64_Sym *)(load_bias + symtab_vaddr);
            }
        }

        if(rela_vaddr != 0 && rela_size != 0)
        {
            if(rela_ent != sizeof(Elf64_Rela) ||
               rela_vaddr < min_vaddr ||
               rela_vaddr + rela_size > max_vaddr)
            {
                return "has an invalid .rela.dyn table";
            }
            
            const char *err = apply_rela_table((const Elf64_Rela *)(load_bias + rela_vaddr), (size_t)(rela_size / sizeof(Elf64_Rela)), load_bias, min_vaddr, max_vaddr, dynsym, dynsym_count, dynstr, dynstr_size, imports, missing_sym_out);
            if(err != 0)
            {
                return err;
            }
        }

        if(jmprel_vaddr != 0 && pltrel_size != 0)
        {
            if(pltrel_type != DT_RELA ||
               jmprel_vaddr < min_vaddr ||
               jmprel_vaddr + pltrel_size > max_vaddr)
            {
                return "has an invalid .rela.plt table";
            }

            const char *err = apply_rela_table((const Elf64_Rela *)(load_bias + jmprel_vaddr), (size_t)(pltrel_size / sizeof(Elf64_Rela)), load_bias, min_vaddr, max_vaddr, dynsym, dynsym_count, dynstr, dynstr_size, imports, missing_sym_out);
            if(err != 0)
            {
                return err;
            }
        }
    }

    /* exporting information */
    if(image_out != NULL)
    {
        if(runpath != NULL)
        {
            strlcpy(image_out->rpath, runpath, sizeof(image_out->rpath));
        }
        image_out->base = base;
        image_out->span = span;
        image_out->load_bias = load_bias;
        image_out->entry = base + (entry_vaddr - min_vaddr);
        image_out->dynsym = dynsym;
        image_out->dynsym_count = dynsym_count;
        image_out->dynstr = dynstr;
        image_out->dynstr_size = dynstr_size;
        image_out->init_vaddr = init_vaddr;
        image_out->init_array_vaddr = init_array_vaddr;
        image_out->init_array_size = init_array_size;
    }
    
    return NULL;
}

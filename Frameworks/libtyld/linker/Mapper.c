/*
 * SPDX-License-Identifier: LicenseRef-EPSL-1.2
 *
 * Copyright (C) 2025 - 2026 emexlab
 *
 * This file is part of Nyxian.
 *
 * Licensed under the emexLabs Public Source License, version 1.2
 * (EPSL 1.2).
 *
 * Private use and modification are permitted under the license.
 * Redistribution of source or binaries, modified or unmodified,
 * requires prior written permission from emexLabs.
 *
 * External deployment is subject to the source-availability
 * requirements and other conditions of the license.
 *
 * Provided "AS IS", without warranty, to the extent permitted by law.
 *
 * See LICENSE for the full license terms.
 */

#include <errno.h>
#include <assert.h>
#include <sys/stat.h>
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "Mapper.h"
#include "Policy.h"
#include "Error.h"
#include "Global.h"

LIBKERN_DEFINE_PATCHABLE(vm_size_t, TYLDMapperGetPageSize, (void))
{
    vm_size_t page_size;
    host_page_size(mach_host_self(), &page_size);
    return page_size;
}

LIBKERN_DEFINE_PATCHABLE(int, TYLDMapperMMAPProtectionGetInitial, (void))
{
    return PROT_NONE;
}

LIBKERN_DEFINE_PATCHABLE(int, TYLDMapperMMAPFlagsGetInitial, (void))
{
    return MAP_ANON | MAP_PRIVATE;
}

LIBKERN_DEFINE_PATCHABLE(TYLDMapping, TYLDMapperGetInitialMapping, (int filetype,
                                                                    int flags,
                                                                    uintptr_t start_address,
                                                                    uintptr_t end_address))
{
    /*
     * validate the bounds givven to the symbol
     * to make sure nothing is wrong, then we
     * simply get the size by subtracting the
     * end address with the start address, but
     * that relies on the end address being
     * bigger than the start address.
     */
    if(end_address < start_address)
    {
        return (TYLDMapping){
            .is_mapped = false
        };
    }
    size_t size = end_address - start_address;
    
    /*
     * now we need to handle it differently for
     * MH_PIE vs not MH_PIE, MH_PIE means that
     * ASLR will place the initial mapping at
     * a random address and non MH_PIE means
     * that start_address passed is the initial
     * mapping's base address.
     *
     * MH_DYLIB does not need MH_PIE since
     * MH_DYLIB is the definition of needing
     * MH_PIE xD. A dynamic library can be loaded
     * at any base dynamically.
     */
    int protection = TYLDMapperMMAPProtectionGetInitial();
    void *base_address = MAP_FAILED;
    if(filetype == MH_DYLIB || flags & MH_PIE)
    {
        base_address = TYLDMapperMMAP(NULL, size, protection, TYLDMapperMMAPFlagsGetInitial(), NULL, 0);
    }
    else
    {
        base_address = TYLDMapperMMAP((void*)start_address, size, protection, TYLDMapperMMAPFlagsGetInitial() | MAP_FIXED, NULL, 0);
    }
    
    /*
     * now we check for MAP_FAILED cause of
     * obvious reasons.
     */
    if(base_address == MAP_FAILED)
    {
        return (TYLDMapping){
            .is_mapped = false
        };
    }
    
    return (TYLDMapping){
        .is_mapped = true,
        .protection = protection,
        .start_address = (uintptr_t)base_address,
        .end_address = (uintptr_t)base_address + size,
    };
}

LIBKERN_DEFINE_PATCHABLE(int, TYLDMapperMMAPProtectionFromVMProtection, (vm_prot_t vm_prot))
{
    int prot = 0;
    
    /* the usual protections */
    if(vm_prot & VM_PROT_READ)
    {
        prot |= PROT_READ;
    }
    if(vm_prot & VM_PROT_WRITE)
    {
        prot |= PROT_WRITE;
    }
    
    /*
     * mappings can never be writable and
     * executable at the same time by
     * apples own standards.
     */
    if(vm_prot & VM_PROT_EXECUTE)
    {
        prot &= ~PROT_WRITE;
        prot |= PROT_EXEC;
    }
    
    return prot;
}

LIBKERN_DEFINE_PATCHABLE(int, TYLDMapperMMAPFlagsGetForProtection, (int prot,
                                                                    int policy,
                                                                    int rtld_flags))
{
    /*
     * AMFI allows MAP_PRIVATE and MAP_SHARED on executable pages.
     * Also interesting note, I found out that AMFI on native
     * code execution with code signature validation allows
     * partial mappings, you do not need to map a entire MachO
     * that is code signed.
     *
     * What it does not like is remapping a previously code signed
     * mapping in place.
     */
    int flags = 0;
    if(policy & TYPOLICY_MAP_PRIVATE)
    {
        /*
         * RTLD_MAP_PRIVATE means that even the executable mappings
         * mapped into our executable if the MachO contains a
         * code signature and has code signature segments
         * it will still be mapped with its executable mapping
         * not necessarily needed to be shared mappings.
         */
        flags = MAP_PRIVATE;
    }
    else
    {
        /*
         * writable mappings have to be MAP_PRIVATE otherwise
         * written bytes may change in the backing file lol.
         */
        flags = (prot & PROT_WRITE) ? MAP_PRIVATE : MAP_SHARED;
    }
    
    /*
     * shall always be fixed since the initial mapping
     * is giving it it's address.
     */
    flags |= MAP_FIXED;
    
    return flags;
}

LIBKERN_DEFINE_PATCHABLE(void *, TYLDMapperMMAP, (void *address,
                                                  size_t length,
                                                  int prot,
                                                  int flags,
                                                  TYLDFile *file,
                                                  off_t offset))
{
    if(file != NULL)
    {
        /*
         * don't allow none file fd's since
         * otherwise we would allow something
         * else fishy to be mapped as a mach object.
         */
        struct stat st;
        if(fstat(file->fileDescriptor, &st) != 0 ||
           !S_ISREG(st.st_mode))
        {
            errno = EBADF;
            return MAP_FAILED;
        }
    }
    
    /*
     * don't allow JIT mappings(writable and executable
     * at the same time to ever exist even by accident
     * nobody shall create them here).
     */
    if((prot & (PROT_WRITE | PROT_EXEC)) == (PROT_WRITE | PROT_EXEC))
    {
        errno = EPERM;
        return MAP_FAILED;
    }
    
    /*
     * don't allow a unaligned allocation ever
     * to happen.
     */
    if(((uint64_t)address & ((uint64_t)TYLDGlobal->page_size - 1)) != 0)
    {
        errno = EPERM;
        return MAP_FAILED;
    }
    return mmap(address, length, prot, flags, file ? file->fileDescriptor : -1, offset);
}

LIBKERN_DEFINE_PATCHABLE(int, TYLDMapperMPotect, (void *address,
                                                  size_t length,
                                                  int prot))
{
    /*
     * don't allow JIT mappings(writable and executable
     * at the same time to ever exist even by accident
     * nobody shall create them here).
     */
    if((prot & (PROT_WRITE | PROT_EXEC)) == (PROT_WRITE | PROT_EXEC))
    {
        errno = EPERM;
        return -1;
    }
    
    /*
     * this is mostly just a wrapper for people
     * who love to patch lol.
     */
    return mprotect(address, length, prot);
}

LIBKERN_DEFINE_PATCHABLE(bool, TYLDMapperMachObjectMap, (TYLDFile *file,
                                                         int rtld_flags,
                                                         kxld_image_info_t *image))
{
    /* how much memory does this kext need? */
    uintptr_t vmStart = UINT64_MAX;
    uintptr_t vmEnd = 0;
    const uint8_t *ptr = ((const uint8_t *)file->header) + sizeof(struct mach_header_64);
    uint64_t ncmds = file->header->ncmds;
    for(uint32_t i = 0; i < ncmds; i++)
    {
        const struct load_command *lc = (const struct load_command *)ptr;
        if(lc->cmd == LC_SEGMENT_64)
        {
            const struct segment_command_64 *sc = (const struct segment_command_64 *)ptr;
            
            /* skip __PAGEZERO and zero size segments */
            if(strcmp(sc->segname, SEG_PAGEZERO) == 0 || sc->vmsize == 0)
            {
                ptr += lc->cmdsize;
                continue;
            }
            
            /*
             * we have to make sure that vmaddr is
             * aligned to the host page size so we
             * can apply the right security semantics
             * to each page.
             */
            if((sc->vmaddr & ((uint64_t)TYLDGlobal->page_size - 1)) != 0)
            {
                TYLDErrorPush("(can't map segments into %dKB pages)", TYLDGlobal->page_size / 1024);
                return false;
            }
            
            if(sc->vmaddr < vmEnd)
            {
                TYLDErrorPush("(overlapping segments)");
                return false;
            }
            
            vmStart = MIN(vmStart, sc->vmaddr);
            vmEnd = MAX(vmEnd, sc->vmaddr + sc->vmsize);
        }
        ptr += lc->cmdsize;
    }
    
    /*
     * the initial mapping claims the entire memory
     * for the actual dynamic link edited mach
     * object.
     */
    TYLDMapping mapping = TYLDMapperGetInitialMapping(file->header->filetype, file->header->flags, vmStart, vmEnd);
    if(!mapping.is_mapped)
    {
        /* self explainatory */
        TYLDErrorPush("(failed to allocate base image allocation)");
        return false;
    }
    image->object.base = (void*)mapping.start_address;
    image->object.length = mapping.end_address - mapping.start_address;
    image->object.slide = (intptr_t)image->object.base - (intptr_t)vmStart;
    
    /*
     * now mapping the memory segments out of the
     * mach object into the reserved allocation.
     */
    image->object.slice_offset = (uint8_t*)file->header - (uint8_t*)file->map;
    ptr = ((const uint8_t *)file->header) + sizeof(struct mach_header_64);
    for(uint32_t i = 0; i < ncmds; i++)
    {
        const struct load_command *lc = (const struct load_command *)ptr;
        if(lc->cmd == LC_SEGMENT_64)
        {
            const struct segment_command_64 *sc = (const struct segment_command_64 *)ptr;
            
            /* skip __PAGEZERO and zero size segments */
            if(strcmp(sc->segname, SEG_PAGEZERO) == 0 || sc->vmsize == 0)
            {
                ptr += lc->cmdsize;
                continue;
            }
            
            /* now a lot of math ^^ */
            void *addr = (void *)(sc->vmaddr + image->object.slide);
            off_t fileOff = image->object.slice_offset + sc->fileoff;
            int prot = TYLDMapperMMAPProtectionFromVMProtection((int)sc->initprot);
            if(image->execution_environment.use_emulator)
            {
                prot &= ~PROT_EXEC;
            }
            int flags = TYLDMapperMMAPFlagsGetForProtection(prot, image->execution_environment.policy, rtld_flags);
            
            /* the everything part */
            if(sc->filesize > 0)
            {
                /*
                 * it doesn't matter where you map something, it will still be
                 * executable, even if the executable is not entirely mapped.
                 * which is crazy.
                 */
                void *r = TYLDMapperMMAP(addr, sc->filesize, prot, flags, file, fileOff);
                if(r == MAP_FAILED)
                {
                    TYLDErrorPush("(failed to allocate segment '%s' (%p - %p): '%s')", sc->segname, addr, (void*)((uint64_t)addr + sc->filesize), strerror(errno));
                    return false;
                }
            }
            
            /* the bss part */
            if(sc->vmsize > sc->filesize)
            {
                /* I love tails >~< */
                uintptr_t fileEnd = (uintptr_t)addr + sc->filesize;
                uintptr_t bssStart = (fileEnd + TYLDGlobal->page_size - 1) & ~(TYLDGlobal->page_size - 1);
                uintptr_t bssEnd = (uintptr_t)addr + sc->vmsize;
                bssEnd = (bssEnd + TYLDGlobal->page_size - 1) & ~(TYLDGlobal->page_size - 1);
                
                if(bssEnd > bssStart)
                {
                    void *r = TYLDMapperMMAP((void *)bssStart, bssEnd - bssStart, prot, MAP_PRIVATE | MAP_FIXED | MAP_ANON, NULL, 0);
                    if(r == MAP_FAILED)
                    {
                        TYLDErrorPush("(failed to allocate segment '%s' (%p - %p): '%s')", sc->segname, addr, (void*)((uint64_t)addr + sc->filesize), strerror(errno));
                        return false;
                    }
                }
            }
        }
        ptr += lc->cmdsize;
    }
    
    image->object.header = image->object.base;
    
    return true;
}

LIBKERN_DEFINE_PATCHABLE(bool, TYLDMapperMachObjectResealDataConst, (kxld_image_info_t *image_info))
{
    const uint8_t *ptr = ((const uint8_t *)image_info->object.header) + sizeof(struct mach_header_64);
    uint64_t ncmds = image_info->object.header->ncmds;
    for(uint32_t i = 0; i < ncmds; i++)
    {
        const struct load_command *lc = (const struct load_command *)ptr;
        if(lc->cmd == LC_SEGMENT_64)
        {
            const struct segment_command_64 *sc = (struct segment_command_64*)lc;
            if(!(sc->initprot & VM_PROT_WRITE) && strncmp(sc->segname, "__DATA_CONST", 16) == 0)
            {
                void *addr = (void *)((uintptr_t)image_info->object.slide + sc->vmaddr);
                if(TYLDMapperMPotect(addr, sc->vmsize, PROT_READ) != 0)
                {
                    fprintf(stderr, "reseal __DATA_CONST failed: %s\n", strerror(errno));
                    return false;
                }
            }
        }
        ptr += lc->cmdsize;
    }
    return true;
}

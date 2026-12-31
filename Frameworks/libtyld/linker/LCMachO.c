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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <fcntl.h>
#include <sys/syslimits.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <mach-o/loader.h>
#include <mach-o/fat.h>
#include "LCMachO.h"
#include "validation.h"

#define MH_NECESSARY_FLAGS      (MH_NOUNDEFS | MH_DYLDLINK | MH_TWOLEVEL)

/*
 * MH_NO_HEAP_EXECUTION doesn't matter since we have already
 * have a heap when tyld exists.
 */
#define MH_SUPPORTED_FLAGS      (MH_NECESSARY_FLAGS | MH_NO_HEAP_EXECUTION | MH_PIE | MH_LAZY_INIT)

/*
 * so I have a list of all flags I still need to look into.
 * later I will add support for those.
 */
#define MH_UNSUPPORTED_FLAGS    (MH_IMPLICIT_PAGEZERO | MH_DYLIB_IN_CACHE | MH_IMPLICIT_PAGEZERO | MH_SIM_SUPPORT | MH_NLIST_OUTOFSYNC_WITH_DYLDINFO | MH_APP_EXTENSION_SAFE | MH_HAS_TLV_DESCRIPTORS | MH_DEAD_STRIPPABLE_DYLIB | MH_NO_REEXPORTED_DYLIBS | MH_SETUID_SAFE | MH_ROOT_SAFE | MH_BINDS_TO_WEAK | MH_WEAK_DEFINES | MH_CANONICAL | MH_SUBSECTIONS_VIA_SYMBOLS | MH_ALLMODSBOUND | MH_PREBINDABLE | MH_NOFIXPREBINDING | MH_NOMULTIDEFS | MH_FORCE_FLAT | MH_SPLIT_SEGS | MH_PREBOUND | MH_BINDATLOAD)

#define MH_DYLIB_ONLY           (MH_DYLIB_IN_CACHE | MH_DEAD_STRIPPABLE_DYLIB)
#define MH_EXECUTE_ONLY         (MH_NO_HEAP_EXECUTION | MH_PIE)

/* flags too dangerous */
#define MH_BANNED               (MH_ALLOW_STACK_EXECUTION)

LCMachO *LCMapMachO(const char *path,
                    bool readOnly)
{
    LCMachO *machO = calloc(1, sizeof(LCMachO));
    if(machO == NULL)
    {
        return NULL;
    }
    machO->fd = -1; /* so close doesnt destroy STDIN_FILENO */
    
    /* initially opening the machO */
    machO->ro = readOnly;
    /* readers share the lock, only writers (re-signing) need it exclusive */
    machO->fd = open(path, readOnly ? (O_RDONLY | O_SHLOCK) : (O_RDWR | O_EXLOCK), (mode_t)readOnly ? 0400 : 0600);
    if(machO->fd < 0)
    {
        goto out_fail_deallocate;
    }
    
    machO->path = malloc(PATH_MAX);
    if(machO->path == NULL)
    {
        goto out_fail_deallocate;
    }
    
    if(fcntl(machO->fd, F_GETPATH, machO->path) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    /* getting its size and so on */
    struct stat s = { 0 };
    if(fstat(machO->fd, &s) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    machO->size = s.st_size;
    
    /* initally mapping the machO */
    machO->map = mmap(NULL, machO->size, readOnly ? PROT_READ : (PROT_READ | PROT_WRITE), readOnly ? MAP_PRIVATE : MAP_SHARED, machO->fd, 0);
    if(machO->map == MAP_FAILED)
    {
        goto out_fail_deallocate_path;
    }
    
    /* find the header */
    machO->header = NULL;
    uint32_t magic = *(uint32_t *)machO->map;
    if(magic == FAT_CIGAM)
    {
        /* checking slices */
        struct fat_header *header = (struct fat_header *)machO->map;
        struct fat_arch *arch = (struct fat_arch *)(machO->map + sizeof(struct fat_header));
        for(int i = 0; i < OSSwapInt32(header->nfat_arch); i++)
        {
            if(OSSwapInt32(arch->cputype) == CPU_TYPE_ARM64)
            {
                machO->header = (struct mach_header_64 *)(machO->map + OSSwapInt32(arch->offset));
            }
            arch = (struct fat_arch *)((void *)arch + sizeof(struct fat_arch));
        }
    }
    else if(magic == MH_MAGIC_64 || magic == MH_MAGIC)
    {
        machO->header = (struct mach_header_64 *)machO->map;
    }
    
    if(machO->header == NULL)
    {
        /* incompatible */
        goto out_fail_unmap;
    }
    
    return machO;
    
out_fail_unmap:
    munmap(machO->map, machO->size);
out_fail_deallocate_path:
    free(machO->path);
out_fail_deallocate_close:
    close(machO->fd);
out_fail_deallocate:
    free(machO);
    return NULL;
}

LCMachO *LCMapMachOFromFDRO(int fd)
{
    if(fd < 0)
    {
        return NULL;
    }
    
    LCMachO *machO = calloc(1, sizeof(LCMachO));
    if(machO == NULL)
    {
        close(fd);
        return NULL;
    }
    
    machO->path = malloc(PATH_MAX);
    if(machO->path == NULL)
    {
        goto out_fail_deallocate;
    }
    
    /* initially opening the machO */
    machO->ro = true;
    machO->fd = fd;
    
    if(fcntl(machO->fd, F_GETPATH, machO->path) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    /* getting its size and so on */
    struct stat s = {0};
    if(fstat(machO->fd, &s) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    machO->size = s.st_size;
    
    /* initally mapping the machO */
    machO->map = mmap(NULL, machO->size, PROT_READ, MAP_SHARED, machO->fd, 0);
    if(machO->map == MAP_FAILED)
    {
        goto out_fail_deallocate_path;
    }
    
    /* find the header */
    machO->header = NULL;
    uint32_t magic = *(uint32_t *)machO->map;
    if(magic == FAT_CIGAM)
    {
        /* checking slices */
        struct fat_header *header = (struct fat_header *)machO->map;
        struct fat_arch *arch = (struct fat_arch *)(machO->map + sizeof(struct fat_header));
        for(int i = 0; i < OSSwapInt32(header->nfat_arch); i++)
        {
            if(OSSwapInt32(arch->cputype) == CPU_TYPE_ARM64)
            {
                machO->header = (struct mach_header_64 *)(machO->map + OSSwapInt32(arch->offset));
            }
            arch = (struct fat_arch *)((void *)arch + sizeof(struct fat_arch));
        }
    }
    else if(magic == MH_MAGIC_64 || magic == MH_MAGIC)
    {
        machO->header = (struct mach_header_64 *)machO->map;
    }
    
    if(machO->header == NULL)
    {
        /* incompatible */
        goto out_fail_unmap;
    }
    
    return machO;

out_fail_unmap:
    munmap(machO->map, machO->size);
out_fail_deallocate_path:
    free(machO->path);
out_fail_deallocate:
    free(machO);
    close(fd);
    return NULL;
}

void LCUnmapMachO(LCMachO *machO)
{
    if(!machO->ro)
    {
        msync(machO->map, machO->size, MS_SYNC);
    }
    munmap(machO->map, machO->size);
    close(machO->fd);
    free(machO->path);
    free(machO);
}

bool LCValidateMachOStructure(LCMachO *machO)
{
    /* magic must be 64bit MachO */
    if(machO->header->magic != MH_MAGIC_64)
    {
        return false;
    }
    
    /* must be a known cpu type */
    if(machO->header->cputype != CPU_TYPE_ARM64 &&
       machO->header->cputype != CPU_TYPE_EMEX64)
    {
        return false;
    }
    
    /* must be a known file */
    if(machO->header->filetype != MH_EXECUTE &&
       machO->header->filetype != MH_DYLIB &&
       machO->header->filetype != MH_BUNDLE &&
       machO->header->filetype != MH_KEXT_BUNDLE)
    {
        return false;
    }
    
    /*
     * check if mach object has necessary flags
     * and no banned flags and only supported
     * flags by TYLD. Later more support will
     * be added.
     */
    if(((machO->header->flags & MH_NECESSARY_FLAGS) != MH_NECESSARY_FLAGS) ||
       (machO->header->flags & MH_BANNED) ||
       (machO->header->flags & ~MH_SUPPORTED_FLAGS))
    {
        return false;
    }
    
    /* now validate */
    switch(machO->header->filetype)
    {
        case MH_EXECUTE:
            if(machO->header->flags & MH_DYLIB_ONLY)
            {
                /* dylib only is here */
                return false;
            }
            break;
        case MH_DYLIB:
        case MH_BUNDLE:
        case MH_KEXT_BUNDLE:
            if(machO->header->flags & MH_EXECUTE_ONLY)
            {
                /* dylib only is here */
                return false;
            }
            break;
        default:
            break;
    }
    
    /*
     * each file type has a minimum amount
     * of certain segment needed and a certain
     * configuration of them, in this step we
     * validate the presence of those.
     *
     * TODO: before this the integrity must have been checked that made sure that every resource is safe to access with weaker security measures.
     */
    {
        /*
         * contains all that is needed and
         * checked for later in the switch.
         */
        struct {
            struct {
                bool pagezero;
                bool text;
                bool linkedit;
            } segment;
            bool dylinker;
            bool main;
            bool load_dylib;
            bool symtab;
            bool dysymtab;
            bool dylib;
        } command = { 0 };
        
        /*
         * iterrate all commands to scan for
         * the usual commands we scan for.
         */
        struct load_command *ptr = (void*)((uintptr_t)machO->header + (uintptr_t)sizeof(struct mach_header_64));
        for(uint32_t index = 0; index < machO->header->ncmds; index++)
        {
            switch(ptr->cmd)
            {
                case LC_SEGMENT_64:
                {
                    struct segment_command_64 *segment = (struct segment_command_64*)ptr;
                    if(strncmp(segment->segname, SEG_PAGEZERO, sizeof(segment->segname)) == 0)
                    {
                        command.segment.pagezero = true;
                    }
                    else if(strncmp(segment->segname, SEG_TEXT, sizeof(segment->segname)) == 0)
                    {
                        command.segment.text = true;
                    }
                    else if(strncmp(segment->segname, SEG_LINKEDIT, sizeof(segment->segname)) == 0)
                    {
                        command.segment.linkedit = true;
                    }
                    break;
                }
                case LC_LOAD_DYLINKER:
                {
                    command.dylinker = true;
                    break;
                }
                case LC_MAIN:
                {
                    command.main = true;
                    break;
                }
                case LC_LOAD_DYLIB:
                {
                    command.load_dylib = true;
                    break;
                }
                case LC_SYMTAB:
                {
                    command.symtab = true;
                    break;
                }
                case LC_DYSYMTAB:
                {
                    command.dysymtab = true;
                    break;
                }
                case LC_ID_DYLIB:
                {
                    command.dylib = true;
                    break;
                }
                default:
                    break;
            }
            *((uintptr_t*)&ptr) += (uint64_t)ptr->cmdsize;
        }
        
        /* now we check */
        switch(machO->header->filetype)
        {
            case MH_EXECUTE:
                if(!command.segment.pagezero ||
                   !command.segment.text ||
                   !command.segment.linkedit ||
                   !command.dylinker ||
                   !command.main ||
                   !command.load_dylib ||
                   !command.symtab ||
                   !command.dysymtab)
                {
                    return false;
                }
                break;
            case MH_BUNDLE:
            case MH_KEXT_BUNDLE:
            case MH_DYLIB:
                if(!command.segment.text ||
                   !command.segment.linkedit ||
                   !command.dylib ||
                   command.segment.pagezero)    /* shouldn't have pagezero */
                {
                    return false;
                }
                break;
            default:
                break;
        }
    }
    
    return true;
}

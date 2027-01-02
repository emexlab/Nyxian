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
#include <fcntl.h>
#include <string.h>
#include <sys/mman.h>
#include <mach-o/fat.h>
#include "File.h"
#include "Validation.h"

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

TYLDFile *TYLDFileCreateWithPath(const char *path)
{
    /*
     * first we need something to
     * compare the file to, to make
     * sure we map what is expacted
     * afterwards when guarding the
     * file descriptor. We don't want
     * any race window.
     */
    struct stat st;
    if(stat(path, &st) != 0)
    {
        /* huh */
        return NULL;
    }
    
    /* open the stage! */
    TYLDFile *file = calloc(1, sizeof(TYLDFile));
    if(file == NULL)
    {
        return NULL;
    }
    
    strlcpy(file->path, path, sizeof(file->path));
    
    /* now we open the file initially */
    arc4random_buf(&file->fileGuard, sizeof(file->fileGuard));
    file->fileDescriptor = guarded_open_np(file->path, &file->fileGuard, GUARD_CLOSE | GUARD_DUP | GUARD_SOCKET_IPC | GUARD_FILEPORT | GUARD_WRITE, O_RDONLY | O_CLOEXEC);
    if(file->fileDescriptor < 0)
    {
        goto out_free;
    }
    
    /*
     * now we get the current stat
     * it must match.
     */
    struct stat ost;
    if(fstat(file->fileDescriptor, &ost) != 0)
    {
        goto out_close_file_descriptor;
    }
    
    /* the stat must match */
    if(st.st_ino != ost.st_ino ||
       st.st_dev != ost.st_dev ||
       st.st_size != ost.st_size ||
       st.st_mode != ost.st_mode ||
       st.st_atimespec.tv_nsec != ost.st_atimespec.tv_nsec ||
       st.st_atimespec.tv_sec != ost.st_atimespec.tv_sec ||
       st.st_ctimespec.tv_nsec != ost.st_ctimespec.tv_nsec ||
       st.st_ctimespec.tv_sec != ost.st_ctimespec.tv_sec ||
       st.st_mtimespec.tv_sec != ost.st_mtimespec.tv_sec ||
       st.st_mtimespec.tv_nsec != ost.st_mtimespec.tv_nsec)
    {
        goto out_close_file_descriptor;
    }
    
    /* store information for later checks */
    file->inode = st.st_ino;
    file->dev = st.st_dev;
    file->size = st.st_size;
    file->mode = st.st_mode;
    memcpy(&file->atimespec, &st.st_atimespec, sizeof(struct timespec));
    memcpy(&file->ctimespec, &st.st_atimespec, sizeof(struct timespec));
    memcpy(&file->mtimespec, &st.st_atimespec, sizeof(struct timespec));
    
    /* map mach object */
    file->map = mmap(NULL, file->size, PROT_READ, MAP_SHARED, file->fileDescriptor, 0);
    if(file->map == MAP_FAILED)
    {
        goto out_close_file_descriptor;
    }
    
    /* find the header */
    file->header = NULL;
    uint32_t magic = *(uint32_t *)file->map;
    if(magic == FAT_CIGAM)
    {
        /* checking slices */
        struct fat_header *header = (struct fat_header *)file->map;
        struct fat_arch *arch = (struct fat_arch *)(file->map + sizeof(struct fat_header));
        for(int i = 0; i < OSSwapInt32(header->nfat_arch); i++)
        {
            if(OSSwapInt32(arch->cputype) == CPU_TYPE_ARM64)
            {
                file->header = (struct mach_header_64 *)(file->map + OSSwapInt32(arch->offset));
            }
            arch = (struct fat_arch *)((void *)arch + sizeof(struct fat_arch));
        }
    }
    else if(magic == MH_MAGIC_64 || magic == MH_MAGIC)
    {
        file->header = (struct mach_header_64 *)file->map;
    }
    
    if(file->header == NULL)
    {
        /* incompatible */
        goto out_unmap_file;
    }
    
    return file;
    
out_unmap_file:
    munmap(file->map, file->size);
out_close_file_descriptor:
    guarded_close_np(file->fileDescriptor, &file->fileGuard);
out_free:
    free(file);
    return NULL;
}

void TYLDFileDestroy(TYLDFile *file)
{
    if(file == NULL)
    {
        /* fuck */
        __builtin_trap();
    }
    
    guarded_close_np(file->fileDescriptor, &file->fileGuard);
    free(file);
}

bool TYLDFileIsValid(TYLDFile *file)
{
    if(file == NULL)
    {
        return false;
    }
    
    struct stat ost;
    if(fstat(file->fileDescriptor, &ost) != 0)
    {
        return false;
    }
    
    /* checking */
    if(file->inode != ost.st_ino ||
       file->dev != ost.st_dev ||
       file->size != ost.st_size ||
       file->mode != ost.st_mode ||
       file->atimespec.tv_nsec != ost.st_atimespec.tv_nsec ||
       file->atimespec.tv_sec != ost.st_atimespec.tv_sec ||
       file->ctimespec.tv_nsec != ost.st_ctimespec.tv_nsec ||
       file->ctimespec.tv_sec != ost.st_ctimespec.tv_sec ||
       file->mtimespec.tv_nsec != ost.st_mtimespec.tv_sec ||
       file->mtimespec.tv_sec != ost.st_mtimespec.tv_nsec)
    {
        return false;
    }
    
    return true;
}

bool TYLDFileValidateMachOStructure(TYLDFile *file)
{
    /* magic must be 64bit MachO */
    if(file->header->magic != MH_MAGIC_64)
    {
        return false;
    }
    
    /* must be a known cpu type */
    if(file->header->cputype != CPU_TYPE_ARM64 &&
       file->header->cputype != CPU_TYPE_EMEX64)
    {
        return false;
    }
    
    /* must be a known file */
    if(file->header->filetype != MH_EXECUTE &&
       file->header->filetype != MH_DYLIB &&
       file->header->filetype != MH_BUNDLE &&
       file->header->filetype != MH_KEXT_BUNDLE)
    {
        return false;
    }
    
    /*
     * check if mach object has necessary flags
     * and no banned flags and only supported
     * flags by TYLD. Later more support will
     * be added.
     */
    if(((file->header->flags & MH_NECESSARY_FLAGS) != MH_NECESSARY_FLAGS) ||
       (file->header->flags & MH_BANNED) ||
       (file->header->flags & ~MH_SUPPORTED_FLAGS))
    {
        return false;
    }
    
    /* now validate */
    switch(file->header->filetype)
    {
        case MH_EXECUTE:
            if(file->header->flags & MH_DYLIB_ONLY)
            {
                /* dylib only is here */
                return false;
            }
            break;
        case MH_DYLIB:
        case MH_BUNDLE:
        case MH_KEXT_BUNDLE:
            if(file->header->flags & MH_EXECUTE_ONLY)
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
        struct load_command *ptr = (void*)((uintptr_t)file->header + (uintptr_t)sizeof(struct mach_header_64));
        for(uint32_t index = 0; index < file->header->ncmds; index++)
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
        switch(file->header->filetype)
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

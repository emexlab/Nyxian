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

#include <assert.h>
#include "call.h"
#include "validation.h"
#include "kextthread.h"
#include <Frameworks/libemex64aarch64blender/engine/core.h>

int KXCallNative(uintptr_t fn,
                 char **argv,
                 int argc)
{
    int (*func)(char **argv, int argc) = (void*)fn;
    return func(argv, argc);
}

int KXCallARM64(uintptr_t fn,
                char **argv,
                int argc)
{
    #if __arm64__
    return KXCallNative(fn, argv, argc);
    #else
    /* no emulator */
    return -1;
    #endif /* __arm64__ */
}

int KXCallEMEX64(uintptr_t fn,
                 char **argv,
                 int argc)
{
    #if __emex64__
    return KXCallNative(fn, argv, argc);
    #else
    return (int)e64_fn_call(fn, (uint64_t[8]){ fn, (uint64_t)argv, (uint64_t)argc });
    #endif /* __emex64__ */
}

int KXCall(cpu_type_t type,
           uintptr_t fn,
           char **argv,
           int argc)
{
    switch(type)
    {
        case CPU_TYPE_ARM64:
            return KXCallARM64(fn, argv, argc);
        case CPU_TYPE_EMEX64:
            return KXCallEMEX64(fn, argv, argc);
        default:
            return -1;
    }
}

bool KXMachOExecutionKickstart(kxld_image_info_t *image_info)
{
    if(image_info == NULL)
    {
        return false;
    }
    
    /* execute MK_KEXT_BUNDLE's mod if available */
    if(image_info->header->filetype == MH_KEXT_BUNDLE)
    {
        if(image_info->mod == NULL)
        {
            return false;
        }
        
        /* now lets initialize the kext it self */
        if(image_info->mod->init)
        {
            kern_return_t kr = KXCall(image_info->header->cputype, (uintptr_t)image_info->mod->init, NULL, 0);
            if(kr != KERN_SUCCESS)
            {
                return false;
            }
            else
            {
                image_info->isInitialized = true;
            }
        }
        
        if(image_info->mod->start)
        {
            pthread_t thread;
            if(pthread_create(&thread, NULL, ksurface_kext_thread, (void*)image_info) != 0)
            {
                return false;
            }
            image_info->isStarted = true;
            pthread_detach(thread);
        }
        else if(!(image_info->mod->flags & KMOD_FLAG_PERSISTENT))
        {
            /* did its modifications, but KMOD_FLAG_PERSISTENT is disabled */
            kobject_release(image_info);
            return KERN_SUCCESS;
        }
    }
    else
    {
        /* call all constructors */
        if(image_info->header->filetype == MH_EXECUTE ||
           image_info->header->filetype == MH_DYLIB)
        {
            /* s0n tm */
        }
        
        /*
         * call the entry if it is a executable which
         * is necessary since executables have those.
         */
        if(image_info->header->filetype == MH_EXECUTE)
        {
            /* find the entry */
            const struct mach_header_64 *header = (struct mach_header_64 *)image_info->header;
            const struct load_command *cmd = (const struct load_command *) ((uintptr_t)header + sizeof(struct mach_header_64));
            uintptr_t fn = 0x0;
            for(uint32_t i = 0; i < header->ncmds; i++)
            {
                if(__builtin_expect(cmd->cmd == LC_MAIN, 0))
                {
                    const struct entry_point_command *ec = (const struct entry_point_command *)cmd;
                    assert(ec->entryoff > 0);
                    fn = ((uintptr_t)header + ec->entryoff);
                    break;
                }
                cmd = (const struct load_command *)((uintptr_t)cmd + cmd->cmdsize);
            }
            
            if(fn == 0x0)
            {
                /* obvious reason */
                return false;
            }
            
            return KXCall(image_info->header->cputype, fn, NULL, 0);
        }
    }
    
    return true;
}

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
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "Init.h"
#include "Global.h"
#include "Validation.h"
#include "kext/KThread.h"
#include "../engine/emex64/core.h"
#include "../engine/call.h"

static int __argc = 0;
static char **__argv = NULL;
extern char **environ;

int TYLDCallEntry(cpu_type_t type,
                  uintptr_t fn)
{
    /* prepare arbitary frame */
    TYLDArbitaryFrame frame = { 0 };
    
    /*
     * encoding the target architecture
     * into the call address.
     */
    switch(type)
    {
        case CPU_TYPE_ARM64:
            frame.target = fn | kTYLDAddressArchEncode(kTYLDAddressArchARM64);
            break;
        case CPU_TYPE_EMEX64:
            frame.target = fn | kTYLDAddressArchEncode(kTYLDAddressArchEmex64);
            break;
        default:
            /* unsupported CPU type */
            __builtin_trap();
    }
    
    frame.args = (TYLDCallArgument[4]){
        {   /* argc */
            .valueKind = kTYLDValueInteger,
            .valueFlags = kTYLDValueFlagSigned,
            .align = 0,
            .size = (uint32_t)sizeof(int),
            .value.i64 = (int64_t)__argc,
        },
        {   /* argv */
            .valueKind = kTYLDValuePointer,
            .align = 0,
            .size = sizeof(void*),
            .value.ptr = __argv,
        },
        {   /* environ */
            .valueKind = kTYLDValuePointer,
            .align = 0,
            .size = sizeof(void*),
            .value.ptr = environ,
        },
        {   /* executable path (MARK: most people don't know the funny fact that apple passes 4 args) */
            .valueKind = kTYLDValuePointer,
            .align = 0,
            .size = sizeof(char*),
            .value.ptr = TYLDGlobal->API.executable_path,
        },
    };
    frame.argc = 2;
    
    if(tyld_call(&frame) != 0)
    {
        return -1;
    }
    
    return (int)frame.ret.value.i64;
}

LIBKERN_DEFINE_PATCHABLE(bool, TYLDMachOExecutionKickstart, (kxld_image_info_t *image_info))
{
    if(image_info == NULL)
    {
        return false;
    }
    
    /* execute MK_KEXT_BUNDLE's mod if available */
    if(image_info->object.header->filetype == MH_KEXT_BUNDLE)
    {
        if(image_info->kernel_extension.mod == NULL)
        {
            return false;
        }
        
        /* now lets initialize the kext it self */
        if(image_info->kernel_extension.mod->init)
        {
            kern_return_t kr = TYLDCallEntry(image_info->object.header->cputype, (uintptr_t)image_info->kernel_extension.mod->init);
            if(kr != KERN_SUCCESS)
            {
                return false;
            }
            else
            {
                image_info->kernel_extension.is_initialized = true;
            }
        }
        
        if(image_info->kernel_extension.mod->start)
        {
            pthread_t thread;
            if(pthread_create(&thread, NULL, TYLDKextThread, (void*)image_info) != 0)
            {
                return false;
            }
            image_info->kernel_extension.is_started = true;
            pthread_detach(thread);
        }
        else if(!(image_info->kernel_extension.mod->flags & KMOD_FLAG_PERSISTENT))
        {
            /* did its modifications, but KMOD_FLAG_PERSISTENT is disabled */
            kobject_release(image_info);
            return KERN_SUCCESS;
        }
    }
    else
    {
        /* call all constructors */
        if(image_info->object.header->filetype == MH_EXECUTE ||
           image_info->object.header->filetype == MH_DYLIB)
        {
            /* s0n tm */
        }
        
        /*
         * call the entry if it is a executable which
         * is necessary since executables have those.
         */
        if(image_info->object.header->filetype == MH_EXECUTE)
        {
            /* find the entry */
            const struct mach_header_64 *header = (struct mach_header_64 *)image_info->object.header;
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
            
            return TYLDCallEntry(image_info->object.header->cputype, fn) == 0;
        }
    }
    
    return true;
}

__attribute__((constructor))
static void __tyld_init_bootstrap(int argc, char **argv)
{
    /* lets hope we do not need to copy those */
    __argc = argc;
    __argv = argv;
}

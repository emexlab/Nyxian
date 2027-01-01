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
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "validation.h"
#include "../tyld.h"
#include "../engine/mask.h"

struct linkedit_data_command* findSignatureCommand(struct mach_header_64* header)
{
    uint8_t *imageHeaderPtr = (uint8_t*)header + sizeof(struct mach_header_64);
    struct load_command *command = (struct load_command *)imageHeaderPtr;
    struct linkedit_data_command* codeSignCommand = 0;
    for(int i = 0; i < header->ncmds; i++)
    {
        if(command->cmd == LC_CODE_SIGNATURE)
        {
            codeSignCommand = (struct linkedit_data_command*)command;
            break;
        }
        command = (struct load_command *)((void *)command + command->cmdsize);
    }
    return codeSignCommand;
}

LIBKERN_DEFINE_PATCHABLE(bool, TYLDMachObjectCPUTypeNeedsEmulator, (TYLDFile *file))
{
    switch(file->header->cputype)
    {
        case CPU_TYPE_ARM64:
            return kTYLDAddressArchNative != kTYLDAddressArchARM64;
        case CPU_TYPE_EMEX64:
            return kTYLDAddressArchNative != kTYLDAddressArchEmex64;
        default:
            return true;
    }
}

LIBKERN_DEFINE_PATCHABLE(bool, TYLDMachObjectValidate, (TYLDFile *file,
                                                        int rtld_flags,
                                                        kxld_image_info_t *image))
{
    /*
     * must be a 64bit header for now later
     * on we can also support 32bit through
     * a multi purpose userspace emulation
     * engine translator. showcased by emex64.
     */
    if(file->header->magic != MH_MAGIC_64)
    {
        errno = ENOEXEC;
        return false;
    }
    
    /*
     * allow only certain types of files like
     * executables, dylibs and kexts.
     */
    if(!(file->header->filetype == MH_KEXT_BUNDLE ||
         file->header->filetype == MH_DYLIB ||
         file->header->filetype == MH_EXECUTE))
    {
        errno = ENOEXEC;
        return false;
    }
    
    /*
     * only allow known types of CPU. Not only
     * natively, but all types supported by the
     * emulation engine.
     */
    if(!(file->header->cputype == CPU_TYPE_ARM64 ||
         file->header->cputype == CPU_TYPE_EMEX64))
    {
        errno = ENOEXEC;
        return false;
    }
    
    /* trying to locate the link edit data command */
    off_t sliceOffset = (uint8_t*)file->header - (uint8_t*)file->map;
    struct linkedit_data_command* linkEditDataCommand = findSignatureCommand(file->header);
    if(sliceOffset < 0 ||
       linkEditDataCommand == NULL ||
       linkEditDataCommand->datasize == 0 ||
       linkEditDataCommand->dataoff > file->size ||
       linkEditDataCommand->datasize > file->size - linkEditDataCommand->dataoff)
    {
        if(rtld_flags & RTLD_CS_STRICT)
        {
            errno = ENOEXEC;
            return false;
        }
        
        /* if apple says no TYLD can say yes =3 */
        image->execution_environment.use_emulator = true;
        return true;
    }
    
    /* binary must be signed, otherwise no execution */
    fsignatures_t siginfo = { .fs_file_start = sliceOffset, .fs_blob_start = (void*)(long)(linkEditDataCommand->dataoff), .fs_blob_size = linkEditDataCommand->datasize };
    fchecklv_t checkInfo = { .lv_file_start = sliceOffset, 0 }; /* the rest is zero by default */
    
    /* checking if apple likes the executable */
    if(fcntl(file->fileDescriptor, F_ADDFILESIGS_RETURN, &siginfo) == -1 ||
       fcntl(file->fileDescriptor, F_CHECK_LV, &checkInfo) == -1)
    {
        if(rtld_flags & RTLD_CS_STRICT)
        {
            errno = EPERM;
            return false;
        }
        
        /* if apple says no TYLD can say yes =3 */
        image->execution_environment.use_emulator = true;
        return true;
    }
    
    image->execution_environment.use_emulator = TYLDMachObjectCPUTypeNeedsEmulator(file);
    return true;
}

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
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "Validation.h"
#include "Policy.h"
#include "Error.h"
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
    /* trying to locate the link edit data command */
    off_t sliceOffset = (uint8_t*)file->header - (uint8_t*)file->map;
    struct linkedit_data_command* linkEditDataCommand = findSignatureCommand(file->header);
    if(sliceOffset < 0 ||
       linkEditDataCommand == NULL ||
       linkEditDataCommand->datasize == 0 ||
       linkEditDataCommand->dataoff > file->size ||
       linkEditDataCommand->datasize > file->size - linkEditDataCommand->dataoff)
    {
        if(image->execution_environment.policy & TYPOLICY_CS_STRICT)
        {
            TYLDErrorPush("(couldn't validate code signature, no 'LC_CODE_SIGNATURE' load command)");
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
        if(image->execution_environment.policy & TYPOLICY_CS_STRICT)
        {
            /* TODO: pass strings to code signature validation using fcntl, because XNU can tell us why */
            TYLDErrorPush("(code signature invalid)");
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

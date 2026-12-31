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
#include <assert.h>
#include <fcntl.h>
#include <mach/mach.h>
#include <pthread.h>
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "LCMachO.h"
#include "kxopen.h"
#include "validation.h"
#include "mapper.h"
#include "kmod.h"
#include "resolve.h"
#include "fixup.h"
#include "export.h"
#include "objc.h"
#include "reseal.h"
#include "call.h"

static bool g_kxld_sealed = false;
static os_unfair_lock g_kxld_lock = OS_UNFAIR_LOCK_INIT;

LIBKERN_DEFINE_PATCHABLE(kern_return_t, kxopen, (const char *path,
                                                 int mode,
                                                 kxld_image_info_t **export_info))
{
    int fd = open(path, O_RDWR);
    if(fd < 0)
    {
        return KERN_FAILURE;
    }
    
    kern_return_t kr = kxopen_with_fd(fd, mode, export_info);
    close(fd);
    return kr;
}

LIBKERN_DEFINE_PATCHABLE(kern_return_t, kxopen_with_fd, (int fd,
                                                         int mode,
                                                         kxld_image_info_t **export_info))
{
    if(fd < 0)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    os_unfair_lock_lock(&g_kxld_lock);
    if(g_kxld_sealed)
    {
        os_unfair_lock_unlock(&g_kxld_lock);
        return KERN_DENIED;
    }
    
    /* map machO */
    LCMachO *machO = LCMapMachOFromFDRO(dup(fd));
    if(machO == NULL)
    {
        goto out_failure;
    }
    
    /* checking if the kernel says(double meaning x3) this is signed */
    if(!KXValidateCodeSignature(machO))
    {
        LCUnmapMachO(machO);
        goto out_failure;
    }
    
    kxld_image_info_t *image_info = NULL;
    if(kobject_allocate(&image_info, GET_KOBJECT_MAIN_EVENT_HANDLER(kxld_image)) != KERN_SUCCESS)
    {
        LCUnmapMachO(machO);
        goto out_failure;
    }
    
    if(fcntl(machO->fd, F_GETPATH, image_info->path) != 0)
    {
        LCUnmapMachO(machO);
        kobject_release(image_info);
        goto out_failure;
    }
    
    bool success = KXMapMachOExecutable(machO, mode, image_info);
    LCUnmapMachO(machO);
    if(!success)
    {
        goto out_failure_destroy;
    }
    
    if(image_info->header->filetype == MH_KEXT_BUNDLE)
    {
        /*
         * we gotta get kmod first
         * optionally.. if not we
         * look for LC_MAIN.
         */
        KXLocateKmod(image_info);
        if(image_info->mod == NULL)
        {
            goto out_failure_destroy;
        }
        
        /* resolve dependencies versions */
        for(int64_t i = 0; i < (int64_t)image_info->mod->dependency_count; i++)
        {
            {
                kxld_image_info_t *depImageInfo;
                kern_return_t kr = KXGetRegisteredKextForIdentifier(image_info->mod->dependencies[i].identifier, &depImageInfo);
                if(kr != KERN_SUCCESS)
                {
                    goto revert;
                }
                
                if(depImageInfo->mod->version < image_info->mod->dependencies[i].min_version ||
                   depImageInfo->mod->version > image_info->mod->dependencies[i].max_version)
                {
                    goto revert;
                }
                
                /* so the kext knows on what version this dependency is */
                image_info->mod->dependencies[i].min_version = depImageInfo->mod->version;
                image_info->mod->dependencies[i].max_version = depImageInfo->mod->version;
                if(kobject_retain(depImageInfo) != KERN_SUCCESS)
                {
                    goto revert;
                }
                
                continue;
            }
        revert:
            {
                for(; i >= 0; i--)
                {
                    kxld_image_info_t *depImageInfo;
                    kern_return_t kr = KXGetRegisteredKextForIdentifier(image_info->mod->dependencies[i].identifier, &depImageInfo);
                    if(kr != KERN_SUCCESS)
                    {
                        fprintf(stderr, "failed to find previously resolvable dependency that was reference incremented.");
                        __builtin_trap();
                    }
                    kobject_release(depImageInfo);
                }
                goto out_failure_destroy;
            }
        }
        image_info->dependenciesResolved = true;
    }
    
    /* apply persistent flag if KXLD_NOCLOSE is set */
    if(mode & KXLD_NOCLOSE)
    {
        image_info->mod->flags |= KMOD_FLAG_PERSISTENT;
    }
    
    /* fixing up kmod and the blobs offsets */
    if(!KXApplyFixups(image_info))
    {
        goto out_failure_destroy;
    }
    
    /* still very unmappable */
    kern_return_t kr = KXRegisterKext(image_info);
    if(kr != KERN_SUCCESS)
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_kxld_lock);
        return kr;
    }
    
    /* now the spicy port with the symbol exports */
    if(!KXRegisterKextExports(image_info))
    {
        goto out_failure_destroy;
    }
    
    /*
     * for objectivec classes, but only
     * for arm64(native)
     */
    if(image_info->header->cputype == CPU_TYPE_ARM64 &&
       !KXRegisterObjCImage(image_info))
    {
        goto out_failure_destroy;
    }
    
    /* now resealing */
    if(!KXResealDataConst(image_info))
    {
        goto out_failure_destroy;
    }
    
    if(!KXMachOExecutionKickstart(image_info))
    {
        goto out_failure_destroy;
    }
    
    /* done =3 */
    os_unfair_lock_unlock(&g_kxld_lock);
    if(export_info)
    {
        *export_info = image_info;
    }
    return KERN_SUCCESS;
    
out_failure_destroy:
    kobject_release(image_info);
out_failure:
    os_unfair_lock_unlock(&g_kxld_lock);
    return KERN_FAILURE;
}

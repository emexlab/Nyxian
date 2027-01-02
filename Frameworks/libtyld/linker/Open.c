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
#include <os/lock.h>
#include <dlfcn.h>
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "Open.h"
#include "File.h"
#include "Validation.h"
#include "Image.h"
#include "Mapper.h"
#include "kext/KMod.h"
#include "resolve.h"
#include "Fixup.h"
#include "Export.h"
#include "ObjC.h"
#include "Init.h"
#include "InfoPopulate.h"

static os_unfair_lock g_tyld_lock = OS_UNFAIR_LOCK_INIT;

LIBKERN_DEFINE_PATCHABLE(void*, TYLDOpen, (const char *path,
                                           int flags))
{
    /*
     * opens the mach object safely with
     * temper protection using apples internal
     * file descriptor guards.
     */
    TYLDFile *file = TYLDFileCreateWithPath(path);
    if(file == NULL)
    {
        return NULL;
    }
    
    os_unfair_lock_lock(&g_tyld_lock);
    
    /*
     * validating entire integrity how the mach
     * object is built from bottom to top and
     * the flags and so on.
     */
    if(!TYLDFileValidateMachOStructure(file))
    {
        TYLDFileDestroy(file);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /*
     * this is the object that holds the lifecycle
     * of the mach object in it's hands =3
     */
    kxld_image_info_t *image_info = NULL;
    if(kobject_allocate(&image_info, GET_KOBJECT_MAIN_EVENT_HANDLER(kxld_image)) != KERN_SUCCESS)
    {
        TYLDFileDestroy(file);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    if(!TYLDInfoPopulate(file, image_info))
    {
        TYLDFileDestroy(file);
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /*
     * checking if tyld and XNU both agree on
     * the integrity of this mach object
     * file before doing anything with it.
     */
    if(!TYLDMachObjectValidate(file, flags, image_info))
    {
        TYLDFileDestroy(file);
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /* we need the path obviously */
    if(fcntl(file->fileDescriptor, F_GETPATH, image_info->identity.path) != 0)
    {
        TYLDFileDestroy(file);
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        /* caller set's errno */
        return NULL;
    }
    
    bool success = TYLDMapperMachObjectMap(file, flags, image_info);
    TYLDFileDestroy(file);
    if(!success)
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    if(image_info->object.header->filetype == MH_KEXT_BUNDLE)
    {
        /*
         * we gotta get kmod first
         * optionally.. if not we
         * look for LC_MAIN.
         */
        TYLDLocateKmod(image_info);
        if(image_info->kernel_extension.mod == NULL)
        {
            kobject_release(image_info);
            os_unfair_lock_unlock(&g_tyld_lock);
            return NULL;
        }
        
        /* resolve dependencies versions */
        for(int64_t i = 0; i < (int64_t)image_info->kernel_extension.mod->dependency_count; i++)
        {
            {
                kxld_image_info_t *depImageInfo;
                kern_return_t kr = KXGetRegisteredKextForIdentifier(image_info->kernel_extension.mod->dependencies[i].identifier, &depImageInfo);
                if(kr != KERN_SUCCESS)
                {
                    goto revert;
                }
                
                if(depImageInfo->kernel_extension.mod->version < image_info->kernel_extension.mod->dependencies[i].min_version ||
                   depImageInfo->kernel_extension.mod->version > image_info->kernel_extension.mod->dependencies[i].max_version)
                {
                    goto revert;
                }
                
                /* so the kext knows on what version this dependency is */
                image_info->kernel_extension.mod->dependencies[i].min_version = depImageInfo->kernel_extension.mod->version;
                image_info->kernel_extension.mod->dependencies[i].max_version = depImageInfo->kernel_extension.mod->version;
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
                    kern_return_t kr = KXGetRegisteredKextForIdentifier(image_info->kernel_extension.mod->dependencies[i].identifier, &depImageInfo);
                    if(kr != KERN_SUCCESS)
                    {
                        fprintf(stderr, "failed to find previously resolvable dependency that was reference incremented.");
                        __builtin_trap();
                    }
                    kobject_release(depImageInfo);
                }
                kobject_release(image_info);
                os_unfair_lock_unlock(&g_tyld_lock);
                return NULL;
            }
        }
        image_info->kernel_extension.dependencies_resolved = true;
    }
    
    /*
     * apply persistent flag if RTLD_NODELETE is set
     * this basically means the image cannot be unloaded
     * anymore.
     */
    if(flags & RTLD_NODELETE)
    {
        image_info->kernel_extension.mod->flags |= KMOD_FLAG_PERSISTENT;
    }
    
    /*
     * relocating all function pointers and so on
     * so that the image can call all sorts of symbols
     * easily.
     */
    if(!TYLDApplyFixups(image_info))
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /*
     * registers the mach object so it can be
     * referenced to later.
     */
    kern_return_t kr = KXRegisterKext(image_info);
    if(kr != KERN_SUCCESS)
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /* now the spicy port with the symbol exports */
    if(!TYLDRegisterKextExports(image_info))
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /*
     * for objectivec classes, but only
     * for arm64(native)
     */
    if(!TYLDRegisterObjCImage(image_info))
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /*
     * reseal the data const regions so
     * that it is safe.
     */
    if(!TYLDMapperMachObjectResealDataConst(image_info))
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /*
     * calls all constructors(s0n) and
     * if applicable the LC_MAIN entry
     * which is for MH_EXECUTE. It can
     * also if it is a kext bundle
     * bootstrap the kext.
     */
    if(!TYLDMachOExecutionKickstart(image_info))
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        return NULL;
    }
    
    /* now we are in buisness! */
    os_unfair_lock_unlock(&g_tyld_lock);
    return NULL;
}

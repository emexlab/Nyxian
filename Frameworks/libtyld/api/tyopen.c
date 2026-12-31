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
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <errno.h>
#include <os/lock.h>
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "tyopen.h"
#include "../linker/LCMachO.h"
#include "../linker/validation.h"
#include "../linker/image.h"
#include "../linker/mapper.h"
#include "../linker/kmod.h"
#include "../linker/resolve.h"
#include "../linker/fixup.h"
#include "../linker/export.h"
#include "../linker/objc.h"
#include "../linker/init.h"
#include "../linker/InfoPopulate.h"

static os_unfair_lock g_tyld_lock = OS_UNFAIR_LOCK_INIT;

LIBKERN_DEFINE_PATCHABLE(void *, tyopen, (const char *path,
                                          int flags))
{
    int fd = open(path, O_RDWR);
    if(fd < 0)
    {
        return NULL;
    }
    
    void *handle = tyopen_with_fd(fd, flags);
    close(fd);
    return handle;
}

LIBKERN_DEFINE_PATCHABLE(void *, tyopen_with_fd, (int fd,
                                                  int flags))
{
    if(fd < 0)
    {
        errno = EINVAL;
        return NULL;
    }
    
    os_unfair_lock_lock(&g_tyld_lock);
    
    /*
     * map mach object first, which is the
     * raw unlink edited mach object file.
     */
    LCMachO *machO = LCMapMachOFromFDRO(dup(fd));
    if(machO == NULL)
    {
        os_unfair_lock_unlock(&g_tyld_lock);
        errno = ENOMEM;
        return NULL;
    }
    
    /*
     * validating entire integrity how the mach
     * object is built from bottom to top.
     */
    if(!LCValidateMachOStructure(machO))
    {
        os_unfair_lock_unlock(&g_tyld_lock);
        errno = EBADEXEC;   /* executable is not supported */
        return NULL;
    }
    
    /*
     * this is the object that holds the lifecycle
     * of the mach object in it's hands =3
     */
    kxld_image_info_t *image_info = NULL;
    if(kobject_allocate(&image_info, GET_KOBJECT_MAIN_EVENT_HANDLER(kxld_image)) != KERN_SUCCESS)
    {
        LCUnmapMachO(machO);
        os_unfair_lock_unlock(&g_tyld_lock);
        errno = ENOMEM;
        return NULL;
    }
    
    if(!TYLDInfoPopulate(machO, image_info))
    {
        LCUnmapMachO(machO);
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        errno = EPERM;
        return NULL;
    }
    
    /*
     * checking if tyld and XNU both agree on
     * the integrity of this mach object
     * file before doing anything with it.
     */
    if(!TYLDMachObjectValidate(machO, flags, image_info))
    {
        LCUnmapMachO(machO);
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        errno = EPERM;
        return NULL;
    }
    
    /* we need the path obviously */
    if(fcntl(machO->fd, F_GETPATH, image_info->identity.path) != 0)
    {
        LCUnmapMachO(machO);
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        /* caller set's errno */
        return NULL;
    }
    
    bool success = TYLDMapperMachObjectMap(machO, flags, image_info);
    LCUnmapMachO(machO);
    if(!success)
    {
        kobject_release(image_info);
        os_unfair_lock_unlock(&g_tyld_lock);
        errno = ENOEXEC;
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
    if(image_info->object.header->cputype == CPU_TYPE_ARM64 &&
       !TYLDRegisterObjCImage(image_info))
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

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

#include "Image.h"
#include "resolve.h"
#include "../api/typolicy.h"
#include <assert.h>
#include <os/lock.h>

[[noreturn]] static inline void kpanic(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    __builtin_trap();
}

DEFINE_KOBJECT_MAIN_EVENT_HANDLER(kxld_image)
{
    /* handle size request */
    if(koarr == NULL)
    {
        return (int64_t)sizeof(kxld_image_info_t);
    }
    
    /* get our kobj */
    kxld_image_info_t *image_info = (kxld_image_info_t*)koarr[0];
    
    switch(mask)
    {
        case KOBJECT_EVENT_COPY:
        case KOBJECT_EVENT_SNAPSHOT:
            kpanic("attempting to copy or snapshot a kxld image object is illegal");
        case KOBJECT_EVENT_INIT:
            image_info->kernel_extension.safe_to_unmap = true;
            assert(typolicy(&image_info->execution_environment.policy, false) == 0);
            return 0;
        case KOBJECT_EVENT_DEINIT:
            if(image_info->kernel_extension.mod != NULL)
            {
                if(!(image_info->kernel_extension.mod->flags & KMOD_FLAG_PERSISTENT))
                {
                    if(image_info->kernel_extension.is_started && image_info->kernel_extension.mod->start)
                    {
                        kern_return_t kr = image_info->kernel_extension.mod->stop();
                        if(kr != KERN_SUCCESS)
                        {
                            kpanic("kext '%s' failed to stop: %s", image_info->kernel_extension.mod->identifier, mach_error_string(kr));
                        }
                    }
                    if(image_info->kernel_extension.is_initialized && image_info->kernel_extension.mod->deinit)
                    {
                        kern_return_t kr = image_info->kernel_extension.mod->deinit();
                        if(kr != KERN_SUCCESS)
                        {
                            kpanic("kext '%s' failed to deinitialize: %s", image_info->kernel_extension.mod->identifier, mach_error_string(kr));
                        }
                    }
                    kern_return_t kr = KXUnregisterKext(image_info);
                    if(kr != KERN_SUCCESS && kr != KERN_NOT_FOUND)
                    {
                        kpanic("kext '%s' failed to unregister: %s", image_info->kernel_extension.mod->identifier, mach_error_string(kr));
                    }
                }
                
                /* must come after, cause it may need a dependency to deinitialize */
                if(image_info->kernel_extension.dependencies_resolved)
                {
                    for(uint32_t i = 0; i < image_info->kernel_extension.mod->dependency_count; i++)
                    {
                        kxld_image_info_t *depImageInfo;
                        kern_return_t kr = KXGetRegisteredKextForIdentifier(image_info->kernel_extension.mod->dependencies[i].identifier, &depImageInfo);
                        if(kr != KERN_SUCCESS)
                        {
                            kpanic("failed to find previously resolvable dependency that was reference incremented");
                        }
                        kobject_release(depImageInfo);
                    }
                }
                
                /* then unmap */
                if(image_info->object.base != NULL && image_info->kernel_extension.safe_to_unmap)
                {
                    munmap(image_info->object.base, image_info->object.length);
                }
            }
            [[fallthrough]];    /* this is C23, fallthrough needs marking lol, apple fix your standard warn flags */
        default:
            return 0;
    }
}

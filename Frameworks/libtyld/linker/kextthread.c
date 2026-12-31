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

#include <pthread.h>
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "kextthread.h"
#include "image.h"
#include "call.h"

LIBKERN_DEFINE_PATCHABLE(void *, ksurface_kext_thread, (void *ii))
{
    /* invoking kextension start */
    kxld_image_info_t *image_info = (kxld_image_info_t*)ii;
    KXCallEntry(image_info->object.header->cputype, (uintptr_t)image_info->kernel_extension.mod->start, NULL, 0);
    image_info->kernel_extension.is_started = false;  /* because it stopped */
    if(!(image_info->kernel_extension.mod->flags & KMOD_FLAG_PERSISTENT))
    {
        kobject_release(image_info);
    }
    return NULL;
}

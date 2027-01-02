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
/*
 * Do not include the APIGlue header
 * since that one includes some API
 * from TYLD with the internal symbols
 * excluded and headers in TYLD use
 * #pragma once
 *
 * #include "APIGlue.h"
 */
#include "Global.h"
#include "Error.h"
#include "Open.h"
#include "Policy.h"
#include <Frameworks/Broadpatch/Broadpatch.h>

LIBKERN_DEFINE_PATCHABLE(void*, tyopen, (const char *path,
                                         int flags))
{
    os_unfair_lock_lock(&TYLDGlobal->Lock.api);
    
    /*
     * the APIGlue exists practically for error
     * report with tyerror().
     *
     * and APIGlue is also to have one lock
     * and to try multiple paths in tyopen
     * for example.
     */
    TYLDErrorReset();
    TYLDErrorPush("tyopen(%s, 0x%04lx): tried: ", path, flags);
    
    /*
     * later we will make a list of paths to try
     * and resolve labels in it like @executable_path
     * and @loader_path by using the libraries where
     * the call came from.
     */
    void *handle = NULL;
    {
        TYLDErrorPush("'%s' ", path);
        /*
         * opens the mach object safely with
         * temper protection using apples internal
         * file descriptor guards.
         *
         * from now on TYLD manages what error reason it is
         * or isint, only if it is a handle it means it didn't
         * and that we have to.
         */
        TYLDFile *file = TYLDFileCreateWithPath(path);
        if(file == NULL)
        {
            os_unfair_lock_unlock(&TYLDGlobal->Lock.api);
            return NULL;
        }
        
        handle = TYLDOpenHandle(file, flags);
        TYLDFileDestroy(file);
        
        if(handle != NULL)
        {
            TYLDErrorPush("(success)", path);
        }
    }
    
    os_unfair_lock_unlock(&TYLDGlobal->Lock.api);
    return NULL;
}

LIBKERN_DEFINE_PATCHABLE(char *, tyerror, (void))
{
    return TYLDErrorGet();
}

LIBKERN_DEFINE_PATCHABLE(int, typolicy, (int *policy,
                                         bool set_policy))
{
    /*
     * the pointer must always be set
     * by the logic of how the symbol
     * is intended to work.
     */
    if(policy == NULL)
    {
        errno = EINVAL;
        return -1;
    }
    
    int ret = 0;
    if(set_policy)
    {
        ret = TYLDPolicySetCurrent(*policy) ? 0 : -1;
    }
    else
    {
        *policy = TYLDPolicyGetCurrent();
    }
    
    /*
     * when the API denies then we just set
     * EPERM.
     */
    if(ret == -1)
    {
        errno = EPERM;
    }
    
    return 0;
}

LIBKERN_DEFINE_PATCHABLE(int, typolicy_supported, (void))
{
    return TYLDPolicyGetSupported();
}


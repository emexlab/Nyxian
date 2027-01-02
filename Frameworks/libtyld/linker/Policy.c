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

#include "Policy.h"
#include "Global.h"
#include <Frameworks/Broadpatch/Broadpatch.h>

/*
 * this macro may not be a constant since
 * policy flags may change in the future.
 */
#define TLPOLICY_SUPPORTED      (TLPOLICY_LOCK | TLPOLICY_MAP_PRIVATE | TLPOLICY_CS_STRICT)

LIBKERN_DEFINE_PATCHABLE(int, TYLDPolicyGetCurrent, (void))
{
    int policy = TLPOLICY_NONE;
    os_unfair_lock_lock(&TYLDGlobal->Lock.policy);
    policy = TYLDGlobal->Policy.current;
    os_unfair_lock_unlock(&TYLDGlobal->Lock.policy);
    return policy;
}

LIBKERN_DEFINE_PATCHABLE(bool, TYLDPolicySetCurrent, (int policy))
{
    if(policy & ~TLPOLICY_SUPPORTED)
    {
        /*
         * caller tried to set other policy
         * flags that are currently not
         * supported.
         */
        return false;
    }
    
    os_unfair_lock_lock(&TYLDGlobal->Lock.policy);
    if(TYLDGlobal->Policy.current & TLPOLICY_LOCK)
    {
        /*
         * caller tried to change policies while
         * policies are locked.
         */
        os_unfair_lock_unlock(&TYLDGlobal->Lock.policy);
        return false;
    }
    
    TYLDGlobal->Policy.current = policy;
    os_unfair_lock_unlock(&TYLDGlobal->Lock.policy);
    
    return true;
}

LIBKERN_DEFINE_PATCHABLE(int, TYLDPolicyGetSupported, (void))
{
    return TLPOLICY_SUPPORTED;
}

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

#include <errno.h>
#include <os/lock.h>
#include "typolicy.h"
#include "../linker/Global.h"

/*
 * this macro may not be a constant since
 * policy flags may change in the future.
 */
#define TYPOLICY_SUPPORTED      (TYPOLICY_LOCK | TYPOLICY_MAP_PRIVATE | TYPOLICY_CS_STRICT)

int typolicy(int *policy,
             bool set_policy)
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
    
    /*
     * only known policies shall be
     * set.
     */
    if(set_policy && (*policy & ~TYPOLICY_SUPPORTED))
    {
        errno = EINVAL;
        return -1;
    }
    
    os_unfair_lock_lock(&TYLDGlobal->Lock.policy);
    
    /*
     * policy cannot be locked which
     * is the case when it was prior
     * set with TYPOLICY_LOCK in the
     * policies.
     */
    if(set_policy && (TYLDGlobal->Policy.current & TYPOLICY_LOCK))
    {
        os_unfair_lock_unlock(&TYLDGlobal->Lock.policy);
        errno = EPERM;
        return -1;
    }
    
    /*
     * now we basically set the policy
     * and to safe logic and code size
     * we simply always set the current
     * policy to the policy ptr xD.
     */
    if(set_policy)
    {
        TYLDGlobal->Policy.current = *policy;
    }
    *policy = TYLDGlobal->Policy.current;
    
    os_unfair_lock_unlock(&TYLDGlobal->Lock.policy);
    
    return 0;
}

int typolicy_supported(void)
{
    return TYPOLICY_SUPPORTED;
}

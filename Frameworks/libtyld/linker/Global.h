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

#pragma once

#include <stdint.h>
#include <os/lock.h>
#include <mach/vm_types.h>
#include <sys/param.h>

struct TYLDGlobal {
    vm_size_t page_size;
    
    struct {
        /*
         * this lock is the main global TYLD
         * lock used to make sure no.. fucking
         * no API is running asynchronious in
         * a innapropriate way.
         */
        os_unfair_lock api;
        os_unfair_lock policy;
    } Lock;
    
    struct {
        /*
         * the executable path of the first
         * MH_EXECUTE managed by TYLD. This
         * is also used to resolve resources
         * using @executable_path in their
         * paths.
         */
        char executable_path[PATH_MAX];
        
        /*
         * later it will also have all images
         * and such and the symtab...
         *
         * to be continued...
         */
    } API;
    
    struct {
        /*
         * the policy this runs with  as of
         * right now.
         */
        int current;
    } Policy;
};

extern struct TYLDGlobal *TYLDGlobal;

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

#include "Global.h"
#include "Mapper.h"

struct TYLDGlobal *TYLDGlobal = &(struct TYLDGlobal){
    .Lock = {
        .api = OS_UNFAIR_LOCK_INIT,
        .policy = OS_UNFAIR_LOCK_INIT,
    },
    .API = {
        .executable_path = { 0 },
    },
    .Policy = {
        .current = 0,
    }
};

extern void __tyld_server_constructor(void);

__attribute__((constructor))
static void __TYLDGlobalInit(void)
{
    TYLDGlobal->page_size = TYLDMapperGetPageSize();
    __tyld_server_constructor();
}

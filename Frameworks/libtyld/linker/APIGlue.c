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

#include "APIGlue.h"
#include "Error.h"
#include "Open.h"
#include <Frameworks/Broadpatch/Broadpatch.h>

LIBKERN_DEFINE_PATCHABLE(void*, tyopen, (const char *path,
                                         int flags))
{
    /*
     * the APIGlue exists practically for error
     * report with tyerror().
     *
     * and APIGlue is also to have one lock
     * and to try multiple paths in tyopen
     * for example.
     */
    TYLDErrorReset();
    return TYLDOpen(path, flags);
}

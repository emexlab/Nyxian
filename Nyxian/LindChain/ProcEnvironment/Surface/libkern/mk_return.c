/*
 * SPDX-License-Identifier: LicenseRef-EPSL-1.2
 *
 * Copyright (C) 2026 emexlab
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

#include <LindChain/ProcEnvironment/Surface/libkern/mk_return.h>

const char *mk_error_string(mk_return_t mkr)
{
    switch(mkr)
    {
        case MK_SUCCESS:
            return "success";
        case MK_INVALID_ARGUMENT:
            return "invalid argument";
        case MK_INVALID_ADDRESS:
            return "invalid address";
        case MK_NOT_FOUND:
            return "not found";
        case MK_NO_SPACE:
            return "no space";
        case MK_FAILURE:
            return "failure";
        case MK_RESOURCE_SHORTAGE:
            return "resource shortage";
        case MK_POLICY:
            return "policy";
        case MK_DENIED:
            return "permission denied";
        case MK_NO_ACCESS:
            return "no access";
        case MK_NOT_SUPPORTED:
            return "not supported";
        case MK_MEMORY_PROTECTION_FAILURE:
            return "memory protection failure";
        default:
            return "unknown";
    }
}

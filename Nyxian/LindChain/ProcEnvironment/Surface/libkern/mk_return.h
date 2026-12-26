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

#pragma once

#include <stdint.h>

typedef int mk_return_t;

/* operation was successful */
#define MK_SUCCESS                      0

/* argument is not valid */
#define MK_INVALID_ARGUMENT             1

/*
 * address is not currently mapped
 * or physically available.
 */
#define MK_INVALID_ADDRESS              2

/* resource requested was not found */
#define MK_NOT_FOUND                    3

/*
 * a physical limitation or virtual
 * limitation was exceeded, which
 * means extended or inserting something
 * into a space was not possible.
 * For example when memory runs out
 * this is what is returned.
 */
#define MK_NO_SPACE                     4

/*
 * a operation could not be successfully
 * perfomed.
 */
#define MK_FAILURE                      5

/*
 * this failure can occur when something
 * runs out of resources. this may
 * not be permanetly the case.
 */
#define MK_RESOURCE_SHORTAGE            6

/* a policy was broken */
#define MK_POLICY                       7

/*
 * exceeding the capabilities of current
 * priveleges granted.
 */
#define MK_DENIED                       8

/* not accessible request was requested */
#define MK_NO_ACCESS                    9

/*
 * a functionality is not yet implemented
 * or may be deprecated. this may be or
 * may not be permanet, it depends on the
 * API.
 */
#define MK_NOT_SUPPORTED                10

/*
 * a certain mapping is not allowed, by
 * a memory protection.
 */
#define MK_MEMORY_PROTECTION_FAILURE    11

extern const char *mk_error_string(mk_return_t mkr);

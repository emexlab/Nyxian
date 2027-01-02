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

#include <stdbool.h>

/* none policy */
#define TYPOLICY_NONE           ((int)0x0000)

/*
 * this flag means the policy of TYLD
 * cannot be changed anymore, use this
 * to make sure that ur policy cannot
 * be altered anymore for example by
 * code TYLD loads, obviously this
 * only protects on the TYLD layer
 * code in mach objects is arbitary.
 *
 * view this basically as a safety
 * messure.
 */
#define TYPOLICY_LOCK           ((int)0x0001)

/*
 * this flag means TYLD will map all
 * segments of a mach object as a
 * private mapping, even executable
 * immutable ones not just data
 * ones.
 */
#define TYPOLICY_MAP_PRIVATE    ((int)0x0002)

/*
 * this means TYLD will always ask
 * XNU first if the code is signed.
 */
#define TYPOLICY_CS_STRICT      ((int)0x0004)

/*
 * this means TYLD will always emulate
 * no matter what.
 */
#define TYPOLICY_EMULATE_ONLY   ((int)0x0008)

#ifndef TYLD_IS_API_GLUE
int TYLDPolicyGetCurrent(void);
bool TYLDPolicySetCurrent(int policy);
int TYLDPolicyGetSupported(void);
#endif /* TYLD_IS_API_GLUE */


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

#include <dlfcn.h>

/*
 * this is so we can get the flags
 * outside of Policy API while we
 * don't take the internal symbols.
 */
#define TYLD_IS_API_GLUE 1
#include "Policy.h"
#undef TYLD_IS_API_GLUE

/*
 * opens mach object from virtual file
 * system and returns a handle which
 * you can use inside the TYLD api.
 */
void *tyopen(const char *path, int flags);

/* returns the current error string */
char *tyerror(void);

/*
 * when set_policy is false typolicy
 * will instead return the current policy
 * TYLD operates at.
 *
 * when setting policy make sure it is a
 * supported policy.
 */
int typolicy(int *policy, bool set_policy);

/*
 * returns the current policy flags supported
 * this is so this code can be used dynamically.
 */
int typolicy_supported(void);

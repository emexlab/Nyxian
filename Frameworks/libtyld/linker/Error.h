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
#include <stdbool.h>
#include <stddef.h>

/* TLS based stacked error API */

/*
 * call this on every tyapi symbol
 * to cleanup the errors that happened
 * so they don't mix.
 */
void TYLDErrorReset(void);

/*
 * pushes one error so we can literally
 * nicely construct the diagnostics, on
 * failure we simply dont pop the prefix.
 * and on failure the caller pops the prefix
 * since the prefix is just to direct where
 * the error message came from.
 */
bool TYLDErrorPush(const char *fmt, ...);


void TYLDErrorPop(void);
char *TYLDErrorGet(void);

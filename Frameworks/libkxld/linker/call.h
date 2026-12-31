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
#include "image.h"

/* native caller */
int KXCallNative(uintptr_t fn, char **argv, int argc);

/* architecture specific caller */
int KXCallARM64(uintptr_t fn, char **argv, int argc);
int KXCallEMEX64(uintptr_t fn, char **argv, int argc);

/* everything caller */
int KXCall(cpu_type_t type, uintptr_t fn, char **argv, int argc);

bool KXMachOExecutionKickstart(kxld_image_info_t *image_info);

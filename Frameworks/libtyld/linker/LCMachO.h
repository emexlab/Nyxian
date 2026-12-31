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

typedef struct {
    int fd;
    bool ro;
    char *path;
    void *map;
    size_t size;
    struct mach_header_64 *header;
} LCMachO;

LCMachO *LCMapMachO(const char *path, bool readOnly);
LCMachO *LCMapMachOFromFDRO(int fd);
void LCUnmapMachO(LCMachO *machO);

bool LCValidateMachOStructure(LCMachO *machO);

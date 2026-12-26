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

#include <LindChain/ProcEnvironment/LiveContainer/LCMachOUtils.h>
#include <LindChain/ProcEnvironment/Surface/libkern/kxld/image.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/param.h>
#include <mach-o/loader.h>
#include <mach-o/ldsyms.h>

typedef struct {
    char *name;
    void *addr;
} kx_export_t;

void KXRegisterExportCore(const char *name, void *addr);
void KXRegisterExport(const char *name, void *addr);
void *KXResolve(const char *name);

kern_return_t KXRegisterKext(kxld_image_info_t *image_info);
kern_return_t KXUnregisterKext(kxld_image_info_t *image_info);
kern_return_t KXGetRegisteredKextForIdentifier(const char *identifier, kxld_image_info_t **image_info);

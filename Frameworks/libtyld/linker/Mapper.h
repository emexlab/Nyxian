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

#include "File.h"
#include "Image.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/param.h>
#include <mach-o/loader.h>
#include <mach-o/ldsyms.h>

typedef struct {
    bool is_mapped;
    int protection;
    uintptr_t start_address;
    uintptr_t end_address;
} TYLDMapping;

extern vm_size_t TYLDMapperGetPageSize(void);

extern int TYLDMapperMMAPProtectionGetInitial(void);
extern int TYLDMapperMMAPFlagsGetInitial(void);

extern TYLDMapping TYLDMapperGetInitialMapping(int filetype, int flags, uintptr_t start_address, uintptr_t end_address);

extern int TYLDMapperMMAPProtectionFromVMProtection(vm_prot_t vm_prot);
extern int TYLDMapperMMAPFlagsGetForProtection(int prot, int policy, int rtld_flags);

extern void *TYLDMapperMMAP(void *address, size_t length, int prot, int flags, TYLDFile *file, off_t offset);
extern int TYLDMapperMPotect(void *address, size_t length, int prot);

extern bool TYLDMapperMachObjectMap(TYLDFile *file, int rtld_flags, kxld_image_info_t *image);
extern bool TYLDMapperMachObjectResealDataConst(kxld_image_info_t *image);

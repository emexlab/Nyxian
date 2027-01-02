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

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys/stat.h>
#include <Nyxian/LindChain/Private/sys/guarded.h>
#include <mach-o/loader.h>
#include <sys/param.h>

typedef struct {
    /* the path of the file */
    char path[PATH_MAX];
    
    /*
     * guarded file descriptor
     * only TYLDFile can destroy
     * the guard again. This is to
     * make sure the file cannot
     * be tempered with during linkage
     * without crash or without
     * substangle reversing or
     * patching and mainly since
     * BSD file descriptors are a process
     * global namespace.
     */
    int fileDescriptor;
    
    /*
     * the guard, just read previous
     * comment on why.
     */
    guardid_t fileGuard;
    
    /*
     * information we use to make
     * file interactions safe.
     */
    ino64_t inode;
    dev_t dev;
    size_t size;
    mode_t mode;
    struct timespec atimespec;
    struct timespec ctimespec;
    struct timespec mtimespec;
    
    /* mapped file */
    void *map;
    struct mach_header_64 *header;
} TYLDFile;

TYLDFile *TYLDFileCreateWithPath(const char *path);
void TYLDFileDestroy(TYLDFile *file);
bool TYLDFileIsValid(TYLDFile *file);
bool TYLDFileValidateMachOStructure(TYLDFile *file);

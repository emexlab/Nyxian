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

/* ----------------------------------------------------------------------
 *  Apple API Headers
 * -------------------------------------------------------------------- */
#include <spawn.h>
#include <limits.h>

#ifndef POSIX_SPAWN_SETSID
#define POSIX_SPAWN_SETSID 0x0400
#endif

/* https://github.com/apple/darwin-xnu/blob/2ff845c2e033bd0ff64b5b6aa6063a1f8f65aa32/bsd/sys/spawn_internal.h#L352-L360 */
typedef enum {
    PSFA_OPEN = 0,
    PSFA_CLOSE = 1,
    PSFA_DUP2 = 2,
    PSFA_INHERIT = 3,
    PSFA_FILEPORT_DUP2 = 4,
    PSFA_CHDIR = 5,
    PSFA_FCHDIR = 6
} psfa_t;

/* https://github.com/apple/darwin-xnu/blob/2ff845c2e033bd0ff64b5b6aa6063a1f8f65aa32/bsd/sys/spawn_internal.h#L375-L394 */
typedef struct _psfa_action {
    psfa_t  psfaa_type;                         /* file action type */
    union {
        int psfaa_filedes;                  /* fd to operate on */
        mach_port_name_t psfaa_fileport;    /* fileport to operate on */
    };
    union {
        struct {
            int     psfao_oflag;            /* open flags to use */
            mode_t  psfao_mode;             /* mode for open */
            char    psfao_path[PATH_MAX];   /* path to open */
        } psfaa_openargs;
        struct {
            int psfad_newfiledes;           /* new file descriptor to use */
        } psfaa_dup2args;
        struct {
            char    psfac_path[PATH_MAX];   /* path to chdir */
        } psfaa_chdirargs;
    };
} _psfa_action_t;

/* https://github.com/apple/darwin-xnu/blob/2ff845c2e033bd0ff64b5b6aa6063a1f8f65aa32/bsd/sys/spawn_internal.h#L414 */
typedef struct _posix_spawn_file_actions {
    int             psfa_act_alloc;         /* available actions space */
    int             psfa_act_count;         /* count of defined actions */
    _psfa_action_t  psfa_act_acts[];        /* actions array (uses c99) */
} *_posix_spawn_file_actions_t;

void environment_posix_spawn_init(void);

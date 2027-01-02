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
#include <string.h>
#include <mach-o/loader.h>

static inline struct load_command *TYLDMachOToolsFindLCCommand(struct mach_header_64* header,
                                                               uint32_t cmd)
{
    struct load_command *command = (struct load_command*)(header + 1);
    for(int i = 0; i < header->ncmds; i++)
    {
        if(command->cmd == cmd)
        {
            return command;
        }
        command = (struct load_command*)((void *)command + command->cmdsize);
    }
    return NULL;
}

static inline struct segment_command_64 *TYLDMachOToolsFindSegmentCommand(struct mach_header_64* header,
                                                                          const char *type)
{
    struct segment_command_64 *command = (struct segment_command_64*)(header + 1);
    for(int i = 0; i < header->ncmds; i++)
    {
        if(command->cmd == LC_SEGMENT_64 &&
           strncmp(command->segname, type, sizeof(command->segname)) == 0)
        {
            return command;
        }
        command = (struct segment_command_64*)((void*)command + command->cmdsize);
    }
    return NULL;
}

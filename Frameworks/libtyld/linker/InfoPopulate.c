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

#include "InfoPopulate.h"
#include "Error.h"

bool TYLDInfoPopulate(TYLDFile *file,
                      kxld_image_info_t *image_info)
{
    /*
     * We have to look for LC_RPATH and
     * LC_UUID and populate them into
     * the info image later we also expand them.
     */
    uint64_t ncmds = file->header->ncmds;
    struct load_command *ptr = (void*)((uintptr_t)file->header + (uintptr_t)sizeof(struct mach_header_64));
    for(uint64_t index = 0; index < ncmds; index++)
    {
        switch(ptr->cmd)
        {
            case LC_RPATH:
            {
                struct rpath_command *rpath_cmd = (struct rpath_command*)ptr;
                
                /*
                 * according to lc_str documentation I just
                 * read we find the string by adding the
                 * rpath offset to after the end of the
                 * load command.
                 */
                const char *rpath = (char*)((uintptr_t)ptr + (uintptr_t)rpath_cmd->path.offset);
                if(rpath_cmd->path.offset > (rpath_cmd->cmdsize - rpath_cmd->path.offset))
                {
                    /*
                     * offset would underflow the command
                     * size.
                     */
                    TYLDErrorPush("(mach-o structure flawed)");
                    return false;
                }
                
                /*
                 * now we copy the rpath out
                 * into the identity information.
                 */
                size_t size = (size_t)(rpath_cmd->cmdsize - rpath_cmd->path.offset);
                strlcpy(image_info->identity.rpath, rpath, size);
                break;
            }
            case LC_UUID:
            {
                struct uuid_command *uuid_cmd = (struct uuid_command*)ptr;
            }
            default:
                break;
        }
        *((uintptr_t*)&ptr) += (uint64_t)ptr->cmdsize;
    }
    
    return true;
}

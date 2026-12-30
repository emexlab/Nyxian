/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 emexlab
 *
 * This file is part of emex64.
 *
 * emex64 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * emex64 is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with emex64. If not, see <https://www.gnu.org/licenses/>.
 */

#include <stdlib.h>
#include <string.h>
#include "rpath.h"

static const char *rpath_allowed_chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ1234567890/@._-";

static bool __e64_rpath_has_valid_prefix(const char *rpath)
{
    if(rpath[0] == '/')
    {
        return true;
    }
    
    /*
     * checking prefixes, which can only be one of
     * these tokens.
     */
    const char *tokens[] = {"@loader_path", "@executable_path", "@rpath"};
    for(size_t i = 0; i < 3; i++)
    {
        size_t len = strlen(tokens[i]);
        if(strncmp(rpath, tokens[i], len) == 0 && (rpath[len] == '\0' || rpath[len] == '/'))
        {
            return true;
        }
    }
    
    return false;
}

bool __e64_rpath_valid(const char *rpath)
{
    /* most obvious case */
    if(rpath == NULL)
    {
        return false;
    }
    
    /* bounds check */
    size_t rpath_len;
    rpath_len = strnlen(rpath, RPATH_MAX);
    if(rpath_len >= RPATH_MAX)
    {
        return false;
    }
    
    /*
     * a null terminator is not a valid
     * rpath.
     */
    if(rpath[0] == '\0')
    {
        return false;
    }
    
    /*
     * ensure every character is in the
     * allow list to prevent a attacker
     * from for example injecting
     * whitespaces into the rpath.
     */
    if(rpath[strspn(rpath, rpath_allowed_chars)] != '\0')
    {
        return false;
    }
    
    /* validating valid DYLD root prefix. */
    if(!__e64_rpath_has_valid_prefix(rpath))
    {
        return false;
    }
    
    /*
     * making sure there is no @ after
     * the first character in rpath
     * before reaching the nullterminator
     * inside the buffer.
     */
    if(strchr(rpath + 1, '@') != NULL)
    {
        return false;
    }
    
    return true;
}

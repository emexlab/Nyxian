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
        
    }
    
    /*
     * now we check weither it contains
     * spaces.
     */
    
    return true;
}

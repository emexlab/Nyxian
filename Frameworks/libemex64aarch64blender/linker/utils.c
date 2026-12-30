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

#include <stdio.h>
#include <string.h>
#include "utils.h"

void __e64_get_dir_name(const char *file_path,
                        char *out,
                        size_t out_sz)
{
    if(file_path == NULL || out_sz == 0)
    {
        if(out_sz > 0)
        {
            out[0] = '\0';
        }
        return;
    }
    const char *slash = strrchr(file_path, '/');
    if(slash == NULL)
    {
        snprintf(out, out_sz, ".");
    }
    else if(slash == file_path)
    {
        snprintf(out, out_sz, "/");
    }
    else
    {
        size_t len = (size_t)(slash - file_path);
        if(len >= out_sz) len = out_sz - 1;
        memcpy(out, file_path, len);
        out[len] = '\0';
    }
}

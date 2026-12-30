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

#pragma once

#include <stdbool.h>
#include <sys/syslimits.h>

/*
 * the maximum length for a runpath
 * will be the PATH_MAX, since
 * UNIX...
 * also RPATH_MAX defines the maximum
 * size of the buffer including the
 * null terminator.
 */
#define RPATH_MAX       PATH_MAX

/*
 * the default shall always be the
 * loader path.
 */
#define RPATH_DEFAULT   "@loader_path"

bool __e64_rpath_valid(const char *rpath);

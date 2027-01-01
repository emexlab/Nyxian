/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 emexlab
 *
 * This file is part of EmexLoader.
 *
 * EmexLoader is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EmexLoader is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with EmexLoader. If not, see <https://www.gnu.org/licenses/>.
 */

#include <stdio.h>
#import <Foundation/Foundation.h>
#import <Frameworks/libtyld/tyld.h>
#import <Frameworks/Broadpatch/Broadpatch.h>

int main(int argc, const char * argv[])
{
    void *handle = tyopen("/Users/catelyn/Documents/GitHub/meow/emexOS/test/test", RTLD_LAZY | RTLD_MAP_PRIVATE);
    if(handle == NULL)
    {
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}

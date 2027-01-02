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

/* none policy */
#define TYPOLICY_NONE           ((int)0x0000)

/*
 * this flag means the policy of TYLD
 * cannot be changed anymore, use this
 * to make sure that ur policy cannot
 * be altered anymore for example by
 * code TYLD loads, obviously this
 * only protects on the TYLD layer
 * code in mach objects is arbitary.
 *
 * view this basically as a safety
 * messure.
 */
#define TYPOLICY_LOCK           ((int)0x0001)

/*
 * this flag means TYLD will map all
 * segments of a mach object as a
 * private mapping, even executable
 * immutable ones not just data
 * ones.
 */
#define TYPOLICY_MAP_PRIVATE    ((int)0x0002)

/*
 * this means TYLD will always ask
 * XNU first if the code is signed.
 */
#define TYPOLICY_CS_STRICT      ((int)0x0004)

/*
 * this means TYLD will always emulate
 * no matter what.
 */
#define TYPOLICY_EMULATE_ONLY   ((int)0x0008)

/*
 * when set_policy is false typolicy
 * will instead return the current policy
 * TYLD operates at.
 *
 * when setting policy make sure it is a
 * supported policy.
 */
int typolicy(int *policy, bool set_policy);

/*
 * returns the current policy flags supported
 * this is so this code can be used dynamically.
 */
int typolicy_supported(void);

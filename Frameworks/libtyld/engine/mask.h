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

#include <stdint.h>

#define kTYLDAddressArchMask        (uint64_t)(0xFFFF000000000000)
#define kTYLDAddressPointerMask     (uint64_t)(0x0000FFFFFFFFFFFF)

typedef enum: uint16_t {
    kTYLDAddressArchARM64 =     0xAA64,
    kTYLDAddressArchEmex64 =    0xEE64,
} TYLDAddressArchFlavour;

#if __arm64__ || __aarch64__
#define kTYLDAddressArchNative  kTYLDAddressArchARM64
#elif __emex64__
#define kTYLDAddressArchNative  kTYLDAddressArchEmex64
#else
#error "architecture is not supported"
#endif /* __arm64__ || __aarch64__ */

#define kTYLDAddressArchShift           48
#define kTYLDAddressArchEncode(flavour) (((uint64_t)(flavour) << kTYLDAddressArchShift) & kTYLDAddressArchMask)
#define kTYLDAddressArchDecode(addr)    ((TYLDAddressArchFlavour)(((uint64_t)(addr) & kTYLDAddressArchMask) >> kTYLDAddressArchShift))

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
#include "mask.h"

typedef enum: uint8_t {
    kTYLDValueVoid = 0,
    kTYLDValueInteger,
    kTYLDValuePointer,
    kTYLDValueFloat,
    kTYLDValueVector,
    kTYLDValueStruct,
} TYLDValueKind;

typedef enum: uint8_t {
    kTYLDValueFlagSigned =          1u << 0,
    kTYLDValueFlagHFA_F32 =         1u << 1,
    kTYLDValueFlagHFA_F64 =         1u << 2,
    kTYLDValueFlagIndirectReturn =  1u << 3,
} TYLDValueFlags;

typedef enum: uint8_t {
    kTYLDCallFlagVariadic = 1u << 0,
} TYLDCallFlags;

typedef struct {
    TYLDValueKind valueKind;
    TYLDValueFlags valueFlags;
    uint16_t align;
    uint32_t size;
    uint64_t _reserved;
    _Alignas(16) union {
        uint64_t u64;
        int64_t i64;
        uint8_t bytes[16];
        const void *ptr;
    } value;
} TYLDCallArgument;

typedef struct {
    TYLDValueKind kind;
    TYLDValueFlags flags;
    uint16_t align;
    uint32_t size;
    uint64_t _reserved;
    _Alignas(16) union {
        uint64_t u64;
        int64_t i64;
        uint8_t bytes[16];
        void *buf;
    } value;
} TYLDReturnArgument;

typedef struct {
    uint64_t target;
    TYLDCallFlags flags;
    uint32_t fixed_argc;
    TYLDCallArgument *args;
    uint32_t argc;
    uint32_t _pad;
    TYLDReturnArgument ret;
} TYLDArbitaryFrame;

int tyld_call(TYLDArbitaryFrame *frame);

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
#include <stdbool.h>
#include <pthread.h>
#include "type.h"

#define EMEX64_MAX_ARGS             16
#define EMEX64_MAX_ILEN             (1 + EMEX64_MAX_ARGS * 9)

#define E64_NATIVE_MASK             UINT64_C(0xFFFF000000000000)
#define E64_NATIVE_ARM64            UINT64_C(0xAA64000000000000)
#define E64_ADDRESS_MASK            UINT64_C(0x0000FFFFFFFFFFFF)

typedef union {
    uint64_t u64;
    uint32_t u32;
    int64_t i64;
    int32_t i32;
    double f64;
    float f32;
} fpreg_t;

typedef struct e64core {
    /*
     * a array of all register files the core
     * has.
     */
    uint64_t registers[kE64RegisterMAX + 1];
    uint64_t extended_registers[kE64RegisterExtendedMAX + 1];
    fpreg_t floating_point_registers[kE64FloatingRegisterMAX + 1];

    /*
     * currently decoding or decoded operation
     * it gives the instruction the program
     * counter is on rn meaning.
     */
    struct {
        /*
         * the instruction cache holds all bytes a instruction
         * can contain at a maximum at the current PC address,
         * it exists for clean synchronisation later when
         * multithreading gets added. for a future reader:
         * it is necessary to count + 8, otherwise bb_read
         * might overread the inscache.
         *
         * And the immediate cache stores all immediates into
         * a cache so they can like registers be used inside
         * the parameter pointer array.
         */
        uint8_t instruction_cache[EMEX64_MAX_ILEN + 8];
        uint64_t immediate_cache[EMEX64_MAX_ARGS];

        /*
         * size of decoded instruction so that the cpu
         * can correctly increment the program counter.
         */
        size_t instruction_size;

        /*
         * the opcode it self, so the cpu knows what to
         * execute. The opcode entry which tells the decoder
         * how to decode the instruction.
         */
        E64Opcode opcode;
        const struct emex64_opfunc_entry *opcode_entry;

        /*
         * pointer array for parameters, at emulation we
         * dont have many emulation options so we stuff
         * each parameter into this array.. register
         * immediate, etc.
         */
        size_t param_count;
        uint64_t *param[EMEX64_MAX_ARGS];
        E64ParameterCoding param_coding[EMEX64_MAX_ARGS];
    } op;
} *e64core_t;

typedef void (*emex64_opfunc_t)(e64core_t core);

typedef struct emex64_opfunc_entry {
    emex64_opfunc_t func;
    uint8_t minargs;
    uint8_t maxargs;
} emex64_opfunc_entry_t;

uint64_t e64_fn_call(uintptr_t fn, uint64_t args[8]);

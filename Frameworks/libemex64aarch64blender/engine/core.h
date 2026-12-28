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

#define EMEX64_PAC_CACHE_ENTRIES    128
#define EMEX64_FAST_PAGES           256

#define emex64_instruction_faulted(core) \
    ((core)->cr_state.crexc.exception != kE64ExceptionNone && (core)->trap.exception_at_start == kE64ExceptionNone)

#define EMEX64_FETCH_PAGES 64

typedef union {
    uint64_t u64;
    uint32_t u32;
    int64_t i64;
    int32_t i32;
    double f64;
    float f32;
} FPReg;

typedef struct emex64_pac_cache_entry {
    uint64_t key;
    uint64_t ptr;
    uint64_t modifier;
    uint64_t signature;
} emex64_pac_cache_entry_t;

typedef struct emex64_fast_page {
    uint64_t key;
    uint64_t ppage;
    uint64_t map_seq;
    uint64_t ctx;
} emex64_fast_page_t;

static inline uint64_t emex64_pac_cache_index(uint64_t ptr,
                                              uint64_t modifier)
{
    return (ptr ^ (ptr >> 7) ^ modifier ^ (modifier >> 4)) & (EMEX64_PAC_CACHE_ENTRIES - 1);
}

typedef struct e64core {

    /* the pthread this core is running on on the host */
    pthread_t pthread;

    /* a array of all (control) registers */
    uint64_t rl[kE64RegisterMAX + 1];
    uint64_t erl[kE64RegisterExtendedMAX + 1];
    FPReg frl[kE64FloatingRegisterMAX + 1];

    /* data of currently decoding or decoded operation */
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
        uint8_t inscache[EMEX64_MAX_ILEN + 8];
        uint64_t immcache[EMEX64_MAX_ARGS];

        /*
         * lenght of decoded instruction so that the cpu
         * can correctly increment the program counter.
         */
        uint8_t ilen;

        /*
         * the opcode it self, so the cpu knows what to
         * execute. The opcode entry which tells the decoder
         * how to decode the instruction.
         */
        E64Opcode opcode;
        const struct emex64_opfunc_entry *opce;

        /*
         * pointer array for parameters, at emulation we
         * dont have many emulation options so we stuff
         * each parameter into this array.. register
         * immediate, etc.
         */
        uint8_t param_cnt;
        uint64_t **param;
        E64ParameterCoding *param_coding;
        uint64_t *param_store[EMEX64_MAX_ARGS];
        E64ParameterCoding coding_store[EMEX64_MAX_ARGS];
    } op;

    bool run_break;
} *e64core_t;

typedef void (*emex64_opfunc_t)(e64core_t core);

typedef struct emex64_opfunc_entry {
    emex64_opfunc_t func;
    uint8_t minargs;
    uint8_t maxargs;
    uint32_t argmask;
    uint16_t isa;
} emex64_opfunc_entry_t;

uint64_t e64_fn_call(uintptr_t fn, uint64_t args[8]);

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
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if defined(__x86_64__)
#include <immintrin.h>
#endif /* __x86_64__ */
#include <fenv.h>
#include <math.h>
#include <dlfcn.h>
#include "opcode.h"
#include "tyld_ecall.h"
#include "../mask.h"

#define DEFINE_EMEX64_ARITHMETIC_OP(act)                                                                                                    \
    *(core->op.param[0]) = *(core->op.param[core->op.param_count - 2]) act *(core->op.param[core->op.param_count - 1]);                     \

#define DEFINE_EMEX64_SIGNED_ARITHMETIC_OP(act)                                                                                             \
    *(core->op.param[0]) = (int64_t)*(core->op.param[core->op.param_count - 2]) act (int64_t)*(core->op.param[core->op.param_count - 1]);   \

#define DEFINE_EMEX64_ARITHMETIC_OP_ZERO_BAD(act)                                                                                           \
    uint64_t *operand[2] = { core->op.param[core->op.param_count - 2], core->op.param[core->op.param_count - 1] };                          \
    if(*operand[1] == 0)                                                                                                                    \
    {                                                                                                                                       \
        __builtin_trap();                                                                                                                   \
        return;                                                                                                                             \
    }                                                                                                                                       \
    *(core->op.param[0]) = *operand[0] act *operand[1];

#define DEFINE_EMEX64_SIGNED_ARITHMETIC_OP_ZERO_BAD(act)                                                                                    \
    uint64_t *operand[2] = { core->op.param[core->op.param_count - 2], core->op.param[core->op.param_count - 1] };                          \
    if(*operand[1] == 0)                                                                                                                    \
    {                                                                                                                                       \
        __builtin_trap();                                                                                                                   \
        return;                                                                                                                             \
    }                                                                                                                                       \
    *(core->op.param[0]) = (int64_t)*operand[0] act (int64_t)*operand[1];

#define EMEX64_DW_A         ((uint32_t)*(core->op.param[core->op.param_count - 2]))
#define EMEX64_DW_B         ((uint32_t)*(core->op.param[core->op.param_count - 1]))
#define EMEX64_DW_ZEXT(v)   ((uint64_t)(uint32_t)(v))
#define EMEX64_DW_SEXT(v)   ((uint64_t)(int64_t)(int32_t)(uint32_t)(v))

#pragma STDC FENV_ACCESS    ON

#define DST         (core->op.param[0])
#define SRC_A       (core->op.param[core->op.param_count - 2])
#define SRC_B       (core->op.param[core->op.param_count - 1])
#define SRC_LAST    (core->op.param[core->op.param_count - 1])

#define FPU_BINARY(name, T, get, put, expr)                                 \
void e64##name(e64core_t core)                                              \
{                                                                           \
    unsigned rm = fpu_begin(core);                                          \
    volatile T a = get(SRC_A);                                              \
    volatile T b = get(SRC_B);                                              \
    volatile T r = (expr);                                                  \
    fpu_end(core, rm, 0);                                                   \
    put(DST, r);                                                            \
}

#define FPU_COMPARE(name, T, get)                                           \
void e64##name(e64core_t core)                                              \
{                                                                           \
    unsigned rm = fpu_begin(core);                                          \
    volatile T a = get(core->op.param[0]);                                  \
    volatile T b = get(core->op.param[1]);                                  \
    uint64_t cf;                                                            \
    if(isunordered(a, b))                                                   \
    {                                                                       \
        cf = kE64CompareFlagU;                                              \
    }                                                                       \
    else                                                                    \
    {                                                                       \
        cf = (a == b) * kE64CompareFlagZ | isless(a, b) * kE64CompareFlagL | isgreater(a, b) * kE64CompareFlagG; \
    }                                                                       \
    fpu_end(core, rm, 0);                                                   \
    core->registers[kE64RegisterCF] = cf;                                   \
}

#define FPU_FROM_INT(name, IT, T, put)                                      \
void e64##name(e64core_t core)                                              \
{                                                                           \
    unsigned rm = fpu_begin(core);                                          \
    volatile IT a = (IT)*SRC_LAST;                                          \
    volatile T r = (T)a;                                                    \
    fpu_end(core, rm, 0);                                                   \
    put(DST, r);                                                            \
}

#define FPU_TO_SIGNED(name, T, get)                                         \
void e64##name(e64core_t core)                                              \
{                                                                           \
    unsigned rm = fpu_begin(core);                                          \
    volatile T a = get(SRC_LAST);                                           \
    int64_t r;                                                              \
    uint64_t extra = 0;                                                     \
    if(isnan(a))                                                            \
    {                                                                       \
        r = 0;                                                              \
        extra = E64_FPC_NV;                                                 \
    }                                                                       \
    else if(a >= (T)9223372036854775808.0)                                  \
    {                                                                       \
        r = INT64_MAX;                                                      \
        extra = E64_FPC_NV;                                                 \
    }                                                                       \
    else if(a < (T)-9223372036854775808.0)                                  \
    {                                                                       \
        r = INT64_MIN;                                                      \
        extra = E64_FPC_NV;                                                 \
    }                                                                       \
    else                                                                    \
    {                                                                       \
        r = (int64_t)a;                                                     \
    }                                                                       \
    fpu_end(core, rm, extra);                                               \
    *DST = (uint64_t)r;                                                     \
}

#define FPU_TO_UNSIGNED(name, T, get)                                       \
void e64##name(e64core_t core)                                              \
{                                                                           \
    unsigned rm = fpu_begin(core);                                          \
    volatile T a = get(SRC_LAST);                                           \
    uint64_t r;                                                             \
    uint64_t extra = 0;                                                     \
    if(isnan(a))                                                            \
    {                                                                       \
        r = 0;                                                              \
        extra = E64_FPC_NV;                                                 \
    }                                                                       \
    else if(a >= (T)18446744073709551616.0)                                 \
    {                                                                       \
        r = UINT64_MAX;                                                     \
        extra = E64_FPC_NV;                                                 \
    }                                                                       \
    else if(a <= (T)-1.0)                                                   \
    {                                                                       \
        r = 0;                                                              \
        extra = E64_FPC_NV;                                                 \
    }                                                                       \
    else                                                                    \
    {                                                                       \
        r = (uint64_t)a;                                                    \
    }                                                                       \
    fpu_end(core, rm, extra);                                               \
    *DST = r;                                                               \
}

void e64hlt(e64core_t core)
{
    fprintf(stderr, "libemex64aarch64blender: halt instruction is only available on a true emex64 emulator.");
    exit(0);
}

void e64nop(e64core_t core)
{
    /* doing nothing */
}

void e64brk(e64core_t core)
{
    __builtin_trap();
}

void e64mov(e64core_t core)
{
    *(core->op.param[0]) = *(core->op.param[1]);
}

void e64swp(e64core_t core)
{
    uint64_t param_backup = *(core->op.param[0]);
    *(core->op.param[0]) = *(core->op.param[1]);
    *(core->op.param[1]) = param_backup;
}

void e64movz(e64core_t core)
{
    *(core->op.param[0]) = *(core->op.param[1]);
    *(core->op.param[1]) = 0;
}

void e64push(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        __e64push(core, *(core->op.param[i]));
    }
}

void e64pop(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        *(core->op.param[i]) = __e64pop(core);
    }
}

static inline uint64_t __e64_load_unsigned(uintptr_t addr,
                                           size_t n)
{
    /*
     * from the address we need to strip
     * away aarch64 tag's.
     */
    addr &= kTYLDAddressPointerMask;
    
    /* the load it self */
    uint64_t value;
    memcpy(&value, (const void *)addr, n);
    return value;
}

void e64ldb(e64core_t core)
{
    *core->op.param[0] = __e64_load_unsigned(*core->op.param[1], sizeof(uint8_t));
}

void e64ldw(e64core_t core)
{
    *core->op.param[0] = __e64_load_unsigned(*core->op.param[1], sizeof(uint16_t));
}

void e64ldd(e64core_t core)
{
    *core->op.param[0] = __e64_load_unsigned(*core->op.param[1], sizeof(uint32_t));
}

void e64ldq(e64core_t core)
{
    *core->op.param[0] = __e64_load_unsigned(*core->op.param[1], sizeof(uint64_t));
}

static inline void __e64_store_unsigned(uintptr_t addr,
                                        uint64_t value,
                                        size_t n)
{
    /*
     * from the address we need to strip
     * away aarch64 tag's.
     */
    addr &= kTYLDAddressPointerMask;
    
    /* the store it self */
    memcpy((void*)addr, (void*)&value, n);
}

void e64stb(e64core_t core)
{
    __e64_store_unsigned(*core->op.param[0], *core->op.param[1], sizeof(uint8_t));
}

void e64stw(e64core_t core)
{
    __e64_store_unsigned(*core->op.param[0], *core->op.param[1], sizeof(uint16_t));
}

void e64std(e64core_t core)
{
    __e64_store_unsigned(*core->op.param[0], *core->op.param[1], sizeof(uint32_t));
}

void e64stq(e64core_t core)
{
    __e64_store_unsigned(*core->op.param[0], *core->op.param[1], sizeof(uint64_t));
}

void e64clr(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        *(core->op.param[i]) = 0;
    }
}

void e64cmov(e64core_t core)
{
    fprintf(stderr, "libemex64aarch64blender: control register move instruction is only available on a true emex64 emulator.");
    exit(0);
}

void e64cmovb(e64core_t core)
{
    fprintf(stderr, "libemex64aarch64blender: control register move back instruction is only available on a true emex64 emulator.");
    exit(0);
}

void e64cswp(e64core_t core)
{
    fprintf(stderr, "libemex64aarch64blender: control register swap instruction is only available on a true emex64 emulator.");
    exit(0);
}

void e64xchg(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t value = *p[1];
    __asm__ volatile(
        "swpal %x0, %x0, [%x1]"
        : "+&r"(value)
        : "r"(*p[0])
        : "memory"
    );
    *p[1] = value;
}

void e64cas(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t expected = *p[1];
    __asm__ volatile(
        "casal %x0, %x1, [%x2]"
        : "+&r"(expected)
        : "r"(*p[2]), "r"(*p[0])
        : "memory"
    );
    *p[1] = expected;
}

void e64clar(e64core_t core)
{
    for(uint8_t index = kE64RegisterR0; index < kE64RegisterMAX; index++)
    {
        core->registers[index] = 0;
    }
}

void e64rdrnd(e64core_t core)
{
    uint32_t *cursor = (uint32_t*)(core->op.param[0]);
    cursor[0] = arc4random();
    cursor[1] = arc4random();
}

void e64movm(e64core_t core)
{
    uint64_t dst = *(core->op.param[0]);
    uint64_t src = *(core->op.param[1]);
    uint64_t len = *(core->op.param[2]);
    memmove((void*)dst, (void*)src, (size_t)len);
}

void e64setm(e64core_t core)
{
    uint64_t dst = *(core->op.param[0]);
    uint8_t value = *(core->op.param[1]) & 0xFF;
    uint64_t len = *(core->op.param[2]);
    memset((void*)dst, value, (size_t)len);
}

void e64cpym(e64core_t core)
{
    uint64_t dst = *(core->op.param[0]);
    uint64_t src = *(core->op.param[1]);
    uint64_t len = *(core->op.param[2]);
    memcpy((void*)dst, (void*)src, (size_t)len);
}

void e64rdtime(e64core_t core)
{
    __builtin_trap();
}

static inline __attribute__((always_inline))
void emex64_load_signed(e64core_t core,
                        uint64_t size)
{
    const void *address = (const void *)(uintptr_t)(*core->op.param[1]);
    uint64_t value = 0;
    switch(size)
    {
        case 1:
        {
            int8_t v;
            memcpy(&v, address, sizeof(v));
            value = (uint64_t)(int64_t)v;
            break;
        }
        case 2:
        {
            int16_t v;
            memcpy(&v, address, sizeof(v));
            value = (uint64_t)(int64_t)v;
            break;
        }
        case 4:
        {
            int32_t v;
            memcpy(&v, address, sizeof(v));
            value = (uint64_t)(int64_t)v;
            break;
        }
        case 8:
        {
            memcpy(&value, address, sizeof(value));
            break;
        }
        default:
            return;
    }
    *core->op.param[0] = value;
}

void e64ldsb(e64core_t core)
{
    emex64_load_signed(core, sizeof(uint8_t));
}

void e64ldsw(e64core_t core)
{
    emex64_load_signed(core, sizeof(uint16_t));
}

void e64ldsd(e64core_t core)
{
    emex64_load_signed(core, sizeof(uint32_t));
}

void e64ldadd(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t old;
    __asm__ volatile(
        "ldaddal %x1, %x0, [%x2]"
        : "=&r"(old)
        : "r"(*p[2]), "r"(*p[1])
        : "memory"
    );
    *p[0] = old;
}

void e64ldand(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t old;
    __asm__ volatile(
        "ldclral %x1, %x0, [%x2]"
        : "=&r"(old)
        : "r"(~*p[2]), "r"(*p[1])
        : "memory"
    );
    *p[0] = old;
}

void e64ldor(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t old;
    __asm__ volatile(
        "ldsetal %x1, %x0, [%x2]"
        : "=&r"(old)
        : "r"(*p[2]), "r"(*p[1])
        : "memory"
    );
    *p[0] = old;
}

void e64ldxor(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t old;
    __asm__ volatile(
        "ldeoral %x1, %x0, [%x2]"
        : "=&r"(old)
        : "r"(*p[2]), "r"(*p[1])
        : "memory"
    );
    *p[0] = old;
}

void e64ldswpadd(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint64_t value = *p[1];
    __asm__ volatile(
        "ldaddal %x0, %x0, [%x1]"
        : "+&r"(value)
        : "r"(*p[0])
        : "memory"
    );
    *p[1] = value;
}

void e64ldaddd(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint32_t old;

    __asm__ volatile(
        "ldaddal %w1, %w0, [%x2]"
        : "=&r"(old)
        : "r"((uint32_t)*p[2]), "r"(*p[1])
        : "memory"
    );

    *p[0] = old;
}

void e64ldandd(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint32_t old;

    __asm__ volatile(
        "ldclral %w1, %w0, [%x2]"
        : "=&r"(old)
        : "r"(~(uint32_t)*p[2]), "r"(*p[1])
        : "memory"
    );

    *p[0] = old;
}

void e64ldord(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint32_t old;

    __asm__ volatile(
        "ldsetal %w1, %w0, [%x2]"
        : "=&r"(old)
        : "r"((uint32_t)*p[2]), "r"(*p[1])
        : "memory"
    );

    *p[0] = old;
}

void e64ldxord(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint32_t old;

    __asm__ volatile(
        "ldeoral %w1, %w0, [%x2]"
        : "=&r"(old)
        : "r"((uint32_t)*p[2]), "r"(*p[1])
        : "memory"
    );

    *p[0] = old;
}

void e64ldswpaddd(e64core_t core)
{
    uint64_t **p = core->op.param;
    uint32_t value = (uint32_t)*p[1];
    __asm__ volatile(
        "ldaddal %w0, %w0, [%x1]"
        : "+&r"(value)
        : "r"(*p[0])
        : "memory"
    );
    *p[1] = value;
}

void e64add(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(+);
}

void e64sub(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(-);
}

void e64mul(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(*);
}

void e64div(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP_ZERO_BAD(/);
}

void e64idiv(e64core_t core)
{
    DEFINE_EMEX64_SIGNED_ARITHMETIC_OP_ZERO_BAD(/);
}

void e64mod(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP_ZERO_BAD(%);
}

void e64not(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        *(core->op.param[i]) = ~*(core->op.param[i]);
    }
}

void e64neg(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        *(core->op.param[i]) = -*(core->op.param[i]);
    }
}

void e64and(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(&);
}

void e64or(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(|);
}

void e64xor(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(^);
}

void e64shr(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(>>);
}

void e64shl(e64core_t core)
{
    DEFINE_EMEX64_ARITHMETIC_OP(<<);
}

void e64sar(e64core_t core)
{
    DEFINE_EMEX64_SIGNED_ARITHMETIC_OP(>>);
}

void e64ror(e64core_t core)
{
    uint64_t v = *core->op.param[0];
    uint64_t n = (core->op.param_count == 2) ? (*core->op.param[1] & 63) : 1;
    *core->op.param[0] = (v >> n) | (v << (64 - n));
}

void e64rol(e64core_t core)
{
    int64_t v = *core->op.param[0];
    uint64_t n = (core->op.param_count == 2) ? (*core->op.param[1] & 63) : 1;
    *core->op.param[0] = (v << n) | (v >> (64 - n));
}

#if defined(__x86_64__)
__attribute__((target("bmi2")))
#endif /* defined(__x86_64__) */
void e64pdep(e64core_t core)
{
    uint64_t *dest = core->op.param[0];
    uint64_t src = *core->op.param[core->op.param_count - 2];
    uint64_t mask = *core->op.param[core->op.param_count - 1];
    
#if defined(__x86_64__)
    if(__builtin_cpu_supports("bmi2"))
    {
        *dest = _pdep_u64(src, mask);
    }
    else
    {
#endif /* defined(__x86_64__) */
        uint64_t result = 0;
        uint64_t bit = 1;
        
        while(mask)
        {
            uint64_t lowest = mask & -mask;
            
            if(src & bit)
            {
                result |= lowest;
            }
            
            mask ^= lowest;
            bit <<= 1;
        }
        
        *dest = result;
#if defined(__x86_64__)
    }
#endif /* defined(__x86_64__) */
}

#if defined(__x86_64__)
__attribute__((target("bmi2")))
#endif /* defined(__x86_64__) */
void e64pext(e64core_t core)
{
    uint64_t *dest = core->op.param[0];
    uint64_t src = *core->op.param[core->op.param_count - 2];
    uint64_t mask = *core->op.param[core->op.param_count - 1];
    
#if defined(__x86_64__)
    if(__builtin_cpu_supports("bmi2"))
    {
        *dest = _pext_u64(src, mask);
    }
    else
    {
#endif /* defined(__x86_64__) */
        uint64_t result = 0;
        uint64_t bit = 1;
        
        while(mask)
        {
            uint64_t lowest = mask & -mask;
            
            if(src & lowest)
            {
                result |= bit;
            }
            
            mask ^= lowest;
            bit <<= 1;
        }
        
        *dest = result;
#if defined(__x86_64__)
    }
#endif /* defined(__x86_64__) */
}

void e64bswapw(e64core_t core)
{
    *core->op.param[0] = __builtin_bswap16((uint16_t)*core->op.param[0]);
}

void e64bswapd(e64core_t core)
{
    *core->op.param[0] = __builtin_bswap32((uint32_t)*core->op.param[0]);
}

void e64bswapq(e64core_t core)
{
    *core->op.param[0] = __builtin_bswap64((uint64_t)*core->op.param[0]);
}

void e64sext(e64core_t core)
{
    uint64_t v = *core->op.param[core->op.param_count - 2];
    uint64_t n = *core->op.param[core->op.param_count - 1] & 63;
    if(n != 0)
    {
        v = (uint64_t)((int64_t)(v << (64 - n)) >> (64 - n));
    }
    *core->op.param[0] = v;
}

void e64clz(e64core_t core)
{
    uint64_t v = *core->op.param[core->op.param_count - 1];
    *core->op.param[0] = v ? (uint64_t)__builtin_clzll(v) : 64;
}

void e64ctz(e64core_t core)
{
    uint64_t v = *core->op.param[core->op.param_count - 1];
    *core->op.param[0] = v ? (uint64_t)__builtin_ctzll(v) : 64;
}

void e64popcnt(e64core_t core)
{
    *core->op.param[0] = (uint64_t)__builtin_popcountll(*core->op.param[core->op.param_count - 1]);
}

void e64mulh(e64core_t core)
{
    __int128 p = (__int128)(int64_t)*core->op.param[core->op.param_count - 2] * (__int128)(int64_t)*core->op.param[core->op.param_count - 1];
    *core->op.param[0] = (uint64_t)(p >> 64);
}

void e64umulh(e64core_t core)
{
    unsigned __int128 p = (unsigned __int128)*core->op.param[core->op.param_count - 2] * (unsigned __int128)*core->op.param[core->op.param_count - 1];
    *core->op.param[0] = (uint64_t)(p >> 64);
}

void e64adc(e64core_t core)
{
    uint64_t a = *core->op.param[core->op.param_count - 2];
    uint64_t b = *core->op.param[core->op.param_count - 1];
    uint64_t cf = core->registers[kE64RegisterCF];
    uint64_t sum;
    bool carry = __builtin_add_overflow(a, b, &sum);
    carry |= __builtin_add_overflow(sum, (cf & kE64CompareFlagC) ? 1 : 0, &sum);
    core->registers[kE64RegisterCF] = (cf & ~(uint64_t)kE64CompareFlagC) | (carry ? kE64CompareFlagC : 0);
    *core->op.param[0] = sum;
}

void e64sbb(e64core_t core)
{
    uint64_t a = *core->op.param[core->op.param_count - 2];
    uint64_t b = *core->op.param[core->op.param_count - 1];
    uint64_t cf = core->registers[kE64RegisterCF];
    uint64_t diff;
    bool borrow = __builtin_sub_overflow(a, b, &diff);
    borrow |= __builtin_sub_overflow(diff, (cf & kE64CompareFlagC) ? 1 : 0, &diff);
    core->registers[kE64RegisterCF] = (cf & ~(uint64_t)kE64CompareFlagC) | (borrow ? kE64CompareFlagC : 0);
    *core->op.param[0] = diff;
}

void e64inc(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        (*core->op.param[i])++;
    }
}

void e64dec(e64core_t core)
{
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        (*core->op.param[i])--;
    }
}

void e64addd(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_ZEXT(EMEX64_DW_A + EMEX64_DW_B);
}

void e64iaddd(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_SEXT(EMEX64_DW_A + EMEX64_DW_B);
}

void e64subd(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_ZEXT(EMEX64_DW_A - EMEX64_DW_B);
}

void e64isubd(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_SEXT(EMEX64_DW_A - EMEX64_DW_B);
}

void e64muld(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_ZEXT(EMEX64_DW_A * EMEX64_DW_B);
}

void e64imuld(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_SEXT(EMEX64_DW_A * EMEX64_DW_B);
}

void e64shld(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_ZEXT((uint64_t)EMEX64_DW_A << (*(core->op.param[core->op.param_count - 1]) & 63));
}

void e64ishld(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_SEXT((uint64_t)EMEX64_DW_A << (*(core->op.param[core->op.param_count - 1]) & 63));
}

void e64shrd(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_ZEXT((uint64_t)EMEX64_DW_A >> (*(core->op.param[core->op.param_count - 1]) & 63));
}

void e64sard(e64core_t core)
{
    *(core->op.param[0]) = EMEX64_DW_SEXT((int64_t)(int32_t)EMEX64_DW_A >> (*(core->op.param[core->op.param_count - 1]) & 63));
}

void e64divd(e64core_t core)
{
    uint32_t a = EMEX64_DW_A;
    uint32_t b = EMEX64_DW_B;
    if(b == 0)
    {
        __builtin_trap();
    }
    *(core->op.param[0]) = EMEX64_DW_ZEXT(a / b);
}

void e64idivd(e64core_t core)
{
    int64_t a = (int32_t)EMEX64_DW_A;
    int64_t b = (int32_t)EMEX64_DW_B;
    if(b == 0)
    {
        __builtin_trap();
    }
    *(core->op.param[0]) = EMEX64_DW_SEXT(a / b);
}

void e64modd(e64core_t core)
{
    uint32_t a = EMEX64_DW_A;
    uint32_t b = EMEX64_DW_B;
    if(b == 0)
    {
        __builtin_trap();
    }
    *(core->op.param[0]) = EMEX64_DW_ZEXT(a % b);
}

static inline uint64_t emex64_branch_pc(uint64_t pc,
                                        uint64_t v,
                                        E64ParameterCoding coding)
{
    switch(coding)
    {
        case kE64ParameterCodingImm4:
            return pc + ((int8_t)(v << 4) >> 4);
            break;
        case kE64ParameterCodingImm8:
            return pc + (int8_t)v;
            break;
        case kE64ParameterCodingImm16:
            return pc + (int16_t)v;
            break;
        case kE64ParameterCodingImm32:
            return pc + (int32_t)v;
            break;
        default:
            return v;
            break;
    }
}

void e64b(e64core_t core)
{
    core->op.instruction_size = 0;
    core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[0]), core->op.param_coding[0]);
}

void e64cmp(e64core_t core)
{
    int64_t a = (int64_t)*(core->op.param[0]);
    int64_t b = (int64_t)*(core->op.param[1]);
    core->registers[kE64RegisterCF] = (a == b) * kE64CompareFlagZ | (a <  b) * kE64CompareFlagL | (a >  b) * kE64CompareFlagG;
}

void e64be(e64core_t core)
{
    if(core->registers[kE64RegisterCF] & kE64CompareFlagZ)
    {
        e64b(core);
    }
}

void e64bne(e64core_t core)
{
    if(!(core->registers[kE64RegisterCF] & kE64CompareFlagZ))
    {
        e64b(core);
    }
}

void e64blt(e64core_t core)
{
    if(core->registers[kE64RegisterCF] & kE64CompareFlagL)
    {
        e64b(core);
    }
}

void e64bgt(e64core_t core)
{
    if(core->registers[kE64RegisterCF] & kE64CompareFlagG)
    {
        e64b(core);
    }
}

void e64ble(e64core_t core)
{
    if(core->registers[kE64RegisterCF] & (kE64CompareFlagL | kE64CompareFlagZ))
    {
        e64b(core);
    }
}

void e64bge(e64core_t core)
{
    if(core->registers[kE64RegisterCF] & (kE64CompareFlagG | kE64CompareFlagZ))
    {
        e64b(core);
    }
}

void e64bz(e64core_t core)
{
    if(*(core->op.param[0]) == 0)
    {
        core->op.instruction_size = 0;
        core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[1]), core->op.param_coding[1]);
    }
}

void e64bnz(e64core_t core)
{
    if(*(core->op.param[0]) != 0)
    {
        core->op.instruction_size = 0;
        core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[1]), core->op.param_coding[1]);
    }
}

void e64blw(e64core_t core)
{
    uint64_t param_imm[32] = {};
    for(uint8_t i = 0; i < core->op.param_count; i++)
    {
        param_imm[i] = *(core->op.param[i]);
    }
    
    __e64push(core, core->registers[kE64RegisterPC] + core->op.instruction_size);
    __e64push(core, core->registers[kE64RegisterFP]);
    __e64push(core, core->registers[kE64RegisterCF]);
    __e64push(core, core->registers[kE64RegisterFPC]);
    __e64push(core, core->registers[kE64RegisterR0]);
    __e64push(core, core->registers[kE64RegisterR1]);
    __e64push(core, core->registers[kE64RegisterR2]);
    __e64push(core, core->registers[kE64RegisterR3]);
    __e64push(core, core->registers[kE64RegisterR4]);
    __e64push(core, core->registers[kE64RegisterR5]);
    __e64push(core, core->registers[kE64RegisterR6]);
    __e64push(core, core->registers[kE64RegisterR7]);
    __e64push(core, core->registers[kE64RegisterR8]);
    __e64push(core, core->registers[kE64RegisterR9]);
    
    for(uint8_t i = 1; i < core->op.param_count && i <= (kE64RegisterR9 - kE64RegisterR0 + 1); i++)
    {
        core->registers[(kE64RegisterR0 - 1) + i] = param_imm[i];
    }
    
    core->registers[kE64RegisterFP] = core->registers[kE64RegisterSP];
    
    core->op.instruction_size = 0;
    core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], param_imm[0], core->op.param_coding[0]);
}

void e64wret(e64core_t core)
{
    core->registers[kE64RegisterSP] = core->registers[kE64RegisterFP];
    
    core->registers[kE64RegisterR9] = __e64pop(core);
    core->registers[kE64RegisterR8] = __e64pop(core);
    core->registers[kE64RegisterR7] = __e64pop(core);
    core->registers[kE64RegisterR6] = __e64pop(core);
    core->registers[kE64RegisterR5] = __e64pop(core);
    core->registers[kE64RegisterR4] = __e64pop(core);
    core->registers[kE64RegisterR3] = __e64pop(core);
    core->registers[kE64RegisterR2] = __e64pop(core);
    core->registers[kE64RegisterR1] = __e64pop(core);
    core->registers[kE64RegisterR0] = __e64pop(core);
    core->registers[kE64RegisterFPC] = __e64pop(core);
    core->registers[kE64RegisterCF] = __e64pop(core);
    core->registers[kE64RegisterFP] = __e64pop(core);
    core->registers[kE64RegisterPC] = __e64pop(core);
    core->op.instruction_size = 0;
}

void e64iret(e64core_t core)
{
    /* part of bare metal side */
    __builtin_trap();
}

void e64bl(e64core_t core)
{
    __e64push(core, core->registers[kE64RegisterPC] + core->op.instruction_size);
    __e64push(core, core->registers[kE64RegisterFP]);
    core->registers[kE64RegisterFP] = core->registers[kE64RegisterSP];
    core->op.instruction_size = 0;
    core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[0]), core->op.param_coding[0]);
}

void e64ret(e64core_t core)
{
    core->registers[kE64RegisterSP] = core->registers[kE64RegisterFP];
    core->registers[kE64RegisterFP] = __e64pop(core);
    core->registers[kE64RegisterPC] = __e64pop(core);
    core->op.instruction_size = 0;
}

void e64bla(e64core_t core)
{
    uint64_t arg[EMEX64_CALL_ARGS];
    uint8_t count = core->op.param_count - 1;
    for(uint8_t i = 0; i < count; i++)
    {
        arg[i] = *(core->op.param[i + 1]);
    }
    
    e64bl(core);
    
    for(uint8_t i = 0; i < count; i++)
    {
        core->registers[kE64RegisterR0 + i] = arg[i];
    }
}

void e64bbz(e64core_t core)
{
    if((*(core->op.param[0]) & *(core->op.param[1])) == 0)
    {
        core->op.instruction_size = 0;
        core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[2]), core->op.param_coding[2]);
    }
}

void e64bbnz(e64core_t core)
{
    if((*(core->op.param[0]) & *(core->op.param[1])) != 0)
    {
        core->op.instruction_size = 0;
        core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[2]), core->op.param_coding[2]);
    }
}

void e64cblt(e64core_t core)
{
    if((int64_t)*(core->op.param[0]) < (int64_t)*(core->op.param[1]))
    {
        core->op.instruction_size = 0;
        core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[2]), core->op.param_coding[2]);
    }
}

static inline void __emex64_branch_if(e64core_t core,
                                      bool taken)
{
    if(taken)
    {
        core->op.instruction_size = 0;
        core->registers[kE64RegisterPC] = emex64_branch_pc(core->registers[kE64RegisterPC], *(core->op.param[2]), core->op.param_coding[2]);
    }
}

void e64cbeq(e64core_t core)
{
    __emex64_branch_if(core, *(core->op.param[0]) == *(core->op.param[1]));
}

void e64cbne(e64core_t core)
{
    __emex64_branch_if(core, *(core->op.param[0]) != *(core->op.param[1]));
}

void e64cbge(e64core_t core)
{
    __emex64_branch_if(core, (int64_t)*(core->op.param[0]) >= (int64_t)*(core->op.param[1]));
}

void e64cbltu(e64core_t core)
{
    __emex64_branch_if(core, *(core->op.param[0]) < *(core->op.param[1]));
}

void e64cbgeu(e64core_t core)
{
    __emex64_branch_if(core, *(core->op.param[0]) >= *(core->op.param[1]));
}

void e64wfe(e64core_t core)
{
    /* there is no wfe anymore */
    __builtin_trap();
}

void e64sev(e64core_t core)
{
    /* there is no emulated multicore */
    __builtin_trap();
}

void e64pause(e64core_t core)
{
    __asm__ volatile("yield");
}

void e64tlbi(e64core_t core)
{
    /* there is no emulated MMU */
    fprintf(stderr, "libemex64aarch64blender: MMU instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64pacia(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64autia(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64pacda(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64autda(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64xpac(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64pacret(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64reta(e64core_t core)
{
    /* there is no emulated PAC */
    fprintf(stderr, "libemex64aarch64blender: PAC instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64svc(e64core_t core)
{
    /* there is no emulated kernel land */
    fprintf(stderr, "libemex64aarch64blender: interrupt instructions are only available on a true emex64 emulator.");
    exit(0);
}

void e64eret(e64core_t core)
{
    /* there is no emulated kernel land */
    fprintf(stderr, "libemex64aarch64blender: interrupt instructions are only available on a true emex64 emulator.");
    exit(0);
}

static const int kHostRounding[4] = {
    FE_TONEAREST,
    FE_TOWARDZERO,
    FE_DOWNWARD,
    FE_UPWARD
};

static inline unsigned fpu_begin(e64core_t core)
{
    unsigned rm = (unsigned)(core->registers[kE64RegisterFPC] & E64_FPC_RM_MASK);
    if(rm != E64_FPC_RM_NEAREST)
    {
        fesetround(kHostRounding[rm]);
    }
    feclearexcept(FE_ALL_EXCEPT);
    return rm;
}

static inline void fpu_end(e64core_t core,
                           unsigned rm,
                           uint64_t extra)
{
    int ex = fetestexcept(FE_ALL_EXCEPT);
    if(rm != E64_FPC_RM_NEAREST)
    {
        fesetround(FE_TONEAREST);
    }
    uint64_t flags = extra;
    if(ex & FE_INVALID) flags |= E64_FPC_NV;
    if(ex & FE_DIVBYZERO) flags |= E64_FPC_DZ;
    if(ex & FE_OVERFLOW) flags |= E64_FPC_OF;
    if(ex & FE_UNDERFLOW) flags |= E64_FPC_UF;
    if(ex & FE_INEXACT) flags |= E64_FPC_NX;
    core->registers[kE64RegisterFPC] |= flags;
}

static inline double get_d(const uint64_t *p)
{
    union {
        uint64_t u;
        double d;
    } x = { .u = *p };
    return x.d;
}

static inline float get_s(const uint64_t *p)
{
    union {
        uint32_t u;
        float f;
    } x = { .u = (uint32_t)*p };
    return x.f;
}

static inline void put_d(uint64_t *p,
                         double d)
{
    union {
        uint64_t u;
        double d;
    } x = { .d = d };
    *p = x.u;
}

static inline void put_s(uint64_t *p,
                         float f)
{
    union {
        uint32_t u;
        float f;
    } x = { .f = f };
    *p = x.u;
}

FPU_BINARY(fadd, double, get_d, put_d, a + b)
FPU_BINARY(fsub, double, get_d, put_d, a - b)
FPU_BINARY(fmul, double, get_d, put_d, a * b)
FPU_BINARY(fdiv, double, get_d, put_d, a / b)
FPU_BINARY(fmin, double, get_d, put_d, fmin(a, b))
FPU_BINARY(fmax, double, get_d, put_d, fmax(a, b))
FPU_BINARY(fadds, float, get_s, put_s, a + b)
FPU_BINARY(fsubs, float, get_s, put_s, a - b)
FPU_BINARY(fmuls, float, get_s, put_s, a * b)
FPU_BINARY(fdivs, float, get_s, put_s, a / b)
FPU_BINARY(fmins, float, get_s, put_s, fminf(a, b))
FPU_BINARY(fmaxs, float, get_s, put_s, fmaxf(a, b))


void e64fsqrt(e64core_t core)
{
    unsigned rm = fpu_begin(core);
    volatile double a = get_d(SRC_LAST);
    volatile double r = sqrt(a);
    fpu_end(core, rm, 0);
    put_d(DST, r);
}

void e64fmadd(e64core_t core)
{
    unsigned rm = fpu_begin(core);
    volatile double a = get_d(core->op.param[1]);
    volatile double b = get_d(core->op.param[2]);
    volatile double c = get_d(core->op.param[3]);
    volatile double r = fma(a, b, c);
    fpu_end(core, rm, 0);
    put_d(DST, r);
}

void e64fneg(e64core_t core)
{
    *DST = *SRC_LAST ^ (1ULL << 63);
}

void e64fabs(e64core_t core)
{
    *DST = *SRC_LAST & ~(1ULL << 63);
}

void e64fsqrts(e64core_t core)
{
    unsigned rm = fpu_begin(core);
    volatile float a = get_s(SRC_LAST);
    volatile float r = sqrtf(a);
    fpu_end(core, rm, 0);
    put_s(DST, r);
}

void e64fmadds(e64core_t core)
{
    unsigned rm = fpu_begin(core);
    volatile float a = get_s(core->op.param[1]);
    volatile float b = get_s(core->op.param[2]);
    volatile float c = get_s(core->op.param[3]);
    volatile float r = fmaf(a, b, c);
    fpu_end(core, rm, 0);
    put_s(DST, r);
}

void e64fnegs(e64core_t core)
{
    *DST = (uint32_t)(*SRC_LAST ^ (1ULL << 31));
}

void e64fabbs(e64core_t core)
{
    *DST = (uint32_t)(*SRC_LAST & ~(1ULL << 31));
}

FPU_COMPARE(fcmp, double, get_d)
FPU_COMPARE(fcmps, float, get_s)

void e64fcvtds(e64core_t core)
{
    unsigned rm = fpu_begin(core);
    volatile float a = get_s(SRC_LAST);
    volatile double r = (double)a;
    fpu_end(core, rm, 0);
    put_d(DST, r);
}

void e64fcvtsd(e64core_t core)
{
    unsigned rm = fpu_begin(core);
    volatile double a = get_d(SRC_LAST);
    volatile float r = (float)a;
    fpu_end(core, rm, 0);
    put_s(DST, r);
}

FPU_FROM_INT(fcvtdi, int64_t, double, put_d)
FPU_FROM_INT(fcvtdu, uint64_t, double, put_d)
FPU_FROM_INT(fcvtsi, int64_t, float, put_s)
FPU_FROM_INT(fcvtsu, uint64_t, float, put_s)

FPU_TO_SIGNED(fcvtid, double, get_d)
FPU_TO_UNSIGNED(fcvtud, double, get_d)
FPU_TO_SIGNED(fcvtis, float, get_s)
FPU_TO_UNSIGNED(fcvtus, float, get_s)

static const uint64_t round_constants[24] = {
    0x0000000000000001ULL,
    0x0000000000008082ULL,
    0x800000000000808AULL,
    0x8000000080008000ULL,
    0x000000000000808BULL,
    0x0000000080000001ULL,
    0x8000000080008081ULL,
    0x8000000000008009ULL,
    0x000000000000008AULL,
    0x0000000000000088ULL,
    0x0000000080008009ULL,
    0x000000008000000AULL,
    0x000000008000808BULL,
    0x800000000000008BULL,
    0x8000000000008089ULL,
    0x8000000000008003ULL,
    0x8000000000008002ULL,
    0x8000000000000080ULL,
    0x000000000000800AULL,
    0x800000008000000AULL,
    0x8000000080008081ULL,
    0x8000000000008080ULL,
    0x0000000080000001ULL,
    0x8000000080008008ULL
};

static inline uint64_t rol(uint64_t v,
                           unsigned n)
{
#if __has_builtin(__builtin_rotateleft64)
    return __builtin_rotateleft64(v, n);
#else
    return (v << (n & 63)) | (v >> (-n & 63));
#endif /* __has_builtin(__builtin_rotateleft64) */
}

static inline void keccakf1600(uint64_t a[25])
{
    uint64_t b[25];
    uint64_t c0, c1, c2, c3, c4;
    uint64_t d0, d1, d2, d3, d4;

    for(unsigned round = 0; round < 24; round++)
    {
        /* Theta */
        c0 = a[0] ^ a[5] ^ a[10] ^ a[15] ^ a[20];
        c1 = a[1] ^ a[6] ^ a[11] ^ a[16] ^ a[21];
        c2 = a[2] ^ a[7] ^ a[12] ^ a[17] ^ a[22];
        c3 = a[3] ^ a[8] ^ a[13] ^ a[18] ^ a[23];
        c4 = a[4] ^ a[9] ^ a[14] ^ a[19] ^ a[24];

        d0 = c4 ^ rol(c1, 1);
        d1 = c0 ^ rol(c2, 1);
        d2 = c1 ^ rol(c3, 1);
        d3 = c2 ^ rol(c4, 1);
        d4 = c3 ^ rol(c0, 1);

        /* Combined Theta, Rho and Pi */
        b[0] = a[0] ^ d0;
        b[10] = rol(a[1] ^ d1, 1);
        b[20] = rol(a[2] ^ d2, 62);
        b[5] = rol(a[3] ^ d3, 28);
        b[15] = rol(a[4] ^ d4, 27);

        b[16] = rol(a[5] ^ d0, 36);
        b[1] = rol(a[6] ^ d1, 44);
        b[11] = rol(a[7] ^ d2, 6);
        b[21] = rol(a[8] ^ d3, 55);
        b[6] = rol(a[9] ^ d4, 20);

        b[7] = rol(a[10] ^ d0, 3);
        b[17] = rol(a[11] ^ d1, 10);
        b[2] = rol(a[12] ^ d2, 43);
        b[12] = rol(a[13] ^ d3, 25);
        b[22] = rol(a[14] ^ d4, 39);

        b[23] = rol(a[15] ^ d0, 41);
        b[8] = rol(a[16] ^ d1, 45);
        b[18] = rol(a[17] ^ d2, 15);
        b[3] = rol(a[18] ^ d3, 21);
        b[13] = rol(a[19] ^ d4, 8);

        b[14] = rol(a[20] ^ d0, 18);
        b[24] = rol(a[21] ^ d1, 2);
        b[9] = rol(a[22] ^ d2, 61);
        b[19] = rol(a[23] ^ d3, 56);
        b[4] = rol(a[24] ^ d4, 14);

        /* Chi */
        for(unsigned i = 0; i < 25; i += 5)
        {
            a[i + 0] = b[i + 0] ^ (~b[i + 1] & b[i + 2]);
            a[i + 1] = b[i + 1] ^ (~b[i + 2] & b[i + 3]);
            a[i + 2] = b[i + 2] ^ (~b[i + 3] & b[i + 4]);
            a[i + 3] = b[i + 3] ^ (~b[i + 4] & b[i + 0]);
            a[i + 4] = b[i + 4] ^ (~b[i + 0] & b[i + 1]);
        }

        /* Iota */
        a[0] ^= round_constants[round];
    }
}

void e64keccakf1600(e64core_t core)
{
    uint64_t *state = (uint64_t*)*(core->op.param[0]);
    
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    for(unsigned i = 0; i < 25; i++)
    {
        state[i] = __builtin_bswap64(state[i]);
    }
#endif /* defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__) */
    
    keccakf1600(state);
    
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    for(unsigned i = 0; i < 25; i++)
    {
        state[i] = __builtin_bswap64(state[i]);
    }
#endif /* defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__) */
}

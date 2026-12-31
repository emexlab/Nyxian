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

#include "core.h"

#define EMEX64_CALL_ARGS        6

#define E64_NATIVE_MASK         UINT64_C(0xFFFF000000000000)
#define E64_NATIVE_ARM64        UINT64_C(0xAA64000000000000)
#define E64_ADDRESS_MASK        UINT64_C(0x0000FFFFFFFFFFFF)

/* helper */
static inline void __e64push(e64core_t core,
                             uint64_t value)
{
    *(uint64_t*)(core->registers[kE64RegisterSP]) = value;
    core->registers[kE64RegisterSP] -= 8;
}

static inline uint64_t __e64pop(e64core_t core)
{
    core->registers[kE64RegisterSP] += 8;
    return *(uint64_t*)(core->registers[kE64RegisterSP]);
}

/* core */
void e64hlt(e64core_t core);
void e64nop(e64core_t core);
void e64brk(e64core_t core);

/* data */
void e64mov(e64core_t core);
void e64swp(e64core_t core);
void e64movz(e64core_t core);
void e64push(e64core_t core);
void e64pop(e64core_t core);
void e64ldb(e64core_t core);
void e64ldw(e64core_t core);
void e64ldd(e64core_t core);
void e64ldq(e64core_t core);
void e64stb(e64core_t core);
void e64stw(e64core_t core);
void e64std(e64core_t core);
void e64stq(e64core_t core);
void e64clr(e64core_t core);
void e64cmov(e64core_t core);
void e64cmovb(e64core_t core);
void e64cswp(e64core_t core);
void e64xchg(e64core_t core);
void e64cas(e64core_t core);
void e64clar(e64core_t core);
void e64rdrnd(e64core_t core);
void e64movm(e64core_t core);
void e64cpym(e64core_t core);
void e64setm(e64core_t core);
void e64rdtime(e64core_t core);
void e64ldsb(e64core_t core);
void e64ldsw(e64core_t core);
void e64ldsd(e64core_t core);
void e64ldadd(e64core_t core);
void e64ldand(e64core_t core);
void e64ldor(e64core_t core);
void e64ldxor(e64core_t core);
void e64ldswpadd(e64core_t core);
void e64ldaddd(e64core_t core);
void e64ldandd(e64core_t core);
void e64ldord(e64core_t core);
void e64ldxord(e64core_t core);
void e64ldswpaddd(e64core_t core);

/* arithmetic logic unit */
void e64add(e64core_t core);
void e64sub(e64core_t core);
void e64mul(e64core_t core);
void e64div(e64core_t core);
void e64idiv(e64core_t core);
void e64mod(e64core_t core);
void e64not(e64core_t core);
void e64neg(e64core_t core);
void e64and(e64core_t core);
void e64or(e64core_t core);
void e64xor(e64core_t core);
void e64shr(e64core_t core);
void e64shl(e64core_t core);
void e64sar(e64core_t core);
void e64ror(e64core_t core);
void e64rol(e64core_t core);
void e64pdep(e64core_t core);
void e64pext(e64core_t core);
void e64bswapw(e64core_t core);
void e64bswapd(e64core_t core);
void e64bswapq(e64core_t core);
void e64sext(e64core_t core);
void e64clz(e64core_t core);
void e64ctz(e64core_t core);
void e64popcnt(e64core_t core);
void e64mulh(e64core_t core);
void e64umulh(e64core_t core);
void e64adc(e64core_t core);
void e64sbb(e64core_t core);
void e64inc(e64core_t core);
void e64dec(e64core_t core);
void e64addd(e64core_t core);
void e64iaddd(e64core_t core);
void e64subd(e64core_t core);
void e64isubd(e64core_t core);
void e64muld(e64core_t core);
void e64imuld(e64core_t core);
void e64shld(e64core_t core);
void e64ishld(e64core_t core);
void e64shrd(e64core_t core);
void e64sard(e64core_t core);
void e64divd(e64core_t core);
void e64idivd(e64core_t core);
void e64modd(e64core_t core);

/* control flow */
void e64b(e64core_t core);
void e64cmp(e64core_t core);
void e64be(e64core_t core);
void e64bne(e64core_t core);
void e64blt(e64core_t core);
void e64bgt(e64core_t core);
void e64ble(e64core_t core);
void e64bge(e64core_t core);
void e64bz(e64core_t core);
void e64bnz(e64core_t core);
void e64blw(e64core_t core);
void e64wret(e64core_t core);
void e64iret(e64core_t core);
void e64bl(e64core_t core);
void e64ret(e64core_t core);
void e64bla(e64core_t core);
void e64bbz(e64core_t core);
void e64bbnz(e64core_t core);
void e64cblt(e64core_t core);
void e64cbeq(e64core_t core);
void e64cbne(e64core_t core);
void e64cbge(e64core_t core);
void e64cbltu(e64core_t core);
void e64cbgeu(e64core_t core);
void e64wfe(e64core_t core);
void e64sev(e64core_t core);
void e64pause(e64core_t core);
void e64tlbi(e64core_t core);
void e64pacia(e64core_t core);
void e64autia(e64core_t core);
void e64pacda(e64core_t core);
void e64autda(e64core_t core);
void e64xpac(e64core_t core);
void e64pacret(e64core_t core);
void e64reta(e64core_t core);
void e64svc(e64core_t core);
void e64eret(e64core_t core);

/* floating point unit */
void e64fadd(e64core_t core);
void e64fsub(e64core_t core);
void e64fmul(e64core_t core);
void e64fdiv(e64core_t core);
void e64fmin(e64core_t core);
void e64fmax(e64core_t core);
void e64fsqrt(e64core_t core);
void e64fmadd(e64core_t core);
void e64fneg(e64core_t core);
void e64fabs(e64core_t core);
void e64fcmp(e64core_t core);
void e64fadds(e64core_t core);
void e64fsubs(e64core_t core);
void e64fmuls(e64core_t core);
void e64fdivs(e64core_t core);
void e64fmins(e64core_t core);
void e64fmaxs(e64core_t core);
void e64fsqrts(e64core_t core);
void e64fmadds(e64core_t core);
void e64fnegs(e64core_t core);
void e64fabbs(e64core_t core);
void e64fcmps(e64core_t core);
void e64fcvtds(e64core_t core);
void e64fcvtsd(e64core_t core);
void e64fcvtdi(e64core_t core);
void e64fcvtdu(e64core_t core);
void e64fcvtid(e64core_t core);
void e64fcvtud(e64core_t core);
void e64fcvtsi(e64core_t core);
void e64fcvtsu(e64core_t core);
void e64fcvtis(e64core_t core);
void e64fcvtus(e64core_t core);

/* crypto */
void e64keccakf1600(e64core_t core);

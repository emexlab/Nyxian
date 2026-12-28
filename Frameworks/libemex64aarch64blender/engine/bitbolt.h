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
#include <string.h>

typedef struct {
    const uint8_t *buf;
    uint32_t pos;
    uint32_t have;
    uint64_t win;
} bitbolt_t;

static inline __attribute__((always_inline)) uint64_t bb_load64(const uint8_t *p)
{
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    uint64_t v;
    memcpy(&v, p, 8);
    return v;
#else
    return  (uint64_t)p[0] | ((uint64_t)p[1] <<  8) | ((uint64_t)p[2] << 16) | ((uint64_t)p[3] << 24) | ((uint64_t)p[4] << 32) | ((uint64_t)p[5] << 40) | ((uint64_t)p[6] << 48) | ((uint64_t)p[7] << 56);
#endif /* defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ */
}

static inline __attribute__((always_inline)) uint64_t bb_mask(unsigned n)
{
    return n >= 64 ? ~0ULL : ((1ULL << n) - 1ULL);
}

static inline __attribute__((always_inline)) uint64_t bb_read(bitbolt_t *bb,
                                                              unsigned n)
{
    if(__builtin_expect(n > bb->have, 0))
    {
        const uint8_t *p = bb->buf + (bb->pos >> 3);
        unsigned shift = bb->pos & 7;
        uint64_t lo = bb_load64(p);
        
        if(__builtin_expect(n > 64 - shift, 0))
        {
            uint64_t v = ((lo >> shift) | ((uint64_t)p[8] << (64 - shift))) & bb_mask(n);
            bb->pos += n;
            bb->have = 0;
            return v;
        }
        
        bb->win = lo >> shift;
        bb->have = 64 - shift;
    }
    
    uint64_t v = bb->win & bb_mask(n);
    bb->win = n >= 64 ? 0 : (bb->win >> n);
    bb->have -= n;
    bb->pos += n;
    return v;
}

static inline __attribute__((always_inline)) void bb_align(bitbolt_t *bb)
{
    uint32_t skip = (0u - bb->pos) & 7u;
    if(skip <= bb->have)
    {
        bb->win >>= skip;
        bb->have -= skip;
    }
    else
    {
        bb->have = 0;
    }
    bb->pos += skip;
}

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

#if __arm64__ || __aarch64__

#include <stdlib.h>
#include <stdbool.h>
#include <string.h>
#include "../call.h"

typedef struct {
    uint64_t target;
    uint64_t x[9];
    _Alignas(16) uint8_t q[8][16];
    const void *stack_data;
    uint64_t stack_size;
} tyld_arm64_frame_t;

extern void tyld_ncall(tyld_arm64_frame_t *frame);

static inline size_t align_up(size_t v,
                              size_t a)
{
    return (v + (a - 1)) & ~(a - 1);
}

typedef struct {
    uint8_t *data;
    size_t size;
    size_t cap;
    bool heap;
} sb_t;

static int sb_reserve(sb_t *sb,
                      size_t size,
                      size_t align,
                      size_t *out_off)
{
    if(align == 0)
    {
        align = 1;
    }
    size_t off = align_up(sb->size, align);
    if(off < sb->size || size > SIZE_MAX - off)
    {
        return -1;
    }
    size_t end = off + size;
    
    if(end > sb->cap)
    {
        size_t new_cap = sb->cap ? sb->cap : 512;
        while(new_cap < end)
        {
            if(new_cap > SIZE_MAX / 2)
            {
                new_cap = end;
                break;
            }
            new_cap *= 2;
        }
        new_cap = align_up(new_cap, 16);
        uint8_t *p = sb->heap ? realloc(sb->data, new_cap) : malloc(new_cap);
        if(!p)
        {
            return -1;
        }
        if(!sb->heap && sb->size > 0)
        {
            memcpy(p, sb->data, sb->size);
        }
        sb->data = p;
        sb->cap = new_cap;
        sb->heap = true;
    }
    
    if(end > sb->size)
    {
        memset(sb->data + sb->size, 0, end - sb->size);
    }
    sb->size = end;
    *out_off = off;
    return 0;
}

static bool get_hfa(uint8_t flags,
                    uint32_t size,
                    size_t *elem_sz,
                    size_t *count)
{
    if(flags & kTYLDValueFlagHFA_F32)
    {
        *elem_sz = 4;
    }
    else if(flags & kTYLDValueFlagHFA_F64)
    {
        *elem_sz = 8;
    }
    else return false;
    if(size == 0 || (size % *elem_sz) != 0)
    {
        return false;
    }
    *count = size / *elem_sz;
    return (*count >= 1 && *count <= 4);
}

static size_t eff_align(const TYLDCallArgument *callArgument)
{
    if(callArgument->align != 0)
    {
        return callArgument->align;
    }
    if(callArgument->size <= 1)
    {
        return 1;
    }
    if(callArgument->size <= 2)
    {
        return 2;
    }
    if(callArgument->size <= 4)
    {
        return 4;
    }
    if(callArgument->size <= 8)
    {
        return 8;
    }
    return 16;
}

static bool extend_int(const TYLDCallArgument *callArgument,
                       uint64_t *out)
{
    bool isSigned = (callArgument->valueFlags & kTYLDValueFlagSigned) != 0;
    switch(callArgument->size)
    {
        case 1:
        {
            uint8_t  v = 0;
            memcpy(&v, callArgument->value.bytes, 1);
            *out = isSigned ? (uint64_t)(int64_t)(int8_t)v : v;
            return true;
        }
        case 2:
        {
            uint16_t v = 0;
            memcpy(&v, callArgument->value.bytes, 2);
            *out = isSigned ? (uint64_t)(int64_t)(int16_t)v : v;
            return true;
        }
        case 4:
        {
            uint32_t v = 0;
            memcpy(&v, callArgument->value.bytes, 4);
            *out = isSigned ? (uint64_t)(int64_t)(int32_t)v : v;
            return true;
        }
        case 8:
        {
            uint64_t v = 0;
            memcpy(&v, callArgument->value.bytes, 8);
            *out = v;
            return true;
        }
        default:
            return false;
    }
}

static int push_stack_bytes(sb_t *sb,
                            const void *src,
                            size_t size,
                            size_t align,
                            bool on_stack_vararg)
{
    size_t slot_align = on_stack_vararg ? 8 : align;
    size_t slot_size = on_stack_vararg ? align_up(size, 8) : size;
    size_t off = 0;
    if(sb_reserve(sb, slot_size, slot_align, &off) != 0)
    {
        return -1;
    }
    memcpy(sb->data + off, src, size);
    return 0;
}

int tyld_ncall_arm64(uint64_t raw_target,
                     TYLDArbitaryFrame *frame)
{
    if(frame->argc > 0 && !frame->args)
    {
        return -1;
    }
    
    tyld_arm64_frame_t af = {0};
    af.target = raw_target;
    
    _Alignas(16) uint8_t inline_stack[512];
    sb_t sb = {
        .data = inline_stack,
        .size = 0,
        .cap = sizeof(inline_stack),
        .heap = false
    };
    
    uint32_t ngrn = 0, nsrn = 0;
    size_t ret_hfa_elem = 0;
    size_t ret_hfa_count = 0;

    bool force_indirect = (frame->ret.flags & kTYLDValueFlagIndirectReturn) != 0;
    bool ret_is_hfa = frame->ret.kind == kTYLDValueStruct && !force_indirect && get_hfa(frame->ret.flags, frame->ret.size, &ret_hfa_elem, &ret_hfa_count);
    bool ret_is_indirect = frame->ret.kind == kTYLDValueStruct && (force_indirect || (!ret_is_hfa && frame->ret.size > 16));
    
    void *sret_buf = NULL;

    if(frame->ret.kind == kTYLDValueStruct && (ret_is_indirect || frame->ret.size > 16))
    {
        sret_buf = frame->ret.value.buf;
        if(!sret_buf)
        {
            return -1;
        }
        if(ret_is_indirect)
        {
            af.x[8] = (uint64_t)(uintptr_t)sret_buf;
        }
    }
    
    int rc = -1;
    for(uint32_t i = 0; i < frame->argc; i++)
    {
        const TYLDCallArgument *callArgument = &frame->args[i];
        bool vararg_stack = ((frame->flags & kTYLDCallFlagVariadic) != 0) && (i >= frame->fixed_argc);
        size_t al = eff_align(callArgument);
        
        switch(callArgument->valueKind)
        {
            case kTYLDValueInteger:
            case kTYLDValuePointer:
            {
                if(callArgument->size <= 8)
                {
                    uint64_t v = 0;
                    if(callArgument->valueKind == kTYLDValuePointer)
                    {
                        if(callArgument->size != 8)
                        {
                            goto cleanup;
                        }
                        memcpy(&v, callArgument->value.bytes, 8);
                    }
                    else if (!extend_int(callArgument, &v))
                    {
                        goto cleanup;
                    }
                    if(!vararg_stack && ngrn < 8)
                    {
                        af.x[ngrn++] = v;
                    }
                    else
                    {
                        ngrn = 8;
                        uint64_t store = v;
                        size_t st_sz = vararg_stack ? 8 : callArgument->size;
                        if(push_stack_bytes(&sb, &store, st_sz, al, vararg_stack) != 0)
                        {
                            goto cleanup;
                        }
                    }
                }
                else if(callArgument->size == 16 && callArgument->valueKind == kTYLDValueInteger)
                {
                    if(!vararg_stack && ngrn + 2 <= 8)
                    {
                        memcpy(&af.x[ngrn], callArgument->value.bytes, 16);
                        ngrn += 2;
                    }
                    else
                    {
                        ngrn = 8;
                        if(push_stack_bytes(&sb, callArgument->value.bytes, 16, 16, vararg_stack) != 0)
                        {
                            goto cleanup;
                        }
                    }
                }
                else
                {
                    goto cleanup;
                }
                break;
            }
            case kTYLDValueFloat:
            case kTYLDValueVector:
            {
                if(callArgument->size != 4 && callArgument->size != 8 && callArgument->size != 16)
                {
                    goto cleanup;
                }
                if(!vararg_stack && nsrn < 8)
                {
                    memcpy(af.q[nsrn++], callArgument->value.bytes, callArgument->size);
                }
                else
                {
                    nsrn = 8;
                    if(push_stack_bytes(&sb, callArgument->value.bytes, callArgument->size, al, vararg_stack) != 0)
                    {
                        goto cleanup;
                    }
                }
                break;
            }
            case kTYLDValueStruct:
            {
                if(callArgument->size == 0)
                {
                    break;
                }
                size_t elem_sz = 0, count = 0;
                const uint8_t *src = (callArgument->size <= 16) ? callArgument->value.bytes : (const uint8_t *)callArgument->value.ptr;
                if(callArgument->size > 16 && !src)
                {
                    goto cleanup;
                }
                
                if(get_hfa(callArgument->valueFlags, callArgument->size, &elem_sz, &count))
                {
                    if(!vararg_stack && nsrn + count <= 8)
                    {
                        for(size_t k = 0; k < count; k++)
                        {
                            memcpy(af.q[nsrn + k], src + k * elem_sz, elem_sz);
                        }
                        nsrn += (uint32_t)count;
                    }
                    else
                    {
                        nsrn = 8;
                        if(push_stack_bytes(&sb, src, callArgument->size, elem_sz, vararg_stack) != 0)
                        {
                            goto cleanup;
                        }
                    }
                }
                else if (callArgument->size > 16)
                {
                    uint64_t ptr = (uint64_t)(uintptr_t)src;
                    if(!vararg_stack && ngrn < 8)
                    {
                        af.x[ngrn++] = ptr;
                    }
                    else
                    {
                        ngrn = 8;
                        if(push_stack_bytes(&sb, &ptr, 8, 8, vararg_stack) != 0)
                        {
                            goto cleanup;
                        }
                    }
                }
                else
                {
                    uint32_t nregs = (uint32_t)((callArgument->size + 7) / 8);
                    if(!vararg_stack && ngrn + nregs <= 8)
                    {
                        memcpy(&af.x[ngrn], src, callArgument->size);
                        ngrn += nregs;
                    }
                    else
                    {
                        ngrn = 8;
                        if(push_stack_bytes(&sb, src, callArgument->size, al, vararg_stack) != 0)
                        {
                            goto cleanup;
                        }
                    }
                }
                break;
            }
            default:
                goto cleanup;
        }
    }
    
    if(sb.size > 0)
    {
        size_t padded = align_up(sb.size, 16);
        size_t dummy = 0;
        if(padded > sb.size && sb_reserve(&sb, padded - sb.size, 1, &dummy) != 0)
        {
            goto cleanup;
        }
        af.stack_data = sb.data;
        af.stack_size = sb.size;
    }
    
    tyld_ncall(&af);
    
    TYLDReturnArgument *r = &frame->ret;
    switch(r->kind)
    {
        case kTYLDValueVoid:
            break;
        case kTYLDValueInteger:
        case kTYLDValuePointer:
            if(r->size > 16)
            {
                goto cleanup;
            }
            memset(r->value.bytes, 0, 16);
            memcpy(r->value.bytes, &af.x[0], r->size);
            break;
        case kTYLDValueFloat:
        case kTYLDValueVector:
            if(r->size != 4 && r->size != 8 && r->size != 16)
            {
                goto cleanup;
            }
            memset(r->value.bytes, 0, 16);
            memcpy(r->value.bytes, af.q[0], r->size);
            break;
        case kTYLDValueStruct:
            if(r->size == 0)
            {
                break;
            }
            if(ret_is_hfa)
            {
                uint8_t *dst = (r->size <= 16) ? r->value.bytes : (uint8_t *)sret_buf;
                if(r->size <= 16) memset(r->value.bytes, 0, 16);
                for(size_t k = 0; k < ret_hfa_count; k++)
                {
                    memcpy(dst + k * ret_hfa_elem, af.q[k], ret_hfa_elem);
                }
            }
            else if (r->size <= 16)
            {
                memset(r->value.bytes, 0, 16);
                memcpy(r->value.bytes, &af.x[0], r->size);
            }
            break;
        default:
            goto cleanup;
    }
    
    rc = 0;
cleanup:
    if(sb.heap)
    {
        free(sb.data);
    }
    return rc;
}

#endif /* __arm64__ || __aarch64__ */

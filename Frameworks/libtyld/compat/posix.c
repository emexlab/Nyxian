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

#include <stdlib.h>
#include <errno.h>
#include <stdint.h>
#include "posix.h"
#include "../engine/call.h"

typedef struct {
    uintptr_t fn;
    uintptr_t ctx;
} __tyld_compat_pthread_ctx_t;

static void *__e64aarch64_compat_pthread_thread(void *ctx)
{
    __tyld_compat_pthread_ctx_t *compat_ctx = ctx;
    if(compat_ctx == NULL)
    {
        return NULL;
    }
    
    /* prepare arbitary frame */
    TYLDArbitaryFrame frame = { 0 };
    frame.target = compat_ctx->fn;
    frame.args = (TYLDCallArgument[1]){
        {   /* ctx */
            .valueKind = kTYLDValuePointer,
            .align = 0,
            .size = (uint32_t)sizeof(void*),
            .value.ptr = (void*)compat_ctx->ctx,
        },
    };
    frame.argc = 1;
    
    int ret = tyld_call(&frame);
    free(ctx);
    if(ret != 0)
    {
        return NULL;
    }
    
    return frame.ret.value.buf;
}

int __tyld_pthread_create(pthread_t *pthread,
                          const pthread_attr_t *attr,
                          void *(*fn)(void *ctx),
                          void *ctx)
{
    __tyld_compat_pthread_ctx_t *compat_ctx = malloc(sizeof(__tyld_compat_pthread_ctx_t));
    if(compat_ctx == NULL)
    {
        errno = ENOMEM;
        return -1;
    }
    
    /*
     * TODO: as soon as TYLD has handles and the matching image DLInfo API thingy use it to find the image and then use the CPU_TYPE_* and encode the coresponding TYLD architecture mask into it
     */
    compat_ctx->fn = (uintptr_t)fn;
    compat_ctx->ctx = (uintptr_t)ctx;
    
    return pthread_create(pthread, attr, __e64aarch64_compat_pthread_thread, compat_ctx);
}

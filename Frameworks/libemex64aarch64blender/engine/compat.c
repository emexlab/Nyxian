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
#include <stdlib.h>
#include <stddef.h>
#include <errno.h>
#include <stdint.h>
#include "compat.h"
#include "core.h"

typedef struct {
    uintptr_t fn;
    uintptr_t ctx;
} __e64aarch64_compat_pthread_ctx_t;

static void *__e64aarch64_compat_pthread_thread(void *ctx)
{
    __e64aarch64_compat_pthread_ctx_t *compat_ctx = ctx;
    if(compat_ctx == NULL)
    {
        return NULL;
    }
    
    /* performing call */
    uint64_t args[8] = { compat_ctx->ctx, 0 };
    return (void*)e64_fn_call(compat_ctx->fn, args);
}

int __e64aarch64_compat_pthread_create(pthread_t *pthread,
                                       const pthread_attr_t *attr,
                                       void *(*fn)(void *ctx),
                                       void *ctx)
{
    __e64aarch64_compat_pthread_ctx_t *compat_ctx = malloc(sizeof(__e64aarch64_compat_pthread_ctx_t));
    if(compat_ctx == NULL)
    {
        errno = ENOMEM;
        return -1;
    }
    
    compat_ctx->fn = (uintptr_t)fn;
    compat_ctx->ctx = (uintptr_t)ctx;
    
    return pthread_create(pthread, attr, __e64aarch64_compat_pthread_thread, compat_ctx);
}

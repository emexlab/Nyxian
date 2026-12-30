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
#include <stdarg.h>
#include <stdbool.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <os/lock.h>
#include <dlfcn.h>
#include "dlopen.h"
#include "image.h"
#include "../engine/core.h"
#include "../api/posix.h"
#include "state.h"
#include "utils.h"
#include "symtab.h"

/* dlerror policy macros */
#define DLERR_SIZE_MAX  1024

/* dlerror default macros */
#define DLERROR_DEFAULT_ERROR_UNKNOWN   0
#define DLERROR_DEFAULT_ERROR_OOM       1
#define DLERROR_DEFAULT_ERROR_TOO_BIG   2
#define DLERROR_DEFAULT_ERROR_MAX       3

/* dyld image types for the linker */

/* dyld state */
static os_unfair_lock lock = OS_UNFAIR_LOCK_INIT;
static bool symtab_initialized = false;
static elf_symtab_t symtab;

/* dlerror default errors array */
const char *dlerror_default_error_array[DLERROR_DEFAULT_ERROR_MAX] = {
    [DLERROR_DEFAULT_ERROR_UNKNOWN] =   "unknown.so: unknown.",
    [DLERROR_DEFAULT_ERROR_OOM] =       "unknown.so: out of memory to display error.",
    [DLERROR_DEFAULT_ERROR_TOO_BIG] =   "unknown.so: out of buffer maximum allocation size.",
};

/*
 * TLS, because I love TLS when needed
 * Okay okay it is not the real reason.
 * The real reason is that it is thread
 * specific what error got received.
 */
static __thread int dlerror_fail_reason = DLERROR_DEFAULT_ERROR_UNKNOWN;
static __thread char *dlerror_str = NULL;

static int __dlerrorf(const char *fmt,
                      ...)
{
    dlerror_fail_reason = DLERROR_DEFAULT_ERROR_UNKNOWN;
    
    if(dlerror_str != NULL)
    {
        free(dlerror_str);
        dlerror_str = NULL;
    }
    
    /* counting size */
    int size = 0;
    {
        va_list args;
        va_start(args, fmt);
        size = vsnprintf(NULL, 0, fmt, args) + 1;
        va_end(args);
        
        if(size >= DLERR_SIZE_MAX)
        {
            /* buffer too big */
            dlerror_fail_reason = DLERROR_DEFAULT_ERROR_TOO_BIG;
            return size;
        }
    }
    
    /* allocate the buffer */
    dlerror_str = malloc((size_t)size);
    if(dlerror_str == NULL)
    {
        /* buffer couldn't be allocated */
        dlerror_fail_reason = DLERROR_DEFAULT_ERROR_OOM;
        return size;
    }
    
    /*
     * construct the buffer it self
     * after allocating it.
     */
    {
        va_list args;
        va_start(args, fmt);
        vsnprintf(dlerror_str, DLERR_SIZE_MAX, fmt, args);
        va_end(args);
    }
    
    return size;
}

/*
 * add compatibility symbols needed for emex64
 * userspace emulated code, since the code
 * shall not be responsible to do certain actions
 * like creating a pthread.
 *
 * this is the kind of strap chain.
 */
typedef struct {
    const char *name;
    void *fn;
} __e64aarch64_symbol_compat_t;

__e64aarch64_symbol_compat_t dlsym_compat_chain[] = {
    /* compatibility */
    { "pthread_create", __e64aarch64_compat_pthread_create },
    
    /* our dynamic linker */
    { "dlopen", e64_dlopen },
    { "dlsym", e64_dlsym },
    { "dlerror", e64_dlerror },
    
    /* apples dynamic linker */
    { "dlopen_native", dlopen },
    { "dlsym_native", dlsym },
    { "dlerror_native", dlerror },
};

static void *__e64_dlopen_native(const char *path,
                                 int flags)
{
    /*
     * we redirect to the actual DYLD
     * and strip our extra flags.
     */
    flags ^= RTLD_EXTRA;
    void *handle = dlopen(path, flags);
    if(handle != NULL)
    {
        return handle;
    }
    
    /*
     * when handle is NULL it means it failed
     * and that we need to redirect the error
     * to the not native dlerror().
     */
    const char *error = dlerror();
    if(error == NULL)
    {
        return NULL;
    }
    
    __dlerrorf("%s", error);
    return NULL;
}

static void *__e64_dlopen_e64(const char *path,
                              int flags)
{
    /* open dynamic object */
    int fd = open(path, O_RDONLY);
    if(fd < 0)
    {
        __dlerrorf("%s: cannot open shared object file: %s.", path, strerror(errno));
        return NULL;
    }
    
    /* find out size of dynamic object */
    struct stat fdstat;
    if(fstat(fd, &fdstat) != 0)
    {
        goto fail_fd;
    }
    
    /* mapping dynamic object */
    void *elf = mmap(NULL, fdstat.st_size, PROT_READ, MAP_SHARED, fd, 0);
    if(elf == MAP_FAILED)
    {
        __dlerrorf("%s: cannot map shared object file: %s.", path, strerror(errno));
        goto fail_fd;
    }
    
    /*
     * attempt loading emex64 ET_DYN
     * object, ET_DYN it is, because ET_EXEC
     * doesn't work, because we don't own the
     * XNU kernel memory for stupidly obvious
     * reasons, I could even port paging into
     * the userspace emulator, but I am way
     * too lazy to do that and ET_DYN work's
     * as good as ET_EXEC and ET_DYN meaning
     * emex64 emulation without paging is much
     * faster than with a fucking MMU and
     * 50 different caches we need to prepare
     * warm and then lookup to make it as fast
     * as possible, so way easier to just say
     * executables are ET_DYN aswell.
     */
    elf_image_t *elf_image = calloc(1, sizeof(elf_image_t));
    if(elf_image == NULL)
    {
        __dlerrorf("%s: out of memory.", path);
        goto fail_mmap;
    }
    
    strlcpy(elf_image->executable_path, path, sizeof(elf_image->executable_path));
    
    __e64_get_dir_name(elf_image->executable_path, elf_image->loader_path, sizeof(elf_image->loader_path));
    
    const char *missing_sym_out = NULL;
    const char *error_str = elf_load(elf, fdstat.st_size, &symtab, elf_image, &missing_sym_out);
    if(error_str != NULL)
    {
        /* TODO: list all missing symbols */
        __dlerrorf("%s: cannot load shared object: %s (%s).", path, error_str, missing_sym_out ? missing_sym_out : "NULL");
        goto fail_elf_pre_load;
    }
    
    elf_handle_t *handle = elf_state_register_image(elf_image);
    if(handle == NULL)
    {
        __dlerrorf("%s: cannot allocate handle for shared object.", path);
        goto fail_elf_post_load;
    }
    
    if(!elf_symtab_add_image(&symtab, elf_image))
    {
        __dlerrorf("%s: cannot export shared object symbols to symtab.", path);
        goto fail_elf_post_handle;
    }
    
    /* next we run all constructors */
    const uint64_t *init_array = (const uint64_t *)(elf_image->load_bias + elf_image->init_array_vaddr);
    size_t count = elf_image->init_array_size / sizeof(uint64_t);
    for(size_t idx = 0; idx < count; idx++)
    {
        uint64_t fn = init_array[idx];
        uint64_t args[8] = { 0 };   /* FIXME: argument's not passed! */
        e64_fn_call(fn, args);
    }
    
    if((flags & RTLD_BOOTSTRAP) == RTLD_BOOTSTRAP)
    {
        uint64_t args[8] = { 0 };   /* FIXME: argument's not passed! */
        int ret = (int)e64_fn_call(elf_image->entry, args);
        exit(ret);
    }
    
    return elf_image;

fail_elf_post_handle:
    elf_state_unregister_image(handle);
fail_elf_post_load:
fail_elf_pre_load:
    free(elf_image);
fail_mmap:
    munmap(elf, fdstat.st_size);
fail_fd:
    close(fd);
    return NULL;
}

void *e64_dlopen(const char *path,
                 int flags)
{
    /* always resetting the dlerror buffer */
    dlerror_fail_reason = DLERROR_DEFAULT_ERROR_UNKNOWN;    /* to make sure it has a fresh reason */
    if(dlerror_str != NULL)
    {
        free(dlerror_str);
        dlerror_str = NULL;
    }
    
    if(path == NULL && flags == 1)
    {
        __dlerrorf("libemex64aarch64blender: invalid arguments.");
        return NULL;
    }
    
    /* initialize e64 DYLD state once */
    os_unfair_lock_lock(&lock);
    if(!symtab_initialized)
    {
        /*
         * bootstrapping symbol table before
         * we load emex64 dynamic images, since
         * they are the first to interact with
         * this.
         */
        elf_symtab_init(&symtab);
        for(size_t idx = 0; idx < (sizeof(dlsym_compat_chain) / sizeof(__e64aarch64_symbol_compat_t)); idx++)
        {
            if(!elf_symtab_add_symbol(&symtab, dlsym_compat_chain[idx].name, (uintptr_t)dlsym_compat_chain[idx].fn | E64_NATIVE_ARM64))
            {
                os_unfair_lock_unlock(&lock);
                __dlerrorf("%s: cannot initialize DYLD state.", path);
                return NULL;
            }
        }
        
        /* must be initialized */
        symtab_initialized = true;
    }
    os_unfair_lock_unlock(&lock);

    if((flags & RTLD_NATIVE) == RTLD_NATIVE)
    {
        return __e64_dlopen_native(path, flags);
    }
    else
    {
        return __e64_dlopen_e64(path, flags);
    }
}

void *e64_dlsym(void *handle,
                const char *sym)
{
    if(handle == NULL || sym == NULL)
    {
        return NULL;
    }
    
    if(handle == RTLD_DEFAULT)
    {
        uint64_t addr;
        if(!elf_symtab_lookup(&symtab, sym, &addr))
        {
            /* oops */
            goto fallback;
        }
        return (void*)addr;
    }
    
fallback:
    return (void*)((uint64_t)dlsym(handle, sym) | (uint64_t)E64_NATIVE_ARM64);
}

const char *e64_dlerror(void)
{
    /*
     * return dlerror str if allocated
     * is never okay.
     */
    if(dlerror_str != NULL)
    {
        return dlerror_str;
    }
    
    /* first bounds check */
    if(DLERROR_DEFAULT_ERROR_MAX <= dlerror_fail_reason)
    {
        return dlerror_default_error_array[DLERROR_DEFAULT_ERROR_UNKNOWN];
    }
    
    /*
     * now we lookup the string, check if
     * it is non null, if it is, return it
     * if not then yk what I said about the
     * non NULL policy, we just return the
     * unknown error.
     */
    const char *dlerror_array_str = dlerror_default_error_array[dlerror_fail_reason];
    return (dlerror_array_str == NULL) ? dlerror_default_error_array[DLERROR_DEFAULT_ERROR_UNKNOWN] : dlerror_array_str;
}

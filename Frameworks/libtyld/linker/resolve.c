/*
 * SPDX-License-Identifier: LicenseRef-EPSL-1.2
 *
 * Copyright (C) 2025 - 2026 emexlab
 *
 * This file is part of Nyxian.
 *
 * Licensed under the emexLabs Public Source License, version 1.2
 * (EPSL 1.2).
 *
 * Private use and modification are permitted under the license.
 * Redistribution of source or binaries, modified or unmodified,
 * requires prior written permission from emexLabs.
 *
 * External deployment is subject to the source-availability
 * requirements and other conditions of the license.
 *
 * Provided "AS IS", without warranty, to the extent permitted by law.
 *
 * See LICENSE for the full license terms.
 */

#include "resolve.h"
#include "pseudo.h"
#include "radix.h"
#include "Validation.h"
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "../engine/mask.h"
#include <sys/sysctl.h>
#include <dlfcn.h>
#include <os/lock.h>
#include <mach-o/loader.h>

static radix_tree_t g_kext_symbol_tree = { 0 };
static radix_tree_t g_kext_identity_tree = { 0 };
static os_unfair_lock g_kext_symbol_lock = OS_UNFAIR_LOCK_INIT;

LIBKERN_DEFINE_PATCHABLE(uint64_t, KXSymbolKey, (const char *name))
{
    uint64_t h = 1469598103934665603ULL;
    for(const uint8_t *p = (const uint8_t *)name; *p; p++)
    {
        h ^= *p;
        h *= 1099511628203ULL;
    }
    return h;
}

LIBKERN_DEFINE_PATCHABLE(void, KXRegisterExportCore, (const char *name,
                                                      void *addr,
                                                      cpu_type_t type))
{
    const char *lookup = (name[0] == '_') ? name + 1 : name;
    os_unfair_lock_lock(&g_kext_symbol_lock);
    uint64_t key = KXSymbolKey(lookup);
    kx_export_t *symbol = radix_remove(&g_kext_symbol_tree, key);
    if(symbol != NULL)
    {
        free(symbol->name);
        free(symbol);
    }
    symbol = malloc(sizeof(*symbol));
    symbol->name = strdup(lookup);
    if(symbol->name == NULL)
    {
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return;
    }
    symbol->addr = addr;
    radix_insert(&g_kext_symbol_tree, key, symbol);
    os_unfair_lock_unlock(&g_kext_symbol_lock);
}

LIBKERN_DEFINE_PATCHABLE(void, KXRegisterExport, (const char *name,
                                                  void *addr,
                                                  cpu_type_t type))
{
    const char *lookup = (name[0] == '_') ? name + 1 : name;
    void *dlAddr = dlsym(RTLD_DEFAULT, lookup);
    if(dlAddr != NULL)
    {
        /* cant export */
        return;
    }
    os_unfair_lock_lock(&g_kext_symbol_lock);
    uint64_t key = KXSymbolKey(lookup);
    kx_export_t *symbol = radix_remove(&g_kext_symbol_tree, key);
    if(symbol != NULL)
    {
        free(symbol->name);
        free(symbol);
    }
    symbol = malloc(sizeof(*symbol));
    symbol->name = strdup(lookup);
    symbol->type = type;
    if(symbol->name == NULL)
    {
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return;
    }
    symbol->addr = addr;
    radix_insert(&g_kext_symbol_tree, key, symbol);
    os_unfair_lock_unlock(&g_kext_symbol_lock);
}

LIBKERN_DEFINE_PATCHABLE(void *, KXResolve, (const char *name,
                                             cpu_type_t type))
{
    os_unfair_lock_lock(&g_kext_symbol_lock);
    if(!name)
    {
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return NULL;
    }
    
    /*
     * first the most normal lookup ever
     * looking into our symbol table
     * tree.
     */
    const char *lookup = (name[0] == '_') ? name + 1 : name;
    uint64_t key = KXSymbolKey(lookup);
    kx_export_t *symbol = radix_lookup(&g_kext_symbol_tree, key);
    
    if(symbol != NULL && strcmp(symbol->name, lookup) != 0)
    {
        /* cache collision */
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return NULL;
    }
    
    if(symbol == NULL)
    {
        /*
         * first we find the symbol, but we do
         * not know the image, so we have to do
         * one more step lol.
         */
        void *sym = dlsym(RTLD_DEFAULT, lookup);
        if(sym == NULL)
        {
            /* no symbol at all */
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return NULL;
        }
        
        /*
         * now we have to find the image to then
         * construct a new symbol entry and place
         * it into the table.
         */
        Dl_info_t info;
        if(dladdr(sym, &info) == 0)
        {
            /* no symbol identity */
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return NULL;
        }
        
        /*
         * the header must be a 64bit Mach header.
         */
        struct mach_header_64 *header = info.dli_fbase;
        if(header == NULL || header->magic != MH_MAGIC_64)
        {
            /* invalid header type */
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return NULL;
        }
        
        /* checking cpu type */
        if(header->cputype != CPU_TYPE_ARM64 &&
           header->cputype != CPU_TYPE_EMEX64)
        {
            /* invalid header type */
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return NULL;
        }
        
        /*
         * and now constructing the entry since
         * then we don't have this headache anymore.
         */
        symbol = malloc(sizeof(*symbol));
        if(symbol == NULL)
        {
            /* couldn't allocate */
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return NULL;
        }
        
        /* populate symbol entry */
        symbol->name = strdup(lookup);
        if(symbol->name == NULL)
        {
            /* symbol name duplication failed */
            free(symbol);
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return NULL;
        }
        symbol->type = header->cputype;
        symbol->addr = sym;
        
        radix_insert(&g_kext_symbol_tree, key, symbol);
    }
    
    /* now we check the type we resolve it for */
    switch(type)
    {
        case CPU_TYPE_ARM64:
        {
            if(symbol->type == CPU_TYPE_EMEX64)
            {
                /*
                 * we can't export emex64 MachO
                 * symbols yet to arm64 code
                 * so for now we don't, for now
                 * we simply say it does not
                 * appear to exist.
                 */
                os_unfair_lock_unlock(&g_kext_symbol_lock);
                return NULL;
            }
            void *addr = symbol->addr;
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return addr;
        }
        case CPU_TYPE_EMEX64:
        {
            /*
             * for emex64 if it is arm64 symbol
             * we can tag it, but only on a arm64
             * emulation host, we need more utils
             * for that later on like a unified
             * emulation engine directly inside of
             * libkxld.
             */
            void *addr = NULL;
            if(symbol->type == CPU_TYPE_ARM64)
            {
                addr = (void*)((uintptr_t)symbol->addr | (uintptr_t)kTYLDAddressArchEncode(kTYLDAddressArchARM64));
            }
            else
            {
                addr = symbol->addr;
            }
            os_unfair_lock_unlock(&g_kext_symbol_lock);
            return addr;
        }
        default:
            return NULL;
    }
}

LIBKERN_DEFINE_PATCHABLE(kern_return_t, KXRegisterKext, (kxld_image_info_t *image_info))
{
    os_unfair_lock_lock(&g_kext_symbol_lock);
    uint64_t key = KXSymbolKey(image_info->kernel_extension.mod ? image_info->kernel_extension.mod->identifier : image_info->identity.path);
    kxld_image_info_t *found = radix_lookup(&g_kext_identity_tree, key);
    if(found != NULL)
    {
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return KERN_NAME_EXISTS;
    }
    radix_insert(&g_kext_identity_tree, key, image_info);
    os_unfair_lock_unlock(&g_kext_symbol_lock);
    return KERN_SUCCESS;
}

LIBKERN_DEFINE_PATCHABLE(kern_return_t, KXUnregisterKext, (kxld_image_info_t *image_info))
{
    os_unfair_lock_lock(&g_kext_symbol_lock);
    uint64_t key = KXSymbolKey(image_info->kernel_extension.mod->identifier);
    kxld_image_info_t *found = radix_remove(&g_kext_identity_tree, key);
    if(found == NULL)
    {
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return KERN_NOT_FOUND;
    }
    os_unfair_lock_unlock(&g_kext_symbol_lock);
    return KERN_SUCCESS;
}

LIBKERN_DEFINE_PATCHABLE(kern_return_t, KXGetRegisteredKextForIdentifier, (const char *identifier,
                                                                           kxld_image_info_t **image_info))
{
    os_unfair_lock_lock(&g_kext_symbol_lock);
    uint64_t key = KXSymbolKey(identifier);
    kxld_image_info_t *found = radix_lookup(&g_kext_identity_tree, key);
    if(found)
    {
        *image_info = found;
        os_unfair_lock_unlock(&g_kext_symbol_lock);
        return KERN_SUCCESS;
    }
    os_unfair_lock_unlock(&g_kext_symbol_lock);
    return KERN_NOT_FOUND;
}

static uint32_t platform_query_version(void)
{
    char buf[32];
    size_t len = sizeof(buf);
    unsigned maj = 0, min = 0, pat = 0;
    
    if(sysctlbyname("kern.osproductversion", buf, &len, NULL, 0) != 0)
    {
        return 0;
    }
    if(sscanf(buf, "%u.%u.%u", &maj, &min, &pat) < 1)
    {
        return 0;
    }
    
    return KMOD_VERSION(maj, min, pat);
}

__attribute__((constructor))
static void register_nximage(void)
{
    /* pre-register ios and ksurface */
    kxld_image_info_t *ios_image_info = NULL;
    kern_return_t kr = TYLDOpenPseudo("com.apple.iphoneos", platform_query_version(), KMOD_FLAG_PERSISTENT | KMOD_FLAG_OVERRIDE_CORE | KMOD_FLAG_ALLOW_UNRESOLVED, &ios_image_info);
    if(kr != KERN_SUCCESS)
    {
        fprintf(stderr, "failed to create pseudo kext for 'com.apple.ios'.");
        __builtin_trap();
    }
}

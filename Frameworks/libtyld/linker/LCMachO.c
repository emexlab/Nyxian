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

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/syslimits.h>
#include <sys/stat.h>
#include <sys/mman.h>
#include <mach-o/loader.h>
#include <mach-o/fat.h>
#include "LCMachO.h"

LCMachO *LCMapMachO(const char *path,
                    bool readOnly)
{
    LCMachO *machO = calloc(1, sizeof(LCMachO));
    if(machO == NULL)
    {
        return NULL;
    }
    machO->fd = -1; /* so close doesnt destroy STDIN_FILENO */
    
    /* initially opening the machO */
    machO->ro = readOnly;
    /* readers share the lock, only writers (re-signing) need it exclusive */
    machO->fd = open(path, readOnly ? (O_RDONLY | O_SHLOCK) : (O_RDWR | O_EXLOCK), (mode_t)readOnly ? 0400 : 0600);
    if(machO->fd < 0)
    {
        goto out_fail_deallocate;
    }
    
    machO->path = malloc(PATH_MAX);
    if(machO->path == NULL)
    {
        goto out_fail_deallocate;
    }
    
    if(fcntl(machO->fd, F_GETPATH, machO->path) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    /* getting its size and so on */
    struct stat s = { 0 };
    if(fstat(machO->fd, &s) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    machO->size = s.st_size;
    
    /* initally mapping the machO */
    machO->map = mmap(NULL, machO->size, readOnly ? PROT_READ : (PROT_READ | PROT_WRITE), readOnly ? MAP_PRIVATE : MAP_SHARED, machO->fd, 0);
    if(machO->map == MAP_FAILED)
    {
        goto out_fail_deallocate_path;
    }
    
    /* find the header */
    machO->header = NULL;
    uint32_t magic = *(uint32_t *)machO->map;
    if(magic == FAT_CIGAM)
    {
        /* checking slices */
        struct fat_header *header = (struct fat_header *)machO->map;
        struct fat_arch *arch = (struct fat_arch *)(machO->map + sizeof(struct fat_header));
        for(int i = 0; i < OSSwapInt32(header->nfat_arch); i++)
        {
            if(OSSwapInt32(arch->cputype) == CPU_TYPE_ARM64)
            {
                machO->header = (struct mach_header_64 *)(machO->map + OSSwapInt32(arch->offset));
            }
            arch = (struct fat_arch *)((void *)arch + sizeof(struct fat_arch));
        }
    }
    else if(magic == MH_MAGIC_64 || magic == MH_MAGIC)
    {
        machO->header = (struct mach_header_64 *)machO->map;
    }
    
    if(machO->header == NULL)
    {
        /* incompatible */
        goto out_fail_unmap;
    }
    
    return machO;
    
out_fail_unmap:
    munmap(machO->map, machO->size);
out_fail_deallocate_path:
    free(machO->path);
out_fail_deallocate_close:
    close(machO->fd);
out_fail_deallocate:
    free(machO);
    return NULL;
}

LCMachO *LCMapMachOFromFDRO(int fd)
{
    if(fd < 0)
    {
        return NULL;
    }
    
    LCMachO *machO = calloc(1, sizeof(LCMachO));
    if(machO == NULL)
    {
        close(fd);
        return NULL;
    }
    
    machO->path = malloc(PATH_MAX);
    if(machO->path == NULL)
    {
        goto out_fail_deallocate;
    }
    
    /* initially opening the machO */
    machO->ro = true;
    machO->fd = fd;
    
    if(fcntl(machO->fd, F_GETPATH, machO->path) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    /* getting its size and so on */
    struct stat s = {0};
    if(fstat(machO->fd, &s) != 0)
    {
        goto out_fail_deallocate_path;
    }
    
    machO->size = s.st_size;
    
    /* initally mapping the machO */
    machO->map = mmap(NULL, machO->size, PROT_READ, MAP_SHARED, machO->fd, 0);
    if(machO->map == MAP_FAILED)
    {
        goto out_fail_deallocate_path;
    }
    
    /* find the header */
    machO->header = NULL;
    uint32_t magic = *(uint32_t *)machO->map;
    if(magic == FAT_CIGAM)
    {
        /* checking slices */
        struct fat_header *header = (struct fat_header *)machO->map;
        struct fat_arch *arch = (struct fat_arch *)(machO->map + sizeof(struct fat_header));
        for(int i = 0; i < OSSwapInt32(header->nfat_arch); i++)
        {
            if(OSSwapInt32(arch->cputype) == CPU_TYPE_ARM64)
            {
                machO->header = (struct mach_header_64 *)(machO->map + OSSwapInt32(arch->offset));
            }
            arch = (struct fat_arch *)((void *)arch + sizeof(struct fat_arch));
        }
    }
    else if(magic == MH_MAGIC_64 || magic == MH_MAGIC)
    {
        machO->header = (struct mach_header_64 *)machO->map;
    }
    
    if(machO->header == NULL)
    {
        /* incompatible */
        goto out_fail_unmap;
    }
    
    return machO;

out_fail_unmap:
    munmap(machO->map, machO->size);
out_fail_deallocate_path:
    free(machO->path);
out_fail_deallocate:
    free(machO);
    close(fd);
    return NULL;
}

void LCUnmapMachO(LCMachO *machO)
{
    if(!machO->ro)
    {
        msync(machO->map, machO->size, MS_SYNC);
    }
    munmap(machO->map, machO->size);
    close(machO->fd);
    free(machO->path);
    free(machO);
}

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
#include <string.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <mach/mach_host.h>

#define SYSCTL_STR_LEN  128

char *sysctl_get_string(int *name,
                        u_int name_len)
{
    char *buf = malloc(SYSCTL_STR_LEN);
    if(buf == NULL)
    {
        goto fail;
    }

    /* asking sysctl kindly */
    size_t buf_len = SYSCTL_STR_LEN;
    if(sysctl(name, name_len, (void*)buf, (size_t*)&buf_len, NULL, 0) != 0)
    {
        /* sysctl was not happy */
        free(buf);
        goto fail;
    }

    return buf;

fail:
    return strdup("unknown");
}

int sysctl_get_integer(int *name,
                       u_int name_len)
{
    int value = 0;
    size_t value_len = sizeof(value);
    if(sysctl(name, name_len, (void*)&value, (size_t*)&value_len, NULL, 0) != 0)
    {
        perror("sysctl");
        return 0;
    }
    return value;
}

uint64_t sysctl_get_u64(int *name,
                        u_int name_len)
{
    uint64_t value = 0;
    size_t value_len = sizeof(value);
    if(sysctl(name, name_len, (void*)&value, (size_t*)&value_len, NULL, 0) != 0)
    {
        perror("sysctl");
        return 0;
    }
    return value;
}

#define SYSCTL_GET_STRING_HP(...)                                               \
    ({                                                                          \
        int name[] = { __VA_ARGS__ };                                           \
        char *ptr = sysctl_get_string(name, (sizeof(name) / sizeof(int)));      \
        ptr;                                                                    \
    })

#define SYSCTL_GET_INTEGER_HP(...)                                              \
    ({                                                                          \
        int name[] = { __VA_ARGS__ };                                           \
        int value = sysctl_get_integer(name, (sizeof(name) / sizeof(int)));     \
        value;                                                                  \
    })

#define SYSCTL_GET_U64_HP(...)                                                  \
    ({                                                                          \
        int name[] = { __VA_ARGS__ };                                           \
        uint64_t value = sysctl_get_u64(name, (sizeof(name) / sizeof(int)));    \
        value;                                                                  \
    })

uint64_t hw_usermem(uint64_t physmem)
{
    vm_size_t page_size;
    vm_statistics64_data_t vm_stat;
    mach_msg_type_number_t count = HOST_VM_INFO64_COUNT;
    mach_port_t host = mach_host_self();

    host_page_size(host, &page_size);
    if(host_statistics64(host, HOST_VM_INFO64, (host_info64_t)&vm_stat, &count) == KERN_SUCCESS)
    {
        uint64_t free_mem = (uint64_t)vm_stat.free_count * page_size;
        uint64_t active_mem = (uint64_t)vm_stat.active_count * page_size;
        uint64_t inactive_mem = (uint64_t)vm_stat.inactive_count * page_size;
        uint64_t wired_mem = (uint64_t)vm_stat.wire_count * page_size;
        return physmem - wired_mem;
    }

    return physmem;
}

void freetry(void *ptr)
{
    if(ptr)
    {
        free(ptr);
    }
}

int main(void)
{
    printf("Hello, from emex64 userspace emulated code!\n");

    /* hardware information */
    {
        char *hw_machine_str = SYSCTL_GET_STRING_HP(CTL_HW, HW_MACHINE);
        char *hw_model_str = SYSCTL_GET_STRING_HP(CTL_HW, HW_MODEL);
        char *hw_arch_str = SYSCTL_GET_STRING_HP(CTL_HW, HW_MACHINE_ARCH);

        uint64_t physmem = SYSCTL_GET_U64_HP(CTL_HW, HW_MEMSIZE);
        int pagesize = SYSCTL_GET_INTEGER_HP(CTL_HW, HW_PAGESIZE);

        printf(
            "====== hardware information ======\n"
            "machine: %s\n"
            "model: %s\n"
            "ncpu: %d\n"
            "byteorder: %s\n"
            "physical memory: %llu bytes\n"
            "user memory: %llu bytes\n"
            "pagesize: %d bytes\n"
            "arch: %s\n",
            hw_machine_str ?: "unknown",
            hw_model_str ?: "unknown",
            SYSCTL_GET_INTEGER_HP(CTL_HW, HW_NCPU),
            (SYSCTL_GET_INTEGER_HP(CTL_HW, HW_BYTEORDER) == 1234) ? "big-endian" : "little-endian",
            physmem,
            hw_usermem(physmem),
            pagesize,
            hw_arch_str ?: "unknown"
        );

        freetry(hw_machine_str);
        freetry(hw_model_str);
        freetry(hw_arch_str);
    }

    /* kernel information */
    {
        char *kern_bootfile_str = SYSCTL_GET_STRING_HP(CTL_KERN, KERN_BOOTFILE);
        char *kern_hostname_str = SYSCTL_GET_STRING_HP(CTL_KERN, KERN_HOSTNAME);

        printf(
            "====== kernel information ======\n"
            "argmax: %d\n"
            "bootfile: %s\n"
            "hostid: %d\n"
            "hostname: %s\n"
            "job control: %d\n"
            "maximum files: %d\n"
            "maximum files per process: %d\n"
            "maximum processes: %d\n"
            "maximum processes per user: %d\n"
            "maximum vnodes: %d\n"
            "number groups: %d\n",
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_ARGMAX),
            kern_bootfile_str,
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_HOSTID),
            kern_hostname_str,
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_JOB_CONTROL),
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_MAXFILES),
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_MAXFILESPERPROC),
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_MAXPROC),
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_MAXPROCPERUID),
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_MAXVNODES),
            SYSCTL_GET_INTEGER_HP(CTL_KERN, KERN_NGROUPS)
        );

        freetry(kern_bootfile_str);
        freetry(kern_hostname_str);
    }

    return 0;
}

__attribute__((constructor))
static void __test_nya(void)
{
     printf("constructor got called!\n");
}

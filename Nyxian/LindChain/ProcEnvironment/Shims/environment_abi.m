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

#import <LindChain/ProcEnvironment/Shims/environment_abi.h>
#import <LindChain/ProcEnvironment/Shims/environment.h>
#import <LindChain/ProcEnvironment/PEMachPort.h>
#import <Foundation/Foundation.h>

void environment_connect_syscall_proxy_c(mach_port_t port,
                                         bool sendOnce)
{
    @autoreleasepool
    {
        PEMachPort *machPort = [PEMachPort portWithPortName:port];
        machPort.sendOnce = sendOnce;
        environment_client_connect_to_syscall_proxy(machPort);
    }
}

int environment_init_c(long exec,
                       const char *path,
                       int argc,
                       char *argv[])
{
    @autoreleasepool
    {
        NSString *executablePath = path != NULL ? [NSString stringWithUTF8String:path] : nil;
        return environment_init((EnvironmentExec)exec, executablePath, argc, argv);
    }
}

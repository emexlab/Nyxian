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

#pragma once

#import <Foundation/Foundation.h>
#import <LindChain/ProcEnvironment/PEProcess.h>

typedef NS_ENUM(NSUInteger, PELaunchServiceInstanceState) {
    PELaunchServiceInstanceStateIdle =      0,
    PELaunchServiceInstanceStateLaunching,
    PELaunchServiceInstanceStateRunning,
    PELaunchServiceInstanceStateExited,
    PELaunchServiceInstanceStateTerminated
};

@class PELaunchServiceInstance;

@protocol PELaunchServiceInstanceDelegate <NSObject>

- (void)instanceDidExit:(PELaunchServiceInstance *)instance withWaitCode:(int)code;

@end

@interface PELaunchServiceInstance : NSObject <PEProcessObserver>

@property (nonatomic, readonly) NSDictionary *items;
@property (nonatomic, readonly) NSString *uniqueBootstrapRegistryIdentifier;
@property (nonatomic, readonly) PEProcess *process;
@property (nonatomic, readonly) pid_t processIdentifier;
@property (nonatomic, readonly) PELaunchServiceInstanceState state;
@property (nonatomic, readonly, getter=isRunning) BOOL running;
@property (nonatomic, weak) id<PELaunchServiceInstanceDelegate> delegate;

- (instancetype)initWithItems:(NSDictionary *)items;
- (BOOL)launch;
- (void)terminate;

- (mach_port_name_t)getEndpoint;
- (NSXPCListenerEndpoint*)xpcEndpoint;

@end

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

#import <LindChain/ProcEnvironment/PEProcessManager.h>
#import <LindChain/WindowServer/Window/NXWindowSession.h>
#import <LindChain/Private/UIKitPrivate.h>

@interface NXWindowSessionApplication : NXWindowSession <PEProcessObserver>

@property (nonatomic, strong) PEProcess *process;
@property (nonatomic, strong) NSTimer *backgroundEnforcementTimer;
@property (nonatomic, strong) FBScene *scene;

@property (nonatomic) _UISceneHostingController *sceneHostingController;
@property (nonatomic) _UIScenePresenter *scenePresenter;
@property (nonatomic, readwrite) UIView *contentView;

- (instancetype)initWithProcess:(PEProcess*)process;

+ (void)bringSessionToFrontWithBundleIdentifier:(NSString*)bundleIdentifier;

@end

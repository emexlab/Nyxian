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
#import <UIKit/UIKit.h>

@class NXWindow;

@interface NXWindowSession : UIViewController

@property (nonatomic,weak) NXWindow *window;
@property (nonatomic) id_t windowIdentifier;

@property (nonatomic) CGRect startWindowRect;
@property (nonatomic,strong,getter=getWindowName,setter=setWindowName:) NSString *windowName;

@property (nonatomic) BOOL isFullscreen;
@property (nonatomic) BOOL isActive;
@property (nonatomic) BOOL isFocused;

- (BOOL)openWindow;
- (BOOL)closeWindow;
- (BOOL)needRatioLocked;

- (BOOL)activateWindow;
- (BOOL)deactivateWindow;

- (BOOL)focusWindow;
- (BOOL)unfocusWindow;

- (UIImage*)snapshotWindow;

- (void)windowBeganResizing;
- (void)windowEndedResizing;
- (void)windowDidMove;

@end

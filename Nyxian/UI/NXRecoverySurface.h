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

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN
/* Presentation only. No filesystem, signing, wipe or boot operations belong here. */
@interface NXRecoverySurface : UIView
@property (nonatomic, copy, nullable) void (^onSelect)(NSInteger index);
@property (nonatomic, copy, nullable) dispatch_block_t onBack;
@property (nonatomic, copy, nullable) dispatch_block_t onHome;
@property (nonatomic, copy, nullable) dispatch_block_t onComplete;
- (void)showHeader:(NSString *)header instructions:(NSString *)instructions
           titles:(NSArray<NSString *> *)titles enabled:(NSArray<NSNumber *> *)enabled
         checks:(NSArray<NSNumber *> *)checks browserPath:(nullable NSString *)browserPath filePaths:(NSArray<NSString *> *)filePaths selected:(NSInteger)selected home:(BOOL)home confirmation:(BOOL)confirmation canGoBack:(BOOL)canGoBack;
- (NSInteger)browserIndexAfterMoving:(NSInteger)delta current:(NSInteger)current;
- (void)showCertificatePassword:(NSString *)password;
- (void)focusCertificatePassword;
- (BOOL)formatDataConfirmed;
/* TWRP's file manager name/permissions inputs: the text the next input page starts with, and what was typed */
- (void)prepareTextInput:(NSString *)text;
- (NSString *)textInputValue;
@property (nonatomic, copy, nullable) void (^onPasswordChanged)(NSString *password);
- (void)setSelectedIndex:(NSInteger)index;
- (BOOL)settingsDetailActive;
- (void)setLog:(NSAttributedString *)log;
- (void)setOperationProgress:(double)fraction status:(NSString *)status;
- (void)clearOperationProgress;
- (void)setConsole:(BOOL)console completionEnabled:(BOOL)enabled;
/* a finished console's button and subtitle, "Continue"/"Complete" unless set */
- (void)setConsoleCompletionTitle:(NSString *)title status:(NSString *)status;
/* the TWRP terminal page (session in TWRP/NXTWRPTerminal), takes hardware keyboard input while shown */
- (void)setTerminal:(BOOL)terminal;
@end
NS_ASSUME_NONNULL_END

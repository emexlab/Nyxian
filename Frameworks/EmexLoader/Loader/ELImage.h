/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 emexlab
 *
 * This file is part of EmexLoader.
 *
 * EmexLoader is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * EmexLoader is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with EmexLoader. If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#import <Foundation/Foundation.h>
#import <EmexLoader/ELType.h>

@interface ELImage : NSObject

@property (nullable,nonatomic,readonly,strong) NSData *data;

@property (nullable,nonatomic,readonly) ELBinaryHeader *header;

@property (nonatomic,readonly,getter=getType) ELBinaryType type;
@property (nonatomic,readonly,getter=getMachine) ELBinaryMachine machine;
@property (nonatomic,readonly,getter=getVersion) UInt32 version;

@property (nonnull,nonatomic,readonly,getter=getTypeName,copy) NSString *typeName;
@property (nonnull,nonatomic,readonly,getter=getMachineName,copy) NSString *machineName;

+ (_Nullable instancetype)imageWithFileHandle:(NSFileHandle* _Nullable)handle error:(NSError * _Nullable* _Nullable)error;
+ (_Nullable instancetype)imageWithPath:(NSString* _Nullable)path error:(NSError * _Nullable* _Nullable)error;
+ (_Nullable instancetype)imageWithURL:(NSURL* _Nullable)url error:(NSError* _Nullable* _Nullable)error;

- (NSString* _Nullable)description;

@end


/*
 * MIT License
 *
 * Copyright (c) 2026 emexlab
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#pragma once

#import <Foundation/Foundation.h>
#import <MobileDevelopmentKit/MDKCFType.h>

typedef NS_ENUM(UInt8, MDKFileType) {
    MDKFileTypeC = 0,
    MDKFileTypeCHeader,
    MDKFileTypeCXX,
    MDKFileTypeCXXHeader,
    MDKFileTypeObjC,
    MDKFileTypeObjCHeader,
    MDKFileTypeObjCXX,
    MDKFileTypeObjCXXHeader,
    MDKFileTypeSwift,
    MDKFileTypeObject,
    MDKFileTypeUnknown,
};

@interface MDKFile : MDKCFType <NSSecureCoding,NSCopying,NSMutableCopying>

@property (nonatomic, readonly) NSURL *fileURL;
@property (nonatomic, readonly) NSData *unsavedData;
@property (nonatomic, readonly) MDKFileType type;

@property (nonatomic, readonly) BOOL isSwift;
@property (nonatomic, readonly) BOOL isClang;
@property (nonatomic, readonly) BOOL isObject;

+ (instancetype)fileWithURL:(NSURL*)fileURL;
+ (instancetype)fileWithPath:(NSString*)filePath;
+ (instancetype)fileWithCString:(const char*)path encoding:(NSStringEncoding)encoding;

@end

@interface MDKMutableFile : MDKFile <NSSecureCoding>

@property (nonatomic, readwrite) NSURL *fileURL;
@property (nonatomic, readwrite) NSData *unsavedData;

+ (instancetype)fileWithURL:(NSURL*)fileURL;
+ (instancetype)fileWithURL:(NSURL*)fileURL withUnsavedData:(NSData*)unsavedData;

@end

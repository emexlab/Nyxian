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

#import <MobileDevelopmentKit/MDKCFType.h>
#import <MobileDevelopmentKit/MDKDiagnostic.h>

typedef NS_ENUM(UInt8, MDKJobType) {
    MDKJobTypeCompiler = 0,
    MDKJobTypeDriver,
    MDKJobTypeSwiftCompiler,
    MDKJobTypeSwiftDriver,
    MDKJobTypeLinker,
    MDKJobTypeUnknown
};

@interface MDKJob : MDKCFType <NSSecureCoding>

@property (nonatomic, readonly) MDKJobType type;
@property (nonatomic, readonly) NSArray<NSString*> *baseArguments;
@property (nonatomic, readonly) NSArray<NSURL*> *inputFileURLs;
@property (nonatomic, readonly) NSURL *outputFileURL;
@property (nonatomic, readonly, copy) NSArray<NSString*> *arguments;

+ (instancetype)jobWithType:(MDKJobType)type withArguments:(NSArray<NSString*>*)arguments withInputFileURLs:(NSArray<NSURL*>*)inputFileURLs withOutputFileURL:(NSURL*)outputFileURL;

- (BOOL)executeJobWithOutDiagnostics:(NSArray<MDKDiagnostic*>**)outDiagnostic withOutMainSource:(NSString**)outMainSource;

@end

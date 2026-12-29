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

#import <EmexLoader/ELImage.h>
#import <sys/stat.h>

@implementation ELImage

+ (instancetype)imageWithFileHandle:(NSFileHandle*)handle error:(NSError**)error
{
    NSError *outError = nil;
    
    /* the logic it self */
    {
        if(handle == nil)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:0 userInfo:@{ NSLocalizedDescriptionKey: @"No handle provided." }];
            goto fail_out;
        }
        
        /*
         * we need the size of the image
         * so we can safely map it and
         * parse it.
         */
        int fileDescriptor = handle.fileDescriptor;
        struct stat fileStat;
        if(fstat(fileDescriptor, &fileStat) != 0)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:1 userInfo:@{ NSLocalizedDescriptionKey: @"Failed to get size." }];
            goto fail_out;
        }
        
        /* validating the identity of the file */
        if(!S_ISREG(fileStat.st_mode) || fileStat.st_size < 0 || (uintmax_t)fileStat.st_size > SIZE_MAX)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:2 userInfo:@{ NSLocalizedDescriptionKey: @"Not a valid binary." }];
            goto fail_out;
        }
        
        if(fileStat.st_size == 0)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Binary is empty." }];
            goto fail_out;
        }
        
        /* mapping image */
        NSUInteger length = (NSUInteger)fileStat.st_size;
        void *address = mmap(NULL, length, PROT_READ, MAP_SHARED, fileDescriptor, 0);
        if(address == MAP_FAILED)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Couldn't map binary." }];
            goto fail_out;
        }
        NSData *imageData = [[NSData alloc] initWithBytesNoCopy:address length:length deallocator:^(void *bytes, NSUInteger size) {
            munmap(bytes, size);
        }];
        if(imageData == nil)
        {
            munmap(address, length);
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Out of memory?" }];
            goto fail_out;
        }
        
        /* it is time */
        ELImage *image = [ELImage new];
        if(image == nil)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Out of memory?" }];
            goto fail_out;
        }
        image->_data = imageData;
        
        /*
         * parsing the binary so the other APIs can use it
         * easily.
         */
        const uint8_t *raw = image->_data.bytes;
        memcpy((void*)&image->_header, &raw, sizeof(const ELBinaryHeader*));
        if(image->_header->identity[0] != 0x7F || image->_header->identity[1] != 'E' ||
           image->_header->identity[2] != 'L'  || image->_header->identity[3] != 'F')
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Binary is not an ELF image." }];
            goto fail_out;
        }
        if(image->_header->identity[kELBinaryHeaderIdentityClassIndex] != kELBinaryIdentityClass64 || image->_header->identity[kELBinaryHeaderIdentityDataIndex] != kELBinaryIdentityDataLSB)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Binary is not a 64-bit little-endian ELF." }];
            goto fail_out;
        }
        if(image->_header->type != kELBinaryTypeExecutable &&
           image->_header->type != kELBinaryTypeDynamic)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Binary is not a supported executable ELF." }];
            goto fail_out;
        }
        if(image->_header->phentsize != sizeof(ELBinaryProgramHeader) || image->_header->phnum == 0 ||
           image->_header->phoff > (size_t)fileStat.st_size ||
           (uint64_t)image->_header->phnum * sizeof(ELBinaryProgramHeader) > (size_t)fileStat.st_size - image->_header->phoff)
        {
            outError = [NSError errorWithDomain:@"org.emexlabs.emexloader.elimage" code:3 userInfo:@{ NSLocalizedDescriptionKey: @"Binary had a invalid program header." }];
            goto fail_out;
        }
        
        return image;
    }

fail_out:
    if(error != nil)
    {
        *error = outError;
    }
    return nil;
}

+ (instancetype)imageWithPath:(NSString*)path error:(NSError**)error
{
    return [self imageWithFileHandle:[NSFileHandle fileHandleForReadingAtPath:path] error:error];
}

+ (instancetype)imageWithURL:(NSURL*)url error:(NSError**)error
{
    return [self imageWithFileHandle:[NSFileHandle fileHandleForReadingAtPath:url.path] error:error];
}

- (ELBinaryType)getType
{
    return _header->type;
}

- (ELBinaryMachine)getMachine
{
    switch(_header->machine)
    {
        case kELBinaryMachineEmex64:
            return kELBinaryMachineEmex64;
        case kELBinaryMachineUnknown:
        default:
            return kELBinaryMachineUnknown;
    }
}

- (UInt32)getVersion
{
    return _header->version;
}

- (NSString*)getTypeName
{
    ELBinaryType type = self.type;
    switch(type)
    {
        case kELBinaryTypeExecutable:
            return @"executable";
        case kELBinaryTypeDynamic:
        default:
            return @"dynamic";
    }
}

- (NSString*)getMachineName
{
    ELBinaryMachine machine = self.machine;
    switch(machine)
    {
        case kELBinaryMachineEmex64:
            return @"emex64(e)";
        case kELBinaryMachineUnknown:
        default:
            return @"unknown";
    }
}

- (NSString*)description
{
    return [NSString stringWithFormat:@"{data = %@, header = %p, type = %@, machine = %@, version = %d}", self.data.description, self.header, self.typeName, self.machineName, self.version];
}

@end

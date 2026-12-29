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

#include <stdint.h>
#include <CoreFoundation/CoreFoundation.h>

/*
 * identity provides information about
 * the image that is necessary for validation
 * and loading it.
 */
#define kELBinaryHeaderIdentitySize         16

typedef enum: UInt8 {
    kELBinaryHeaderIdentityClassIndex = 4,
    kELBinaryHeaderIdentityDataIndex =  5,
} ELBinaryHeaderIdentityIndex;

typedef enum: UInt8 {
    kELBinaryIdentityClassNone =    0,
    kELBinaryIdentityClass32 =      1,
    kELBinaryIdentityClass64 =      2,
} ELBinaryIdentityClass;

typedef enum: UInt8 {
    kELBinaryIdentityDataNone =     0,
    kELBinaryIdentityDataLSB =      1,
    kELBinaryIdentityDataMSB =      2,
} ELBinaryIdentityData;

#define R_EMEX64_NONE           0
#define R_EMEX64_64             1
#define R_EMEX64_GLOB_DAT       8
#define R_EMEX64_JUMP_SLOT      9
#define R_EMEX64_RELATIVE       10

#define PT_LOAD                 1
#define PT_DYNAMIC              2
#define PF_X                    1

#define SHT_DYNSYM              11

#define SHN_UNDEF               0
#define SHN_ABS                 0xFFF1

#define STB_LOCAL               0
#define STB_GLOBAL              1
#define STB_WEAK                2

#define DT_NULL                 0
#define DT_NEEDED               1
#define DT_PLTRELSZ             2
#define DT_HASH                 4
#define DT_STRTAB               5
#define DT_SYMTAB               6
#define DT_RELA                 7
#define DT_RELASZ               8
#define DT_RELAENT              9
#define DT_STRSZ                10
#define DT_SYMENT               11
#define DT_INIT                 12
#define DT_FINI                 13
#define DT_RPATH                15
#define DT_PLTREL               20
#define DT_JMPREL               23
#define DT_INIT_ARRAY           25
#define DT_FINI_ARRAY           26
#define DT_INIT_ARRAYSZ         27
#define DT_RUNPATH              29
#define DT_GNU_HASH             0x6ffffef5

#define ELF64_R_SYM(i)          ((uint32_t)((i) >> 32))
#define ELF64_R_TYPE(i)         ((uint32_t)((i) & 0xffffffffUL))
#define ELF64_ST_BIND(i)        ((uint8_t)((i) >> 4))

#define ELF_SYMTAB_MAX_IMAGES   16
#define ELF_SYMTAB_MAX_MANUAL   32

#define E64_NATIVE_MASK         UINT64_C(0xFFFF000000000000)
#define E64_NATIVE_ARM64        UINT64_C(0xAA64000000000000)
#define E64_ADDRESS_MASK        UINT64_C(0x0000FFFFFFFFFFFF)

typedef enum: UInt16 {
    kELBinaryTypeExecutable =   0x2,
    kELBinaryTypeDynamic =      0x3,
} ELBinaryType;

typedef enum: UInt16 {
    kELBinaryMachineEmex64 =    0x0e64,
    kELBinaryMachineUnknown =   0xffff,
} ELBinaryMachine;

typedef struct {
    UInt8 identity[kELBinaryHeaderIdentitySize];
    ELBinaryType type;
    ELBinaryMachine machine;
    UInt32 version;
    UInt64 entry;
    UInt64 phoff;
    UInt64 shoff;
    UInt32 flags;
    UInt16 ehsize;
    UInt16 phentsize;
    UInt16 phnum;
    UInt16 shentsize;
    UInt16 shnum;
    UInt16 shstrndx;
} ELBinaryHeader;

typedef struct {
    UInt32 type;
    UInt32 flags;
    UInt64 offset;
    UInt64 vaddr;
    UInt64 paddr;
    UInt64 filesz;
    UInt64 memsz;
    UInt64 align;
} ELBinaryProgramHeader;

typedef struct {
    UInt32 name;
    UInt32 type;
    UInt64 flags;
    UInt64 addr;
    UInt64 offset;
    UInt64 size;
    UInt32 link;
    UInt32 info;
    UInt64 addralign;
    UInt64 entsize;
} ELBinarySectionHeader;

typedef struct {
    SInt64 tag;
    UInt64 value;
} ELBinaryDynamicSectionEntry;

typedef struct {
    UInt64 offset;
    UInt64 info;
    SInt64 addend;
} ELBinaryRelocationEntry;

typedef struct {
    UInt64 offset;
    UInt64 info;
    SInt64 addend;
} ELBinaryRelocationEntryAddend;

typedef struct {
    UInt32 name;
    UInt8 info;
    UInt8 other;
    UInt16 shndx;
    UInt64 value;
    UInt64 size;
} ELBinarySymbolTableEntry;

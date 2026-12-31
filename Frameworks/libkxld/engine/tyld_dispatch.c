/*
 * SPDX-License-Identifier: AGPL-3.0-or-later
 *
 * Copyright (C) 2026 emexlab
 *
 * This file is part of emex64.
 *
 * emex64 is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Affero General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * emex64 is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Affero General Public License for more details.
 *
 * You should have received a copy of the GNU Affero General Public License
 * along with emex64. If not, see <https://www.gnu.org/licenses/>.
 */

#include "call.h"
#include "mask.h"

extern int tyld_ncall_arm64(uint64_t target, TYLDArbitaryFrame *frame);
extern int tyld_ncall_emex64(uint64_t target, TYLDArbitaryFrame *frame);

int tyld_ecall_arm64(uint64_t target,
                     TYLDArbitaryFrame *frame)
{
    /* no arm64 emulator yet */
    return -1;
}

extern int tyld_ecall_emex64(uint64_t target, TYLDArbitaryFrame *frame);

int tyld_call(TYLDArbitaryFrame *frame)
{
    if(!frame)
    {
        return -1;
    }
    
    TYLDAddressArchFlavour arch = kTYLDAddressArchDecode(frame->target);
    uint64_t target = frame->target & kTYLDAddressPointerMask;
    
    /*
     * a call to 0x0 is mostly
     * never a normal call.
     */
    if(target == 0x0)
    {
        return -1;
    }
    
    /* native calls lol */
    if(arch == kTYLDAddressArchNative)
    {
#if kTYLDAddressArchNative == kTYLDAddressArchARM64
        //return tyld_ncall_arm64(target, frame);
        return -1;
#elif kTYLDAddressArchNative == kTYLDAddressArchEMEX64
        //return tyld_ncall_emex64(target, frame);
        return -1;
#else
        return -1;
#endif /* kTYLDAddressArchNative == kTYLDAddressArchARM64 */
    }
    
    switch(arch)
    {
        case kTYLDAddressArchARM64:
            return tyld_ecall_arm64(target, frame);
        case kTYLDAddressArchEmex64:
            return tyld_ecall_emex64(target, frame);
        default:
            return -1;
    }
}

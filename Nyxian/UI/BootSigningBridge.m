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

#import <LindChain/Utils/NXBootCertificate.h>
#import <LindChain/ProcEnvironment/LiveContainer/LCUtils.h>
#import <LindChain/Utils/NXBootLockdown.h>

#if NX_ROM_BOOTLOADER

NX_BOOT_ONLY NSData *NXBootSigningCertificateData(void)
{
    return LCUtils.certificateData;
}

NX_BOOT_ONLY NSString *NXBootSigningCertificatePassword(void)
{
    return LCUtils.certificatePassword;
}

NX_BOOT_ONLY NSData *NXBootSigningProfileData(void)
{
    return LCUtils.profileData;
}

NX_BOOT_ONLY void NXBootSigningSetCredential(NSData *data,
                                             NSString *password)
{
    LCUtils.certificateData = data;
    LCUtils.certificatePassword = password;
}

#endif /* NX_ROM_BOOTLOADER */

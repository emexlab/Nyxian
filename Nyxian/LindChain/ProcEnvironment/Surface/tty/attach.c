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

#include <LindChain/ProcEnvironment/Surface/tty/attach.h>

boolean_t tty_proc_event_handler(kobject_event_mask_t mask,
                                 uint64_t value,
                                 kobject_event_subscription_t event_subscription)
{
    switch(mask)
    {
        case KOBJECT_EVENT_DEINIT:
        {
            return TRUE;
        }
        case KOBJECT_EVENT_UNREGISTER:
        {
            ksurface_tty_t *tty = (ksurface_tty_t*)(event_subscription->ctx);
            kobject_release(tty);
            return TRUE;
        }
        default:
            return FALSE;
    }
}

kern_return_t tty_hold_proc(ksurface_proc_t *proc,
                            ksurface_tty_t *tty)
{
    if(kobject_retain(proc) != MK_SUCCESS)
    {
        return KERN_FAILURE;
    }
    
    kern_return_t kr = kobject_event_register(proc, 0, tty_proc_event_handler, tty, NULL);
    kobject_release(proc);
    return kr;
}

kern_return_t tty_attach_proc(ksurface_proc_t *proc,
                              ksurface_tty_t *tty)
{
    kern_return_t kr = tty_hold_proc(proc, tty);
    if(kr != KERN_SUCCESS)
    {
        return kr;
    }
    
    pid_t sid;
    pid_t pgid;
    
    kobject_wrlock(proc);
    sid = proc_getsid(proc);
    pgid = proc_getpgid(proc);
    proc->bsd.kp_proc.p_flag |= P_CONTROLT;
    proc->bsd.kp_eproc.e_tpgid = pgid;
    kobject_unlock(proc);
    
    kobject_wrlock(tty);
    tty->sid = sid;
    tty->pgrp = pgid;
    kobject_unlock(tty);
    
    return KERN_SUCCESS;
}

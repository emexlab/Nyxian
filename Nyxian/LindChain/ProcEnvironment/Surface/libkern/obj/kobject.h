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

#include <LindChain/ProcEnvironment/Surface/libkern/obj/defs.h>
#include <LindChain/ProcEnvironment/Surface/lock.h>
#include <mach/mach.h>

/*
 * limited, because otherwise a attacker could abuse this
 * to exhaust kernel memory insanely fast!
 */
#define KVOBJECT_EVENT_MAX 128

/* main event handler helpers */
#define DEFINE_KOBJECT_MAIN_EVENT_HANDLER(name) int64_t kobject_event_handler_##name##_main(kvobject_t **kvarr, kvobject_event_type_t type, uint64_t value)
#define GET_KOBJECT_MAIN_EVENT_HANDLER(name) kobject_event_handler_##name##_main

/*
 * allocates a new kernel object using the main handler
 * of said object.
 *
 * memory is owned by the kernel object API, that means it's
 * lifetime is controlled by calling kobject_retain and
 * kobject_release on it.
 */
void *kobject_allocate(kvobject_main_event_handler_t handler);

/*
 * allocates a new snapshot from a existing kernel object
 * using the option choosen, the option affects the object
 * passed even if the snapshot allocation it self failed,
 * this API may change in the future tho by introducing flags.
 * im creative! =3
 *
 * memory is owned by the kernel object API, that means it's
 * lifetime is controlled by calling kobject_retain and
 * kobject_release on it.
 *
 * some object's may not support being snapshotted. so sometimes
 * this API can return NULL or panic the kernel.
 */
void *kobject_snapshot_allocate(void *object, kvobject_snapshot_options_t option);

/*
 * copies a existing kernel object into new backing memory
 * and makes it a independent copy of the same base object
 * but having it's own object lifecycle.
 *
 * memory is owned by the kernel object API, that means it's
 * lifetime is controlled by calling kobject_retain and
 * kobject_release on it.
 *
 * some object's may not support being copied. so sometimes
 * this API can return NULL or panic the kernel.
 */
void *kobject_copy(void *object);

/* returns the size of a existing kernel object */
vm_size_t kobject_size(void *object);

/*
 * returns the size of a kernel object based on
 * a handler.
 */
vm_size_t kobject_size_with_main_handler(kvobject_main_event_handler_t handler);

/*
 * snapshots a kernel object into memory you own.
 *
 * TODO: use mk_return_t in the future
 */
boolean_t kobject_snapshot_allocate_at_ptr(void *dst, void *object, kvobject_snapshot_options_t option);

/*
 * enters kernel object as reader and locks
 * it's read lock, please under no condition
 * ever write to a kernel object while not
 * holding a write lock.
 */
static inline void kobject_rdlock(void *object)
{
    PTHREAD_RWLOCK_DEBUG_IMP_RDLOCK(&(((kvobject_t *)object)->rwlock));
}

/*
 * enters kernel object as writer and locks
 * it's write lock.
 */
static inline void kobject_wrlock(void *object)
{
    PTHREAD_RWLOCK_DEBUG_IMP_WRLOCK(&(((kvobject_t *)object)->rwlock));
}

/*
 * unlocks what ever lock you hold rn, doesn't
 * matter if it is read or write lock.
 */
static inline void kobject_unlock(void *object)
{
    PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(((kvobject_t *)object)->rwlock));
}

/*
 * retains a existing kernel object and returns
 * TRUE on succession.
 *
 * TODO: use mk_return_t in the future
 */
boolean_t kobject_retain(void *object);

/*
 * invalidates a existing kernel object, invalidated
 * kernel objects cannot be retained, only released
 * this API exists since invalidated kernel objects
 * are kernel objects that are not needed anymore
 * for the current state the kernel is in.
 */
void kobject_invalidate(void *object);

/*
 * releases a existing kernel object. on failure it
 * panics the kernel since releasing can in kernel
 * logical thinking never fail. AND IT SHALL NEVER
 * FAIL. If it does, then mate... you messed up.
 */
void kobject_release(void *object);

/*
 * registers a event into a kernel object, which
 * means a API can subscribe to the events
 * happening to a kernel object and act uppon them.
 *
 * TODO: use mk_return_t in the future
 */
kern_return_t kobject_event_register(void *object, kvobject_event_type_t mask, kvobject_event_handler_t handler, void *context, kvobject_event_t **event);

/*
 * triggers a event on a kernel object, notifies
 * all subscribed handlers and the main handler
 * ofc. they all get the notification and act
 * uppon it.
 */
void kobject_event_trigger(void *object, kvobject_event_type_t mask, uint64_t value);

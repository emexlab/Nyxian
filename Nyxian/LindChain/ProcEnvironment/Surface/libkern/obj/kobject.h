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

#include <stdint.h>
#include <pthread.h>
#include <mach/mach.h>
#include <LindChain/ProcEnvironment/Surface/lock.h>
#include <LindChain/ProcEnvironment/Surface/libkern/mk_return.h>

/*
 * limited, because otherwise a attacker could abuse this
 * to exhaust kernel memory insanely fast!
 */
#define KOBJECT_EVENT_SUBSCRIPTION_MAX  128

/* main event handler helpers */
#define DEFINE_KOBJECT_MAIN_EVENT_HANDLER(name) int64_t kobject_main_event_handler_##name(kobject_t *koarr, kobject_event_mask_t mask, uint64_t value)
#define GET_KOBJECT_MAIN_EVENT_HANDLER(name) kobject_main_event_handler_##name

/* type delcarations */
typedef natural_t kobject_base_type_t;
typedef natural_t kobject_state_t;
typedef natural_t kobject_snapshot_flavour_t;
typedef uint64_t kobject_event_mask_t;

/* kobject_base_type_t */
#define KOBJECT_BASE_TYPE_OBJECT                        ((kobject_base_type_t)0x0000)
#define KOBJECT_BASE_TYPE_SNAPSHOT                      ((kobject_base_type_t)0x0001)

/* kobject_state_t */
#define KOBJECT_STATE_NORMAL                            ((kobject_state_t)0x0000)
#define KOBJECT_STATE_INVALID                           ((kobject_state_t)0x0001)

/* kobject_snapshot_flavour_t */
#define KOBJECT_SNAPSHOT_FLAVOUR_STATIC                 ((kobject_snapshot_flavour_t)0x0000)
#define KOBJECT_SNAPSHOT_FLAVOUR_REFERENCED             ((kobject_snapshot_flavour_t)0x0001)
#define KOBJECT_SNAPSHOT_FLAVOUR_CONSUME_REFERENCED     ((kobject_snapshot_flavour_t)0x0002)

/* kobject_event_mask_t */
#define KOBJECT_EVENT_NONE                              ((kobject_event_mask_t)0x0000)
#define KOBJECT_EVENT_INIT                              ((kobject_event_mask_t)0x0001)
#define KOBJECT_EVENT_DEINIT                            ((kobject_event_mask_t)0x0002)
#define KOBJECT_EVENT_COPY                              ((kobject_event_mask_t)0x0004)
#define KOBJECT_EVENT_SNAPSHOT                          ((kobject_event_mask_t)0x0008)
#define KOBJECT_EVENT_INVALIDATE                        ((kobject_event_mask_t)0x0010)
#define KOBJECT_EVENT_UNREGISTER                        ((kobject_event_mask_t)0x0020)

/* predeclares for the fn types */
typedef struct kobject_header *kobject_t;
typedef struct kobject_event_subscription *kobject_event_subscription_t;

/* function types */
typedef int64_t (*kobject_main_event_handler_t)(struct kobject_header **koarr, kobject_event_mask_t mask, uint64_t value);
typedef boolean_t (*kobject_event_handler_t)(kobject_event_mask_t mask, uint64_t value, struct kobject_event_subscription *event_subscription);

/*
 * a kernel object event subscription is a
 * subscription to the event's triggered by
 * kobject_event_trigger and created by
 * kobject_event_register.
 */
struct kobject_event_subscription {
    /* linked list stuff */
    kobject_event_subscription_t previous;
    kobject_event_subscription_t next;
    
    /* kernel object that this event subscribes to */
    kobject_t owner;
    
    /*
     * handler of this event subscription gets the
     * notifications of the kernel objects triggers.
     */
    kobject_event_handler_t handler;
    
    /*
     * this is to what this subscription subscribes
     * to.
     */
    kobject_event_mask_t mask;
    
    /*
     * marks when no one else can trigger this event
     */
    pthread_mutex_t in_use;
    
    /*
     * pointer to payload.
     *
     * TODO: if heap allocated, deallocate it on unregistration
     */
    void *ctx;
};

/*
 * a kernel object is a kernel managed object
 * representing kernel resources which have
 * efficiently handled lifecycles.
 */
typedef struct kobject_header {
    /* type of object */
    kobject_base_type_t base_type;
    boolean_t memory_is_owned;
    
    /*
     * reference count of an object if
     * it hits zero it will release
     * automatically.
     */
    _Atomic integer_t refcount;
    
    /*
     * the object state value marks a
     * object as effectively useless if its state
     * is invalid, any new retains will fail cuz it
     * doesnt matter anymore what a kernel operation
     * might wanna do with this object as its literally
     * marked as not useful anymore.
     */
    _Atomic kobject_state_t state;
    
    /* state handler for each object */
    kobject_main_event_handler_t main_handler;
    
    /* event subscription's */
    pthread_rwlock_t event_subscription_rwlock;
    natural_t event_subscription_count;
    kobject_event_subscription_t event_subscription;    /* first event subscription */
    
    /*
     * main read-write lock of this structure,
     * mainly used when modifying kcproc.
     */
    pthread_rwlock_t rwlock;
    
    /* reference back to original (for snapshot) */
    kobject_t orig;
} kobject_header_t;

/*
 * allocates a new kernel object using the main handler
 * of said object.
 *
 * memory is owned by the kernel object API, that means it's
 * lifetime is controlled by calling kobject_retain and
 * kobject_release on it.
 */
mk_return_t kobject_allocate(void *object_ptr, kobject_main_event_handler_t handler);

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
mk_return_t kobject_snapshot_allocate(void *object_ptr, void *object, kobject_snapshot_flavour_t flavour);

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
mk_return_t kobject_copy(void *object_ptr, void *object);

/* returns the size of a existing kernel object */
mk_return_t kobject_size(vm_size_t *size, void *object);

/*
 * returns the size of a kernel object based on
 * a handler.
 */
mk_return_t kobject_size_with_main_handler(vm_size_t *size, kobject_main_event_handler_t handler);

/*
 * snapshots a kernel object into memory you own.
 *
 * TODO: use mk_return_t in the future
 */
mk_return_t kobject_snapshot_allocate_at_ptr(void *dst, void *object, kobject_snapshot_flavour_t flavour);

/*
 * enters kernel object as reader and locks
 * it's read lock, please under no condition
 * ever write to a kernel object while not
 * holding a write lock.
 */
static inline void kobject_rdlock(void *object)
{
    PTHREAD_RWLOCK_DEBUG_IMP_RDLOCK(&(((kobject_t)object)->rwlock));
}

/*
 * enters kernel object as writer and locks
 * it's write lock.
 */
static inline void kobject_wrlock(void *object)
{
    PTHREAD_RWLOCK_DEBUG_IMP_WRLOCK(&(((kobject_t)object)->rwlock));
}

/*
 * unlocks what ever lock you hold rn, doesn't
 * matter if it is read or write lock.
 */
static inline void kobject_unlock(void *object)
{
    PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(((kobject_t)object)->rwlock));
}

/*
 * retains a existing kernel object and returns
 * TRUE on succession.
 *
 * TODO: use mk_return_t in the future
 */
mk_return_t kobject_retain(void *object);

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
mk_return_t kobject_event_register(void *object, kobject_event_mask_t mask, kobject_event_handler_t handler, void *context, kobject_event_subscription_t *event_subscription);

/*
 * triggers a event on a kernel object, notifies
 * all subscribed handlers and the main handler
 * ofc. they all get the notification and act
 * uppon it.
 */
mk_return_t kobject_event_trigger(void *object, kobject_event_mask_t mask, uint64_t value);

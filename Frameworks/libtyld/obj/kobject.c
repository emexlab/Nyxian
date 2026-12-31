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

#include <stdio.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>
#include <assert.h>
#include <dlfcn.h>
#include "kobject.h"

static inline boolean_t __kobject_init(kobject_main_event_handler_t handler,
                                       kobject_base_type_t base_type,
                                       kobject_t object)
{
    /* setting up kvobject for usage */
    object->refcount = 1;                          /* starting as retained for the caller, cuz the caller gets one reference */
    object->base_type = base_type;
    object->state = KOBJECT_STATE_NORMAL;
    object->main_handler = handler;
    
    /* only normal objects get those locks */
    if(base_type != KOBJECT_BASE_TYPE_SNAPSHOT)
    {
        /* safely initializing both locks */
        object->lock = OS_UNFAIR_LOCK_INIT;
        object->event_subscription_lock = OS_UNFAIR_LOCK_INIT;
    }
    
    return TRUE;
}

static inline kobject_t __kobject_allocate(kobject_main_event_handler_t handler,
                                           kobject_base_type_t base_type)
{
    /* get object size first */
    size_t size = (size_t)handler(NULL, KOBJECT_EVENT_INIT, 0);
    
    /*
     * first we gotta check if the size
     * claimed by the handler is atleast
     * the size of an kernel object header
     * as that is mandatory.
     */
    if(size < sizeof(kobject_header_t))
    {
        return NULL;
    }
    
    /*
     * allocating brand new kernel object
     * mhhhh yummmy >~<
     */
    kobject_t object_new = calloc(1, size);
    if(object_new == NULL)
    {
        return NULL;
    }
    
    if(!__kobject_init(handler, base_type, object_new))
    {
        free(object_new);
        return NULL;
    }
    
    /* allocated by the kernel object runtime! ^.^ */
    object_new->memory_is_owned = TRUE;
    
    return object_new;
}

kern_return_t kobject_allocate(void *object_ptr,
                               kobject_main_event_handler_t handler)
{
    if(handler == NULL || object_ptr == NULL)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    kobject_t object_new = __kobject_allocate(handler, KOBJECT_BASE_TYPE_OBJECT);
    if(object_new == NULL)
    {
        return KERN_NO_SPACE;
    }
    
    /* checking init handler and executing if nonnull */
    if(object_new->main_handler(&object_new, KOBJECT_EVENT_INIT, 0) != 0)
    {
        free(object_new);
        return KERN_FAILURE;
    }
    
    /* exporting the object >.< */
    *((kobject_t*)object_ptr) = object_new;
    
    return KERN_SUCCESS;
}

kern_return_t kobject_snapshot_allocate(void *object_ptr,
                                        void *ptr,
                                        kobject_snapshot_flavour_t flavour)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    kobject_t snapshot_new = NULL;
    if(object == NULL || object->base_type != KOBJECT_BASE_TYPE_OBJECT || object->main_handler == NULL)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    /*
     * we need to retain the object to snapshot
     * since it was like that prior xD, need
     * to think about old implementations.
     */
    kern_return_t mkr;
    if(kobject_retain(object) != KERN_SUCCESS)
    {
        mkr = KERN_FAILURE;
        goto out_fail;
    }
    
    /* self explainatory */
    kobject_rdlock(object);
    
    /*
     * the moment we need a new object, yk
     * backing memory for the snapshot object.
     */
    snapshot_new = __kobject_allocate(object->main_handler, KOBJECT_BASE_TYPE_SNAPSHOT);
    if(snapshot_new == NULL)
    {
        mkr = KERN_RESOURCE_SHORTAGE;
        goto out_unlock;
    }
    
    /* set orig pointer in snapshot if applicable */
    if(flavour == KOBJECT_SNAPSHOT_FLAVOUR_REFERENCED ||
       flavour == KOBJECT_SNAPSHOT_FLAVOUR_CONSUME_REFERENCED)
    {
        snapshot_new->orig = object;
    }
    
    /*
     * the main handler of the kernel object is
     * responsible to handle snapshotting, we don't
     * know how the object looks like.
     */
    kobject_t koarr[2] = { snapshot_new, object };
    if(snapshot_new->main_handler(koarr, KOBJECT_EVENT_SNAPSHOT, 0) != 0)
    {
        free(snapshot_new);
        snapshot_new = NULL;
    }
    
    /* exporting the object */
    *((kobject_t*)object_ptr) = snapshot_new;
    mkr = KERN_SUCCESS;
    
out_unlock:
    kobject_unlock(object);
out_fail:
    /* release object if applicable */
    if(flavour == KOBJECT_SNAPSHOT_FLAVOUR_STATIC ||
       flavour == KOBJECT_SNAPSHOT_FLAVOUR_CONSUME_REFERENCED)
    {
        kobject_release(object);
    }
    
    return mkr;
}

kern_return_t kobject_copy(void *object_ptr,
                         void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    if(object == NULL || object->base_type != KOBJECT_BASE_TYPE_OBJECT || object->main_handler == NULL)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    /* self explainatory */
    kobject_rdlock(object);
    
    /*
     * allocating the empty object to copy into later
     * which is very important.
     */
    kobject_t object_new = __kobject_allocate(object->main_handler, KOBJECT_BASE_TYPE_OBJECT);
    if(object_new == NULL)
    {
        kobject_unlock(object);
        return KERN_RESOURCE_SHORTAGE;
    }
    
    /*
     * the copy is done by the main handler
     * since the runtime doesn't know nor understands
     * the objects contents.
     */
    kobject_t koarr[2] = { object_new, object };
    if(object_new->main_handler(koarr, KOBJECT_EVENT_COPY, 0) != 0)
    {
        kobject_unlock(object);
        free(object_new);
        return KERN_FAILURE;
    }
    
    kobject_unlock(object);
    *((kobject_t*)object_ptr) = object_new;
    return KERN_SUCCESS;
}

kern_return_t kobject_size(vm_size_t *size,
                           void *ptr)
{
    kobject_t object = ptr;
    if(size == NULL || object == NULL)
    {
        return KERN_INVALID_ARGUMENT;
    }
    *size = (vm_size_t)object->main_handler(NULL, KOBJECT_EVENT_INIT, 0);
    return KERN_SUCCESS;
}

kern_return_t kobject_size_with_main_handler(vm_size_t *size,
                                             kobject_main_event_handler_t handler)
{
    if(size == NULL || handler == NULL)
    {
        return KERN_INVALID_ARGUMENT;
    }

    *size = (vm_size_t)handler(NULL, KOBJECT_EVENT_INIT, 0);
    return KERN_SUCCESS;
}

kern_return_t kobject_snapshot_allocate_at_ptr(void *dst,
                                               void *ptr,
                                               kobject_snapshot_flavour_t flavour)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    assert(object != NULL && object->base_type == KOBJECT_BASE_TYPE_OBJECT && object->main_handler != NULL);
    
    /* lets go freaks >~< */
    kern_return_t mkr;
    if(kobject_retain(object) != KERN_SUCCESS)
    {
        mkr = KERN_FAILURE;
        goto out_release;
    }
    
    /* self explainatory */
    kobject_rdlock(object);
    
    /*
     * zero out buffer (like calloc) to not leave any leftovers
     * and because of the assumption that memory is always nullified.
     * that my friends is the exact reason why we call bzero lol.
     */
    bzero(dst, (size_t)object->main_handler(NULL, KOBJECT_EVENT_INIT, 0));
    if(!__kobject_init(object->main_handler, KOBJECT_BASE_TYPE_SNAPSHOT, (kobject_t)dst))
    {
        /* didn't initialize :c */
        mkr = KERN_FAILURE;
        goto out_unlock;
    }
    
    /* set orig pointer if applicable */
    if(flavour == KOBJECT_SNAPSHOT_FLAVOUR_REFERENCED ||
       flavour == KOBJECT_SNAPSHOT_FLAVOUR_CONSUME_REFERENCED)
    {
        ((kobject_t)dst)->orig = object;
    }
    
    /* preparing stack array */
    kobject_t koarr[2] = { (kobject_t)dst, object };
    if(((kobject_t)object)->main_handler(koarr, KOBJECT_EVENT_SNAPSHOT, 0) != 0)
    {
        mkr = KERN_FAILURE;
        goto out_unlock;
    }
    
    /* yay =3 */
    mkr = KERN_SUCCESS;
    
out_unlock:
    kobject_unlock(object);
out_release:
    /* release object if applicable */
    if(flavour == KOBJECT_SNAPSHOT_FLAVOUR_STATIC ||
       flavour == KOBJECT_SNAPSHOT_FLAVOUR_CONSUME_REFERENCED)
    {
        kobject_release(object);
    }
    
    return mkr;
}

[[noreturn]] static inline void kpanic(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    __builtin_trap();
}

kern_return_t kobject_retain(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    if(object == NULL)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    /*
     * if this is false it means a kernel object not
     * backed by our reference counting was attempted
     * to release which shall never happen.
     *
     * TODO: check shall be in
     */
    if(!object->memory_is_owned)
    {
        kpanic("kernel object with type %d was attempted to retain while unowned", object->base_type);
    }
    
    /* performing retain if valid */
    for(;;)
    {
        /*
         * getting current reference count and
         * checking if this object can be retained.
         */
        int current = atomic_load(&object->refcount);
        if(current <= 0 || (atomic_load(&object->state) == KOBJECT_STATE_INVALID))
        {
            return KERN_NO_ACCESS;
        }
        
        /* retaining object */
        if(atomic_compare_exchange_weak(&object->refcount, &current, current + 1))
        {
            if(atomic_load(&object->state) == KOBJECT_STATE_INVALID)
            {
                /*
                 * rollback using release logic since object is
                 * invalid and we learned a invalid kernel object
                 * has no need.
                 */
                kobject_release(object);
                return KERN_NO_ACCESS;
            }
            
            return KERN_SUCCESS;
        }
    }
}

void kobject_invalidate(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    assert(object != NULL);
    
    /* notifying everything subscribed */
    kobject_event_trigger(object, KOBJECT_EVENT_INVALIDATE, 0);
    
    /* now it is useless from now on */
    atomic_store(&(object->state), KOBJECT_STATE_INVALID);
}

void kobject_release(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    assert(object != NULL);
    
    /* releasing and trying to get the old reference count */
    int old_refcount = atomic_fetch_sub(&object->refcount, 1);
    if(old_refcount == 1)
    {
        kobject_event_trigger(object, KOBJECT_EVENT_DEINIT, 0);
        
        /* only a normal object has these locks */
        switch(object->base_type)
        {
            case KOBJECT_BASE_TYPE_OBJECT:
                break;
            case KOBJECT_BASE_TYPE_SNAPSHOT:
                if(object->orig != NULL)
                {
                    kobject_release(object->orig);
                }
                break;
            default:
                kpanic("unknown kernel object type(%d) got deinitilized", object->base_type);
                break;
        }
    }
    else if(old_refcount <= 0)
    {
        Dl_info info;
        dladdr(object->main_handler, &info);
        
        /*
         * happens on reference underflow, by design a
         * panic cuz this never happens legitimately
         */
        kpanic("reference underflow on kernel object @ %p with main event handler @ %p (%s)", object, info.dli_fbase, info.dli_fname);
    }
}

kern_return_t kobject_event_register(void *ptr,
                                     kobject_event_mask_t mask,
                                     kobject_event_handler_t handler,
                                     void *context,
                                     kobject_event_subscription_t *event_subscription)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    if(object == NULL || handler == NULL || object->base_type == KOBJECT_BASE_TYPE_SNAPSHOT)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    /* find last event */
    os_unfair_lock_lock(&object->event_subscription_lock);
    if(object->event_subscription_count >= KOBJECT_EVENT_SUBSCRIPTION_MAX)
    {
        os_unfair_lock_unlock(&object->event_subscription_lock);
        return KERN_NO_SPACE;
    }
    
    /* allocating new event subscription */
    kobject_event_subscription_t event_subscription_new = malloc(sizeof(struct kobject_event_subscription));
    if(event_subscription_new == NULL)
    {
        os_unfair_lock_unlock(&object->event_subscription_lock);
        return KERN_RESOURCE_SHORTAGE;
    }
    
    /* setting mutex */
    event_subscription_new->in_use = OS_UNFAIR_LOCK_INIT;
    
    /* setting properties */
    event_subscription_new->previous = NULL;
    event_subscription_new->next = object->event_subscription;
    event_subscription_new->owner = object;
    event_subscription_new->handler = handler;
    event_subscription_new->ctx = context;
    event_subscription_new->mask = mask;
    
    /* now insert new event as the first event (faster) */
    if(object->event_subscription != NULL)
    {
        object->event_subscription->previous = event_subscription_new;
    }
    object->event_subscription = event_subscription_new;
    object->event_subscription_count++;
    
    os_unfair_lock_unlock(&object->event_subscription_lock);
    
    /* if event back pointer is givven, set it */
    if(event_subscription != NULL)
    {
        *event_subscription = event_subscription_new;
    }
    
    return KERN_SUCCESS;
}

kern_return_t kobject_event_trigger(void *ptr,
                                    kobject_event_mask_t mask,
                                    uint64_t value)
{
    /* the boring checks, that tho make sure it runs */
    kobject_t object = ptr;
    if(object == NULL || (mask & (KOBJECT_EVENT_COPY | KOBJECT_EVENT_UNREGISTER)) != 0 || object->base_type != KOBJECT_BASE_TYPE_OBJECT)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    /* the main event handler shall always be called */
    object->main_handler(&object, mask, 0);
    
    os_unfair_lock_lock(&object->event_subscription_lock);
    
    /*
     * execute all events in the chain and remove
     * events that wanna be removed(return true).
     */
    kobject_event_subscription_t last = object->event_subscription;
    while(last != NULL)
    {
        /* pointer to current event */
        kobject_event_subscription_t current = last;
        last = current->next;
        
        if((current->mask & KOBJECT_EVENT_DEINIT) != KOBJECT_EVENT_DEINIT && (current->mask & mask) != mask)
        {
            continue;
        }
        
        if(!os_unfair_lock_trylock(&(current->in_use)))
        {
            continue;
        }
        
        /* unlocking again to allow recurse */
        bool will_remove = current->handler(mask, value, current);
        if(will_remove || (current->mask & KOBJECT_EVENT_DEINIT) == KOBJECT_EVENT_DEINIT)
        {
            /* triggering unregistration event */
            current->handler(KOBJECT_EVENT_UNREGISTER, 0, current);
            
            /* relinking previous and next */
            if(current->next != NULL)
            {
                current->next->previous = current->previous;
            }
            
            if(current->previous != NULL)
            {
                current->previous->next = current->next;
            }
            else
            {
                current->owner->event_subscription = current->next;
            }
            
            /* removing event */
            object->event_subscription_count--;
            os_unfair_lock_unlock(&current->in_use);
            free(current);
        }
        else
        {
            os_unfair_lock_unlock(&current->in_use);
        }
    }
    
    os_unfair_lock_unlock(&object->event_subscription_lock);
    
    return KERN_SUCCESS;
}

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

#include <LindChain/ProcEnvironment/Surface/libkern/obj/kobject.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <dlfcn.h>

static inline boolean_t __kobject_init(kvobject_main_event_handler_t handler,
                                       kvobject_base_type_t base_type,
                                       kvobject_t *kvo)
{
    /* setting up kvobject for usage */
    kvo->refcount = 1;                          /* starting as retained for the caller, cuz the caller gets one reference */
    kvo->base_type = base_type;
    kvo->state = kvObjStateNormal;
    kvo->main_handler = handler;
    
    /* only normal objects get those locks */
    if(base_type != kvObjBaseTypeObjectSnapshot)
    {
        /* safely initializing both locks */
        if(pthread_rwlock_init(&(kvo->rwlock), NULL) != 0)
        {
            return FALSE;
        }
        
        if(pthread_rwlock_init(&(kvo->event_rwlock), NULL) != 0)
        {
            pthread_rwlock_destroy(&(kvo->rwlock));
            return FALSE;
        }
    }
    
    return TRUE;
}

static inline kvobject_t *__kobject_allocate(kvobject_main_event_handler_t handler,
                                             kvobject_base_type_t base_type)
{
    /* get object size first */
    size_t size = (size_t)handler(NULL, kvObjEventInit, 0);
    
    /*
     * first we gotta check if the size
     * is atleast the size of an kvobject
     */
    assert(size >= sizeof(kvobject_t));
    
    /* allocating brand new kvobject */
    kvobject_t *kvo = calloc(1, size);
    if(kvo == NULL)
    {
        return NULL;
    }
    
    if(!__kobject_init(handler, base_type, kvo))
    {
        free(kvo);
        return NULL;
    }
    
    /* allocated by my runtime ^^ */
    kvo->memory_is_owned = TRUE;
    
    return kvo;
}

void *kobject_allocate(kvobject_main_event_handler_t handler)
{
    assert(handler != NULL);
    
    kvobject_t *object_new = __kobject_allocate(handler, kvObjBaseTypeObject);
    if(object_new == NULL)
    {
        return NULL;
    }
    
    /* checking init handler and executing if nonnull */
    if(object_new->main_handler(&object_new, kvObjEventInit, 0) != 0)
    {
        pthread_rwlock_destroy(&(object_new->rwlock));
        pthread_rwlock_destroy(&(object_new->event_rwlock));
        free(object_new);
        return NULL;
    }
    
    /* returning da object */
    return object_new;
}

void *kobject_snapshot_allocate(void *ptr,
                                kvobject_snapshot_options_t option)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    kvobject_t *snapshot_new = NULL;
    assert(object != NULL && object->base_type == kvObjBaseTypeObject && object->main_handler != NULL);
    
    /*
     * we need to retain the object to snapshot
     * since it was like that prior xD, need
     * to think about old implementations.
     */
    if(!kobject_retain(object))
    {
        goto out_fail;
    }
    
    /* self explainatory */
    kobject_rdlock(object);
    
    /*
     * the moment we need a new object, yk
     * backing memory for the snapshot object.
     */
    snapshot_new = __kobject_allocate(object->main_handler, kvObjBaseTypeObjectSnapshot);
    if(snapshot_new == NULL)
    {
        goto out_unlock;
    }
    
    /* set orig pointer in snapshot if applicable */
    if(option == kvObjSnapReferenced ||
       option == kvObjSnapConsumeReference)
    {
        snapshot_new->orig = object;
    }
    
    /* preparing stack array */
    kvobject_t *kvoarr[2] = { snapshot_new, object };
    if(snapshot_new->main_handler(kvoarr, kvObjEventSnapshot, 0) != 0)
    {
        free(snapshot_new);
        snapshot_new = NULL;
    }
    
out_unlock:
    kobject_unlock(object);
out_fail:
    /* release object if applicable */
    if(option == kvObjSnapStatic ||
       option == kvObjSnapConsumeReference)
    {
        kobject_release(object);
    }
    
    return snapshot_new;
}

void *kobject_copy(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    assert(object != NULL && object->base_type == kvObjBaseTypeObject && object->main_handler != NULL);
    
    /* self explainatory */
    kobject_rdlock(object);
    
    /*
     * allocating the empty object to copy into later
     * which is very important.
     */
    kvobject_t *object_new = __kobject_allocate(object->main_handler, kvObjBaseTypeObject);
    if(object_new == NULL)
    {
        goto out_unlock;
    }
    
    /*
     * the copy is done by the main handler
     * since the runtime doesn't know nor understands
     * the objects contents.
     */
    kvobject_t *kvoarr[2] = { object_new, object };
    if(object_new->main_handler(kvoarr, kvObjEventCopy, 0) != 0)
    {
        pthread_rwlock_destroy(&(object_new->rwlock));
        pthread_rwlock_destroy(&(object_new->event_rwlock));
        free(object_new);
        object_new = NULL;
    }
    
out_unlock:
    kobject_unlock(object_new);
    return object_new;
}

vm_size_t kobject_size(void *ptr)
{
    kvobject_t *object = ptr;
    return (vm_size_t)object->main_handler(NULL, kvObjEventInit, 0);
}

vm_size_t kobject_size_with_main_handler(kvobject_main_event_handler_t handler)
{
    assert(handler != NULL);
    return (vm_size_t)handler(NULL, kvObjEventInit, 0);
}

boolean_t kobject_snapshot_allocate_at_ptr(void *dst,
                                           void *ptr,
                                           kvobject_snapshot_options_t option)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    assert(object != NULL && object->base_type == kvObjBaseTypeObject && object->main_handler != NULL);
    
    /* lets go freaks >~< */
    boolean_t did_succeed = FALSE;
    if(!kobject_retain(object))
    {
        goto out_release;
    }
    
    /* self explainatory */
    kobject_rdlock(object);
    
    /*
     * zero out buffer (like calloc) to not leave any leftovers
     * and because of the assumption that memory is always nullified.
     * that my friends is the exact reason why we call bzero lol.
     */
    bzero(dst, (size_t)object->main_handler(NULL, kvObjEventInit, 0));
    if(!__kobject_init(object->main_handler, kvObjBaseTypeObjectSnapshot, (kvobject_t*)dst))
    {
        /* didnt initialize :c */
        goto out_unlock;
    }
    
    /* set orig pointer if applicable */
    if(option == kvObjSnapReferenced ||
       option == kvObjSnapConsumeReference)
    {
        ((kvobject_t*)dst)->orig = object;
    }
    
    /* preparing stack array */
    kvobject_t *kvoarr[2] = { (kvobject_t*)dst, object };
    did_succeed = ((kvobject_t*)object)->main_handler(kvoarr, kvObjEventSnapshot, 0) == 0;
    
out_unlock:
    kobject_unlock(object);
out_release:
    /* release object if applicable */
    if(option == kvObjSnapStatic ||
       option == kvObjSnapConsumeReference)
    {
        kobject_release(object);
    }
    
    return did_succeed;
}

boolean_t kobject_retain(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    assert(object != NULL);
    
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
        if(current <= 0 || (atomic_load(&object->state) == kvObjStateInvalid))
        {
            return FALSE;
        }
        
        /* retaining object */
        if(atomic_compare_exchange_weak(&object->refcount, &current, current + 1))
        {
            if(atomic_load(&object->state) == kvObjStateInvalid)
            {
                /*
                 * rollback using release logic since object is
                 * invalid and we learned a invalid kernel object
                 * has no need.
                 */
                kobject_release(object);
                return FALSE;
            }
            
            return TRUE;
        }
    }
}

void kobject_invalidate(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    assert(object != NULL);
    
    /* notifying everything subscribed */
    kobject_event_trigger(object, kvObjEventInvalidate, 0);
    
    /* now it is useless from now on */
    atomic_store(&(object->state), kvObjStateInvalid);
}

void kobject_release(void *ptr)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    assert(object != NULL);
    
    /* releasing and trying to get the old reference count */
    int old_refcount = atomic_fetch_sub(&object->refcount, 1);
    if(old_refcount == 1)
    {
        kobject_event_trigger(object, kvObjEventDeinit, 0);
        
        /* only a normal object has these locks */
        switch(object->base_type)
        {
            case kvObjBaseTypeObject:
                pthread_rwlock_destroy(&(object->rwlock));
                pthread_rwlock_destroy(&(object->event_rwlock));
                break;
            case kvObjBaseTypeObjectSnapshot:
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
                                     kvobject_event_type_t mask,
                                     kvobject_event_handler_t handler,
                                     void *context,
                                     kvobject_event_t **event)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    if(object == NULL || handler == NULL || object->base_type == kvObjBaseTypeObjectSnapshot)
    {
        return KERN_INVALID_ARGUMENT;
    }
    
    /* find last event */
    if(object->event_count >= KVOBJECT_EVENT_MAX)
    {
        PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(object->event_rwlock));
        return KERN_NO_SPACE;
    }
    
    /* allocating new event */
    kvobject_event_t *event_new = malloc(sizeof(kvobject_event_t));
    if(event_new == NULL)
    {
        PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(object->event_rwlock));
        return KERN_RESOURCE_SHORTAGE;
    }
    
    /* setting mutex */
    if(pthread_mutex_init(&(event_new->in_use), NULL) != 0)
    {
        PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(object->event_rwlock));
        free(event_new);
        return KERN_FAILURE;
    }
    
    /* setting properties */
    event_new->previous = NULL;
    event_new->next = object->event;
    event_new->owner = object;
    event_new->handler = handler;
    event_new->ctx = context;
    event_new->mask = mask;
    
    /* now insert new event as the first event (faster) */
    if(object->event != NULL)
    {
        object->event->previous = event_new;
    }
    object->event = event_new;
    object->event_count++;
    
    PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(object->event_rwlock));
    
    /* if event back pointer is givven, set it */
    if(event != NULL)
    {
        *event = event_new;
    }
    
    return KERN_SUCCESS;
}

void kobject_event_trigger(void *ptr,
                           kvobject_event_type_t mask,
                           uint64_t value)
{
    /* the boring checks, that tho make sure it runs */
    kvobject_t *object = ptr;
    assert(object != NULL && (mask & (kvObjEventCopy | kvObjEventUnregister)) == 0);
    
    /* sanity checking object type */
    if(object->base_type != kvObjBaseTypeObject)
    {
        return;
    }
    
    /* the main event handler shall always be called */
    object->main_handler(&object, mask, 0);
    
    PTHREAD_RWLOCK_DEBUG_IMP_WRLOCK(&(object->event_rwlock));
    
    /*
     * execute all events in the chain and remove
     * events that wanna be removed(return true).
     */
    kvobject_event_t *last_event = object->event;
    while(last_event != NULL)
    {
        /* pointer to current event */
        kvobject_event_t *current = last_event;
        last_event = current->next;
        
        if((current->mask & kvObjEventDeinit) != kvObjEventDeinit && (current->mask & mask) != mask)
        {
            continue;
        }
        
        if(pthread_mutex_trylock(&(current->in_use)) != 0)
        {
            continue;
        }
        
        /* unlocking again to allow recurse */
        bool will_remove = current->handler(mask, value, current);
        if(will_remove || mask == kvObjEventDeinit)
        {
            /* triggering unregistration event */
            current->handler(kvObjEventUnregister, 0, current);
            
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
                current->owner->event = current->next;
            }
            
            /* removing event */
            object->event_count--;
            pthread_mutex_unlock(&(current->in_use));
            pthread_mutex_destroy(&(current->in_use));
            free(current);
        }
        else
        {
            pthread_mutex_unlock(&(current->in_use));
        }
    }
    
    PTHREAD_RWLOCK_DEBUG_IMP_UNLOCK(&(object->event_rwlock));
}

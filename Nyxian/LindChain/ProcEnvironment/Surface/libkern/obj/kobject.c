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

static inline bool __kobject_init(kvobject_main_event_handler_t handler,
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
            return false;
        }
        
        if(pthread_rwlock_init(&(kvo->event_rwlock), NULL) != 0)
        {
            pthread_rwlock_destroy(&(kvo->rwlock));
            return false;
        }
    }
    
    return true;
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
    if(!kvo_retain(object))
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
        kvo_release(object);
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
    bool did_succeed = false;
    if(!kvo_retain(object))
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
        kvo_release(object);
    }
    
    return did_succeed;
}

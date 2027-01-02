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
#include <string.h>
#include <stdarg.h>
#include <assert.h>
#include <Frameworks/Broadpatch/Broadpatch.h>
#include "Error.h"

typedef struct TYLDErrorSegment {
    size_t index;
    struct TYLDErrorSegment *next;
} TYLDErrorSegment;

typedef struct {
    TYLDErrorSegment *error_segment_stack;
    size_t length;
    char *error;
} TYLDErrorStateMachine;

_Thread_local TYLDErrorStateMachine __tyld_error_state_machine = { 0 };

LIBKERN_DEFINE_PATCHABLE(void, TYLDErrorReset, (void))
{
    /* destroying error buffer */
    if(__tyld_error_state_machine.error != NULL)
    {
        free(__tyld_error_state_machine.error);
    }
    
    /* destroying all segments */
    TYLDErrorSegment *segment = __tyld_error_state_machine.error_segment_stack;
    while(segment != NULL)
    {
        TYLDErrorSegment *next_segment = segment->next;
        free(segment);
        segment = next_segment;
    }
    
    bzero(&__tyld_error_state_machine, sizeof(__tyld_error_state_machine));
}

LIBKERN_DEFINE_PATCHABLE(void, TYLDErrorPush,(const char *fmt,
                                              ...))
{
    /* first we need the length it self */
    size_t length = 0;
    
    /* getting the length */
    {
        va_list args;
        va_start(args, fmt);
        length = (size_t)vsnprintf(NULL, 0, fmt, args) + 1;
        va_end(args);
    }
    
    /* now we (re)allocate the error buffer */
    size_t index = __tyld_error_state_machine.length;   /* string injection index */
    size_t full_error_length = __tyld_error_state_machine.length + length;
    char *error = realloc(__tyld_error_state_machine.error, full_error_length + 1);
    assert(error != NULL);
    __tyld_error_state_machine.length = full_error_length;
    __tyld_error_state_machine.error = error;
    
    /* now we place it into the buffer */
    {
        va_list args;
        va_start(args, fmt);
        if(index != 0)
        {
            index --;
        }
        vsnprintf(error + index, length, fmt, args);
        va_end(args);
    }
    
    /* now we create the stack frame */
    TYLDErrorSegment *segment = calloc(1, sizeof(TYLDErrorSegment));
    assert(segment != NULL);
    segment->index = index;
    segment->next = __tyld_error_state_machine.error_segment_stack;
    if(__tyld_error_state_machine.error_segment_stack != NULL)
    {
        __tyld_error_state_machine.error_segment_stack->next = segment;
    }
    __tyld_error_state_machine.error_segment_stack = segment;
    
    return;
}

LIBKERN_DEFINE_PATCHABLE(void, TYLDErrorPop, (void))
{
    if(__tyld_error_state_machine.error_segment_stack != NULL)
    {
        /* first popping the string */
        char *error = realloc(__tyld_error_state_machine.error, __tyld_error_state_machine.error_segment_stack->index + 1);
        error[__tyld_error_state_machine.error_segment_stack->index] = '\0';
        __tyld_error_state_machine.error = error;
        
        /* next popping the stack */
        TYLDErrorSegment *next = __tyld_error_state_machine.error_segment_stack->next;
        free(__tyld_error_state_machine.error_segment_stack);
        __tyld_error_state_machine.error_segment_stack = next;
    }
    return;
}

LIBKERN_DEFINE_PATCHABLE(char *,TYLDErrorGet, (void))
{
    return __tyld_error_state_machine.error;
}

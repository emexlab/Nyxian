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

#include <stdlib.h>
#include "Error.h"

typedef struct TYLDErrorSegment {
    size_t length;
    struct TYLDErrorSegment *next;
} TYLDErrorSegment;

typedef struct {
    TYLDErrorSegment *error_segment_stack;
    char *error;
} TYLDErrorStateMachine;

_Thread_local TYLDErrorStateMachine __tyld_error_state_machine;

void TYLDErrorReset(void)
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
}

bool TYLDErrorPush(const char *fmt,
                   ...)
{
    return true;
}

void TYLDErrorPop(void)
{
    return;
}

char *TYLDErrorGet(void)
{
    return NULL;
}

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

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <mach/mach.h>
#include <pthread.h>
#include "mask.h"
#include "exc.h"

typedef struct {
    union {
        tyld_exception_request_t v;
        uint8_t pad[1024];
    };
} __Request__exception_raise_large_t;

static mach_port_t __tyld_server_exception_port = MACH_PORT_NULL;

static mach_msg_return_t __tyld_server_reply(tyld_exception_request_t *request,
                                             kern_return_t result)
{
    /* quick reply to my homie =3 */
    tyld_exception_reply_t reply = { 0 };
    
    reply.Head.msgh_bits = MACH_MSGH_BITS(MACH_MSGH_BITS_REMOTE(request->Head.msgh_bits), 0);
    reply.Head.msgh_size = sizeof(reply);
    reply.Head.msgh_remote_port = request->Head.msgh_remote_port;
    reply.Head.msgh_local_port = MACH_PORT_NULL;
    reply.Head.msgh_id = request->Head.msgh_id + 100;
    reply.NDR = NDR_record;
    reply.RetCode = result;
    
    return mach_msg(&reply.Head, MACH_SEND_MSG, sizeof(reply), 0, MACH_PORT_NULL, MACH_MSG_TIMEOUT_NONE, MACH_PORT_NULL);
}

static bool __tyld_server_fixup_access(thread_t thread,
                                       mach_vm_address_t fault_address)
{
    /*
     * we need the thread state for surgery
     * otherwise we cannot patch it correctly.
     * and because the first mission is reading
     * the instruction, but we cannot read it
     * when we don't know where the program counter
     * is right now at this moment.
     */
    arm_thread_state64_t state = { 0 };
    mach_msg_type_number_t count = ARM_THREAD_STATE64_COUNT;
    if(thread_get_state(thread, ARM_THREAD_STATE64, (thread_state_t)&state, &count) != KERN_SUCCESS)
    {
        return false;
    }

    /*
     * reading the instruction so we know why
     * exactly it failed and what register
     * the reason is, so we don't just know why
     * but also what we have to patch.
     */
    uint32_t instruction = 0;
    vm_size_t size = 0;
    if(vm_read_overwrite(mach_task_self(), (vm_address_t)state.__pc, sizeof(instruction), (vm_address_t)&instruction, &size) != KERN_SUCCESS || size != sizeof(instruction))
    {
        return false;
    }
    
    /* now we get the opcode  */
    uint32_t opcode = instruction & 0xFFC00000;
    
    bool is_ldr = opcode == 0xF9400000;
    bool is_str = opcode == 0xF9000000;
    bool is_ldapr = (instruction & 0xFFFFFC00) == 0xF8BFC000;
    bool is_ldrsw = opcode == 0xB9800000;
    
    /* must be one of these two operations */
    if(!is_ldr && !is_str &&
       !is_ldapr && !is_ldrsw)
    {
        return false;
    }
    
    /*
     * rn will contain the register
     * after this slice of math.
     */
    unsigned int rn = (instruction >> 5) & 0x1F;
    
    /*
     * now we check if the math is right
     * by checking if it matches the
     * fault address.
     */
    unsigned int rt = instruction & 0x1F;
    uint64_t offset = 0;
    if(is_ldr || is_str)
    {
        offset = ((instruction >> 10) & 0xFFF) * 8ULL;
    }
    else if (is_ldrsw)
    {
        offset = ((instruction >> 10) & 0xFFF) * 4ULL;
    }
    if(rn >= 29)
    {
        return false;
    }
    
    uint64_t base = state.__x[rn];
    if(base + offset != fault_address)
    {
        return false;
    }
    
    /* avoid changing the data being stored */
    if(opcode == 0xF9000000 && rn == rt)
    {
        return false;
    }
    
    state.__x[rn] = base & kTYLDAddressPointerMask; /* doc, give me the scalpel, I cut out the brain tumor rq */
    if(thread_set_state(thread, ARM_THREAD_STATE64, (thread_state_t)&state, count) != KERN_SUCCESS)
    {
        /* doc, I think our patient died :c */
        return false;
    }
    
    return true;
}

static void *__tyld_server_loop(void *ctx)
{
    /* will carry request buffer */
    __Request__exception_raise_large_t request;
    
    /*
     * now we have to listen to the exception
     * port...
     *
     * inside the actual loop =3:
     */
    for(;;)
    {
        /* receiving exception when it happens */
        request.v.Head.msgh_local_port = __tyld_server_exception_port;
        request.v.Head.msgh_size = (mach_msg_size_t)sizeof(request);
        mach_msg_return_t mr = mach_msg(&(request.v.Head), MACH_RCV_MSG | MACH_RCV_TIMEOUT, 0, sizeof(request), __tyld_server_exception_port, 1000, MACH_PORT_NULL);
        if(mr != MACH_MSG_SUCCESS)
        {
            fprintf(stderr, "libtyld: failed to receive exception message: %s\n", mach_error_string(mr));
            continue;   /* TODO: stop when the reason is a broken port or sum */
        }
        
        /*
         * message validation to make sure it is
         * not a attacker abusing our exception
         * handler, imagine a 3rd party uses this code
         * and it has a vuln and they use it in a way
         * the vuln becomes relevant.
         */
        if((request.v.Head.msgh_bits & MACH_MSGH_BITS_COMPLEX) == 0 ||
           (request.v.Head.msgh_bits & MACH_MSGH_BITS_PORTS_MASK) != MACH_MSGH_BITS(MACH_MSG_TYPE_PORT_SEND_ONCE, MACH_MSG_TYPE_PORT_SEND))
        {
            fprintf(stderr, "libtyld: malformed mach message header\n");
            goto fail;
        }
        
        /* validate message descriptors */
        if(request.v.msgh_body.msgh_descriptor_count != 2 ||
           request.v.thread.type != MACH_MSG_PORT_DESCRIPTOR ||
           request.v.task.type != MACH_MSG_PORT_DESCRIPTOR)
        {
            fprintf(stderr, "libtyld: malformed mach message body\n");
            goto fail;
        }
        
        /*
         * we gotta make sure the exception is exactly
         * what we handle, else mistakes happen...
         */
        if(request.v.exception != EXC_BAD_ACCESS &&
           request.v.codeCnt < 2)
        {
            goto fail;
        }
        
        /*
         * the next symbol will fix the access and make it
         * valid in case that the bad accessed occured with
         * a arch mask over the address, since that is what
         * we try to fixup.
         */
        mach_vm_address_t address = (mach_vm_address_t)request.v.code[1];
        if(kTYLDAddressArchDecode(address) == 0x0)
        {
            /*
             * not caused by a arch mask access that was
             * not stripped.
             */
            goto fail;
        }
        
        if(!__tyld_server_fixup_access(request.v.thread.name, address))
        {
            /* oops fixup failed */
            goto fail;
        }
        
        /* next run */
        __tyld_server_reply((tyld_exception_request_t*)&request, KERN_SUCCESS);
        request.v.Head.msgh_remote_port = MACH_PORT_NULL;
        mach_msg_destroy((mach_msg_header_t*)&request);
        continue;
        
    fail:
        __tyld_server_reply((tyld_exception_request_t*)&request, KERN_FAILURE);
        request.v.Head.msgh_remote_port = MACH_PORT_NULL;
        mach_msg_destroy((mach_msg_header_t*)&request);
    }
    
    return NULL;
}

__attribute__((constructor))
static void __tyld_server_constructor(void)
{
    /*
     * the problem trying to solve is the problem
     * that the bridge is not 100% perfect, so we
     * have to correct every arch mask bad access
     * using a mach exception server.
     */
    
    /*
     * we have to construct the exception port
     * for our task port first.
     */
    mach_port_options_t options = {
        .flags = MPO_STRICT | MPO_INSERT_SEND_RIGHT | MPO_IMMOVABLE_RECEIVE | MPO_EXCEPTION_PORT,
    };
    
    mach_port_context_t context;
    arc4random_buf(&context, sizeof(context));
    kern_return_t kr = mach_port_construct(mach_task_self(), (mach_port_options_ptr_t)&options, context, &__tyld_server_exception_port);
    memset_s(&context, sizeof(context), 0, sizeof(context)); /* making sure optimization does not optimize security away */
    if(kr != KERN_SUCCESS)
    {
        fprintf(stderr, "libtyld: failed to construct exception mach port (%s)\n", mach_error_string(kr));
        return;
    }
    
    /*
     * now we need to use the exception port
     * and apply it to our mach task.
     */
    kr = task_set_exception_ports(mach_task_self(), EXC_MASK_BAD_ACCESS, __tyld_server_exception_port, EXCEPTION_DEFAULT | MACH_EXCEPTION_CODES, THREAD_STATE_NONE);
    if(kr != KERN_SUCCESS)
    {
        fprintf(stderr, "libtyld: failed to set bad access exception port to self task (%s)\n", mach_error_string(kr));
        return;
    }
    
    pthread_t pthread;
    pthread_create(&pthread, NULL, __tyld_server_loop, NULL);
    pthread_detach(pthread);
}

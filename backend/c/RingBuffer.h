// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


#pragma once
#include "pico/sync.h"

#define RING_BUFFER_SIZE 2048
typedef struct RingBuffer_{
    char buffer[RING_BUFFER_SIZE];
    unsigned count;
    unsigned takeIndex;

} RingBuffer;


static inline
void ringBufferInit(RingBuffer* r){
    r->count=r->takeIndex = 0;
}

static inline
void ringBufferClear(async_context_threadsafe_background_t* ctx, RingBuffer* r){
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    r->count=r->takeIndex=0;
    if(ctx)
        async_context_release_lock(&ctx->core);
}

static inline
bool ringBufferPutNoLock(RingBuffer* r, char b ){
    if( r->count == RING_BUFFER_SIZE ){
        return false;
    }
    //this should never fail since we verified the count above
    unsigned idx = r->takeIndex;
    idx += r->count;
    idx %= RING_BUFFER_SIZE;
    r->buffer[idx] = b;
    r->count++;
    return true;
}

//if buffer is full, drop the data
static inline
bool ringBufferPut(async_context_threadsafe_background_t* ctx, RingBuffer* r, char b ){
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    bool rv = ringBufferPutNoLock(r,b);
    if(ctx)
        async_context_release_lock(&ctx->core);
    return rv;
}

// static inline
// bool ringBufferPutBlockIfFull(async_context_threadsafe_background_t* ctx, RingBuffer* r, char c ){
//     //don't block on the semaphore while holding the async lock
//     sem_acquire_blocking(&r->putSem);
//     if(ctx)
//         async_context_acquire_lock_blocking(&ctx->core);
//     bool b = ringBufferPutNoLockNoBlockNoSem(r,c);
//     sem_release(&r->takeSem);
//     if(ctx)
//         async_context_release_lock(&ctx->core);
//     return b;
// }

static inline bool ringBufferTakeNoLock(RingBuffer* r, char* c){
    if( r->count == 0 ){
        return false;
    }
    *c = r->buffer[r->takeIndex];
    r->takeIndex++;
    r->takeIndex %= RING_BUFFER_SIZE;
    r->count--;
    return true;
}

// static inline
// char ringBufferTakeBlockIfEmpty(async_context_threadsafe_background_t* ctx, RingBuffer* r){
//     //don't block on the semaphore while holding the async lock
//     sem_acquire_blocking(&r->takeSem);
//     if(ctx)
//         async_context_acquire_lock_blocking(&ctx->core);
//     char c = ringBufferTakeNoLockNoBlockNoSemaphore(r);
//     sem_release(&r->putSem);
//     if(ctx)
//         async_context_release_lock(&ctx->core);
//     return c;

// }

// we can block on acquiring the ctx lock but not on the ring buffer being empty
static inline
bool ringBufferTake(async_context_threadsafe_background_t* ctx, RingBuffer* r, char* c){
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    bool rv = ringBufferTakeNoLock(r,c);
    if(ctx)
        async_context_release_lock(&ctx->core);
    return rv;
}

 

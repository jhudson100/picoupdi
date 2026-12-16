#pragma once

#include "async.h"

#define RING_BUFFER_SIZE 2048
typedef struct RingBuffer_{
    char buffer[RING_BUFFER_SIZE];
    unsigned count;
    unsigned takeIndex;
} RingBuffer;



void ringBufferInit(RingBuffer* r){
    async_context_acquire_lock_blocking(&asyncContext.core);
    r->count=r->takeIndex = 0;
    async_context_release_lock(&asyncContext.core);
}

void ringBufferClear(RingBuffer* r){
    async_context_acquire_lock_blocking(&asyncContext.core);
    r->count=r->takeIndex=0;
    async_context_release_lock(&asyncContext.core);
}

//if full, item is discarded and false is returned
bool ringBufferPut(RingBuffer* r, char b ){
    async_context_acquire_lock_blocking(&asyncContext.core);
    if( r->count == RING_BUFFER_SIZE ){
        async_context_release_lock(&asyncContext.core);
        return false;
    }
    unsigned idx = r->takeIndex;
    idx += r->count;
    idx %= RING_BUFFER_SIZE;
    r->buffer[idx] = b;
    r->count++;
    async_context_release_lock(&asyncContext.core);
    return true;
}


//NOTE: Caller should check count first to make sure there's something to take
char ringBufferTake(RingBuffer* r){
    async_context_acquire_lock_blocking(&asyncContext.core);
    if( r->count == 0 ){
        async_context_release_lock(&asyncContext.core);
        return 0;
    }
    char c = r->buffer[r->takeIndex];
    r->takeIndex++;
    r->takeIndex %= RING_BUFFER_SIZE;
    r->count--;
    async_context_release_lock(&asyncContext.core);
    return c;
}

 

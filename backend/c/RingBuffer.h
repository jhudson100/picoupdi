#pragma once
#include "pico/sync.h"

#define RING_BUFFER_SIZE 2048
typedef struct RingBuffer_{
    char buffer[RING_BUFFER_SIZE];
    unsigned count;
    unsigned takeIndex;
    semaphore_t takeSem;
    semaphore_t putSem;

} RingBuffer;


static inline
void ringBufferInit(RingBuffer* r){
    r->count=r->takeIndex = 0;
    sem_init(&(r->takeSem), 0, RING_BUFFER_SIZE);
    sem_init(&(r->putSem), RING_BUFFER_SIZE, RING_BUFFER_SIZE);
}

static inline
void ringBufferClear(async_context_threadsafe_background_t* ctx, RingBuffer* r){
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    r->count=r->takeIndex=0;
    sem_reset(&(r->takeSem),0);
    sem_reset(&(r->putSem), RING_BUFFER_SIZE);
    if(ctx)
        async_context_release_lock(&ctx->core);
}

static inline
bool ringBufferPutNoLockNoBlockNoSem(RingBuffer* r, char b ){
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

//we can't block on the semaphore but we can block on locking ctx
static inline
bool ringBufferPutNoBlockIfFull(async_context_threadsafe_background_t* ctx, RingBuffer* r, char b ){
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    if( !sem_try_acquire(&r->putSem) ){
        if(ctx){
            async_context_release_lock(&ctx->core);
        }
        return false;
    }
    ringBufferPutNoLockNoBlockNoSem(r,b);
    sem_release(&r->takeSem);
    if(ctx)
        async_context_release_lock(&ctx->core);
    return true;
}

static inline
bool ringBufferPutBlockIfFull(async_context_threadsafe_background_t* ctx, RingBuffer* r, char c ){
    //don't block on the semaphore while holding the async lock
    sem_acquire_blocking(&r->putSem);
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    bool b = ringBufferPutNoLockNoBlockNoSem(r,c);
    sem_release(&r->takeSem);
    if(ctx)
        async_context_release_lock(&ctx->core);
    return b;
}

static inline char ringBufferTakeNoLockNoBlockNoSemaphore(RingBuffer* r){
    if( r->count == 0 ){
        return 0;
    }
    char c = r->buffer[r->takeIndex];
    r->takeIndex++;
    r->takeIndex %= RING_BUFFER_SIZE;
    r->count--;
    return c;
}

static inline
char ringBufferTakeBlockIfEmpty(async_context_threadsafe_background_t* ctx, RingBuffer* r){
    //don't block on the semaphore while holding the async lock
    sem_acquire_blocking(&r->takeSem);
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    char c = ringBufferTakeNoLockNoBlockNoSemaphore(r);
    sem_release(&r->putSem);
    if(ctx)
        async_context_release_lock(&ctx->core);
    return c;

}

// we can block on acquiring the ctx lock but not on the ring buffer being empty
static inline
bool ringBufferTakeNoBlockIfEmpty(async_context_threadsafe_background_t* ctx, RingBuffer* r, char* c){
    if(ctx)
        async_context_acquire_lock_blocking(&ctx->core);
    if( !sem_try_acquire(&r->takeSem) ){
        if(ctx){
            async_context_release_lock(&ctx->core);
        }
        return false;
    }
    *c = ringBufferTakeNoLockNoBlockNoSemaphore(r);
    sem_release(&r->putSem);
    if(ctx)
        async_context_release_lock(&ctx->core);
    return true;
}

 

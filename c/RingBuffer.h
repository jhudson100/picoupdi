#pragma once


#define RING_BUFFER_SIZE 2048
typedef struct RingBuffer_{
    char buffer[RING_BUFFER_SIZE];
    unsigned count;
    unsigned takeIndex;
} RingBuffer;

inline void ringBufferInit(RingBuffer* r){
    r->count=r->takeIndex = 0;
}

inline void ringBufferClear(RingBuffer* r){
    r->count=r->takeIndex=0;
}

//if full, item is discarded and false is returned
inline bool ringBufferPut(RingBuffer* r, char b ){
    if( r->count == RING_BUFFER_SIZE )
        return false;
    unsigned idx = r->takeIndex;
    idx += r->count;
    idx %= RING_BUFFER_SIZE;
    r->buffer[idx] = b;
    r->count++;
    return true;
}


//NOTE: Caller should check count first to make sure there's something to take
inline char ringBufferTake(RingBuffer* r){
    if( r->count == 0 )
        return 0;
    char c = r->buffer[r->takeIndex];
    r->takeIndex++;
    r->takeIndex %= RING_BUFFER_SIZE;
    r->count--;
    return c;
}
 
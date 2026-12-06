#include "interrupt.h"
#include "util.h"
#include "hardware/sync.h"

unsigned savedState;
unsigned disableCount=0;


void disableInterrupts(){
    disableCount++;
    if(disableCount == 1 ){
        savedState = save_and_disable_interrupts();
    }
}

void enableInterrupts(){
    if( disableCount == 0 )
        return;
    disableCount--;
    if( disableCount == 0 )
        restore_interrupts_from_disabled(savedState);
}

//force interrupts to be restored to their original state
//regardless of the number of disable/enable calls
void restoreInterrupts(){
    if(disableCount != 0 ){
        disableCount=0;
        restore_interrupts_from_disabled(savedState);
    }
}

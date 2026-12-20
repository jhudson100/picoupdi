//routines for reporting success or failure

#include <stdint.h>
#include "util.h"
#include <stdio.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include "report.h"

void responseStart(bool ok){
    outputString("{ \"ok\": ");
    if( ok )
        outputString("true");
    else
        outputString("false");
}

void responseEnd(){
    outputString("}\n");

}

void responseString(const char* key, const char* value){
    outputString(", \"");
    outputString(key);
    outputString("\": \"");
    outputString(value);
    outputString("\"");
}

void responseStringStart(const char* key){
    outputString(", \"");
    outputString(key);
    outputString("\": \"");
}

void responseByteInHexString(uint8_t b){
    const char* hex="0123456789abcdef";
    outputChar(hex[b>>4]);
    outputChar(hex[b&0xf]);
}

void responseStringEnd(){
    outputString("\"");
}

void responseInt(const char* key, uint32_t value){
    outputString(", \"");
    outputString(key);
    outputString("\": ");
    char buff[10];      //4 billion = 10 characters with trailing null.
    itoa(value, buff, 10);
    outputString(buff);

}

#define STRINGIFY(i) #i
void responseSint(const char* key, int32_t value){
    outputString(", \"");
    outputString(key);
    outputString("\": ");
    char buff[11];      //4 billion = 10 characters with trailing null.
    if(value == INT32_MIN){
        outputString( STRINGIFY(INT_MIN) );
    } else {
        if( value < 0 ){
            buff[0] = '-';
            value=-value;
            itoa(value, buff+1, 10);
        } else {
            itoa(value, buff, 10);
        }
    }
    outputString(buff);

}

static bool listHasData;
void responseListStart(const char* key){
    outputString(", \"");
    outputString(key);
    outputString("\": [");
    listHasData=false;

}

void responseListItem(uint32_t value){
    if(listHasData){
        outputChar(',');
    }
    listHasData=true;
    char buff[10];      //4 billion = 10 characters with trailing null.
    itoa(value, buff, 10);
    outputString(buff);

}


void responseListByteHex(uint8_t value){
    static const char* numbers="0123456789abcdef";
    if(listHasData){
        outputChar(',');
    }
    listHasData=true;
    if(value < 10){
        outputChar(numbers[value]);
    } else {
        //value can't be zero because we already checked for that
        outputChar('0');
        outputChar('x');
        outputChar(numbers[value>>4]);
        outputChar(numbers[value&0xf]);
    }
}

void responseListEnd(){
    outputString("]");

}

void success0(void){
    responseStart(true);
    responseEnd();

}

void success1(const char* key, uint32_t value){
    responseStart(true);
    responseInt(key,value);
    responseEnd();

}

void success1s(const char* key, int32_t value){
    responseStart(true);
    responseSint(key,value);
    responseEnd();

}

void success2(const char* key1, uint32_t value1, const char* key2, uint32_t value2){
    responseStart(true);
    responseInt(key1,value1);
    responseInt(key2,value2);
    responseEnd();

}


ErrorInfo errorInfo;
extern jmp_buf errorJumpBuffer;

void copyErrorMessage(char* dest, const char* src){
    strncpy(dest,src,MAX_ERROR_MESSAGE_LENGTH);
    errorInfo.msg[MAX_ERROR_MESSAGE_LENGTH-1] = '\0';
}

void initParityError(ErrorInfo* errorInfo,const char* msg, uint8_t value, uint8_t parity, uint8_t firstStop, uint8_t secondStop){
    errorInfo->type = PARITY_ERROR;
    copyErrorMessage(errorInfo->msg,msg);
    errorInfo->info.parityError.value=value;
    errorInfo->info.parityError.parity = parity;
    errorInfo->info.parityError.firstStop = firstStop;
    errorInfo->info.parityError.secondStop = secondStop;
}

void ParityError(const char* msg, uint8_t value, uint8_t parity, uint8_t firstStop, uint8_t secondStop){
    initParityError(&errorInfo,msg,value,parity,firstStop,secondStop);
    dbgprintf("PARITY ERROR: %s value=%02x parity=%d s1=%d s2=%d\n",
                errorInfo.msg,
                errorInfo.info.parityError.value,
                errorInfo.info.parityError.parity,
                errorInfo.info.parityError.firstStop,
                errorInfo.info.parityError.secondStop
            );
    longjmp(errorJumpBuffer,1);
}

void initFrameError(ErrorInfo* errorInfo, const char* msg, uint8_t value, uint8_t parity, uint8_t firstStop, uint8_t secondStop){
    errorInfo->type = FRAME_ERROR;
    copyErrorMessage(errorInfo->msg,msg);
    errorInfo->info.frameError.value=value;
    errorInfo->info.frameError.parity = parity;
    errorInfo->info.frameError.firstStop=firstStop;
    errorInfo->info.frameError.secondStop=secondStop;
}
void FrameError(const char* msg, uint8_t value, uint8_t parity, uint8_t firstStop, uint8_t secondStop){
    initFrameError(&errorInfo,msg,value,parity,firstStop,secondStop);
    char vc=' ';
    if(errorInfo.info.frameError.value >= 32 && errorInfo.info.frameError.value <= 126)
        vc=errorInfo.info.frameError.value;
    dbgprintf("FRAME ERROR: %s value=0x%02x=%d=%c parity=%d s1=%d s2=%d\n",
        errorInfo.msg,
        errorInfo.info.frameError.value,
        errorInfo.info.frameError.value,
        vc,
        errorInfo.info.frameError.parity,
        errorInfo.info.frameError.firstStop,
        errorInfo.info.frameError.secondStop
    );
    longjmp(errorJumpBuffer,1);
}

void initProtocolError(ErrorInfo* errorInfo, const char* msg, uint8_t value){
    errorInfo->type = PROTOCOL_ERROR;
    copyErrorMessage(errorInfo->msg,msg);
    errorInfo->info.protocolError.value=value;
}
void ProtocolError(const char* msg, uint8_t value){
    initProtocolError(&errorInfo,msg,value);
    longjmp(errorJumpBuffer,1);
}

void initTimeoutError(ErrorInfo* errorInfo,const char* msg, uint8_t value){
    errorInfo->type = TIMEOUT_ERROR;
    copyErrorMessage(errorInfo->msg,msg);
    errorInfo->info.timeoutError.value = value;
}
void TimeoutError(const char* msg, uint8_t value){
    initTimeoutError(&errorInfo,msg,value);
    longjmp(errorJumpBuffer,1);
}

void VerificationError(const char* msg, uint16_t index, uint8_t value, uint8_t expected){
    errorInfo.type = VERIFICATION_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.verificationError.index = index;
    errorInfo.info.verificationError.value = value;
    errorInfo.info.verificationError.expected = expected;
    longjmp(errorJumpBuffer,1);
}


void InternalError(const char* msg, uint8_t value){
    errorInfo.type = PROTOCOL_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.internalError.value=value;
    dbgprintf("INTERNAL ERROR: msg=%s value=0x%x=%d\n",
                errorInfo.msg,
                errorInfo.info.internalError.value,
                errorInfo.info.internalError.value
            );
    longjmp(errorJumpBuffer,1);
}

void reportError(){
    responseStart(false);
    responseInt("type",errorInfo.type);
    responseString("msg", errorInfo.msg);
    

    switch(errorInfo.type){
        case PARITY_ERROR:
            responseInt("parity", errorInfo.info.parityError.parity);
            responseInt("firstStop",  errorInfo.info.parityError.firstStop);
            responseInt("secondStop",  errorInfo.info.parityError.secondStop);
            responseInt("value",  errorInfo.info.parityError.value);
            break;
        case FRAME_ERROR:
            responseInt("parity", errorInfo.info.frameError.parity);
            responseInt("firstStop",  errorInfo.info.frameError.firstStop);
            responseInt("secondStop",  errorInfo.info.frameError.secondStop);
            responseInt("value",  errorInfo.info.frameError.value);
            break;
        case PROTOCOL_ERROR:
            responseInt("value",  errorInfo.info.protocolError.value);
            break;
        case TIMEOUT_ERROR:
            responseInt("value",  errorInfo.info.timeoutError.value);
            break;
        case INTERNAL_ERROR:
            responseInt("value",  errorInfo.info.internalError.value);
            break;
       case VERIFICATION_ERROR:
            responseInt("index",errorInfo.info.verificationError.index);
            responseInt("value",errorInfo.info.verificationError.value);
            responseInt("expected",errorInfo.info.verificationError.expected);
            break;
        default:
            break;
    }

    responseEnd();

}


void resetError(){
    errorInfo.type = NO_ERROR;
}

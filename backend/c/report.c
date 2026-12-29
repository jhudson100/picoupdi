// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

//routines for reporting success or failure

#include <stdint.h>
#include "util.h"
#include <stdio.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include "report.h"



//for error handling in lieu of exceptions
enum ErrorType {
    NO_ERROR=0, PARITY_ERROR=1, FRAME_ERROR=2,
    PROTOCOL_ERROR=3, TIMEOUT_ERROR=4, VERIFICATION_ERROR=5,
    INTERNAL_ERROR=6
};


struct ParityError{
    uint8_t value;
    uint8_t parity;
    uint8_t firstStop;
    uint8_t secondStop;
};

struct FrameError{
    uint32_t rawValue;
};

struct VerificationError{
    uint32_t index;
    uint8_t value;
    uint8_t expected;
};

struct TimeoutError{
    uint32_t value;
};

struct ProtocolError{
    uint32_t value;
};

struct InternalError{
    uint32_t value;
};

union ErrorInfoData_ {
    struct ParityError parityError;
    struct FrameError frameError;
    struct VerificationError verificationError;
    struct ProtocolError protocolError;
    struct TimeoutError timeoutError;
    struct InternalError internalError;
};

typedef union ErrorInfoData_ ErrorInfoData;

#define MAX_ERROR_MESSAGE_LENGTH 32

struct ErrorInfo_{
    enum ErrorType type;
    char msg[MAX_ERROR_MESSAGE_LENGTH];
    ErrorInfoData info;
};

typedef struct ErrorInfo_ ErrorInfo;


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
    char buff[11];      //4 billion = 10 characters with trailing null.
    unsignedToString(value,buff,sizeof(buff));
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
    unsignedToString(value, buff, 10);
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


void reportError(ErrorInfo* errorInfo){
    responseStart(false);
    responseInt("type",errorInfo->type);
    responseString("msg", errorInfo->msg);
    

    switch(errorInfo->type){
        case PARITY_ERROR:
            responseInt("parity", errorInfo->info.parityError.parity);
            responseInt("firstStop",  errorInfo->info.parityError.firstStop);
            responseInt("secondStop",  errorInfo->info.parityError.secondStop);
            responseInt("value",  errorInfo->info.parityError.value);
            break;
        case FRAME_ERROR:
            responseInt("rawValue", errorInfo->info.frameError.rawValue);
            break;
        case PROTOCOL_ERROR:
            responseInt("value",  errorInfo->info.protocolError.value);
            break;
        case TIMEOUT_ERROR:
            responseInt("value",  errorInfo->info.timeoutError.value);
            break;
        case INTERNAL_ERROR:
            responseInt("value",  errorInfo->info.internalError.value);
            break;
       case VERIFICATION_ERROR:
            responseInt("index",errorInfo->info.verificationError.index);
            responseInt("value",errorInfo->info.verificationError.value);
            responseInt("expected",errorInfo->info.verificationError.expected);
            break;
        default:
            break;
    }

    responseEnd();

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

void success2(const char* key1, uint32_t value1, const char* key2, uint32_t value2){
    responseStart(true);
    responseInt(key1,value1);
    responseInt(key2,value2);
    responseEnd();
}


void copyErrorMessage(char* dest, const char* src){
    copyString(dest,src,MAX_ERROR_MESSAGE_LENGTH);
    dest[MAX_ERROR_MESSAGE_LENGTH-1] = '\0';
}
 

void ParityError(const char* msg, uint8_t value, uint8_t parity, uint8_t firstStop, uint8_t secondStop){
    ErrorInfo errorInfo;
    errorInfo.type = PARITY_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.parityError.value=value;
    errorInfo.info.parityError.parity = parity;
    errorInfo.info.parityError.firstStop = firstStop;
    errorInfo.info.parityError.secondStop = secondStop;
    dbgprintf("PARITY ERROR: %s value=%02x parity=%d s1=%d s2=%d\n",
                errorInfo.msg,
                errorInfo.info.parityError.value,
                errorInfo.info.parityError.parity,
                errorInfo.info.parityError.firstStop,
                errorInfo.info.parityError.secondStop
            );
    reportError(&errorInfo);
}

void FrameError(const char* msg, uint32_t rawValue){
    ErrorInfo errorInfo;
    errorInfo.type = FRAME_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.frameError.rawValue=rawValue;
    dbgprintf("FRAME ERROR: %s rawValue=0x%x\n",
        errorInfo.msg,
        errorInfo.info.frameError.rawValue
    );
    reportError(&errorInfo);
}
 
void ProtocolError(const char* msg, uint32_t value){
    ErrorInfo errorInfo;
    errorInfo.type = PROTOCOL_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.protocolError.value=value;
    reportError(&errorInfo);
}

void TimeoutError(const char* msg, uint32_t value){
    ErrorInfo errorInfo;
    errorInfo.type = TIMEOUT_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.timeoutError.value = value;
    reportError(&errorInfo);
}

void VerificationError(const char* msg, uint32_t index, uint8_t value, uint8_t expected){
    ErrorInfo errorInfo;
    errorInfo.type = VERIFICATION_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.verificationError.index = index;
    errorInfo.info.verificationError.value = value;
    errorInfo.info.verificationError.expected = expected;
    reportError(&errorInfo);
}


void InternalError(const char* msg, uint32_t value){
    ErrorInfo errorInfo;
    errorInfo.type = PROTOCOL_ERROR;
    copyErrorMessage(errorInfo.msg,msg);
    errorInfo.info.internalError.value=value;
    dbgprintf("INTERNAL ERROR: msg=%s value=0x%x=%d\n",
                errorInfo.msg,
                errorInfo.info.internalError.value,
                errorInfo.info.internalError.value
            );
    reportError(&errorInfo);
}

 
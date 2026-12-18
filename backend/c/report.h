#pragma once

#include "util.h"

//for error handling in lieu of exceptions
enum ErrorType {
    NO_ERROR=0, PARITY_ERROR=1, FRAME_ERROR=2,
    PROTOCOL_ERROR=3, TIMEOUT_ERROR=4, VERIFICATION_ERROR=5,
    INTERNAL_ERROR=6
};


struct ParityError{
    uint8_t value;
    uint8_t parity;
    uint8_t stops;
};

struct FrameError{
    uint8_t value;
    uint8_t parity;
    uint8_t stops;
};

struct VerificationError{
    uint16_t index;
    uint8_t value;
    uint8_t expected;
};

struct TimeoutError{
    uint8_t value;
};

struct ProtocolError{
    uint8_t value;
};

struct InternalError{
    uint32_t value;
};

typedef union ErrorInfoData_ {
    struct ParityError parityError;
    struct FrameError frameError;
    struct VerificationError verificationError;
    struct ProtocolError protocolError;
    struct TimeoutError timeoutError;
    struct InternalError internalError;
} ErrorInfoData;

#define MAX_ERROR_MESSAGE_LENGTH 32

typedef struct ErrorInfo_{
    enum ErrorType type;
    char msg[MAX_ERROR_MESSAGE_LENGTH];
    ErrorInfoData info;
} ErrorInfo;

void initParityError(ErrorInfo* errorInfo,const char* msg, uint8_t value, uint8_t parity, uint8_t stops);
void initFrameError(ErrorInfo* errorInfo, const char* msg, uint8_t value, uint8_t parity, uint8_t stops);
void initTimeoutError(ErrorInfo* errorInfo,const char* msg, uint8_t value);
void initProtocolError(ErrorInfo* errorInfo, const char* msg, uint8_t value);


//routines for reporting success or failure

//call this to report the error set with one of the XXXError() functions
void reportError();

//Call these to report success
void success0(void);
void success1(const char* key, uint32_t value);
void success1s(const char* key, int32_t value);
void success2(const char* key1, uint32_t value1, const char* key2, uint32_t value2);

//these set the error data for the specified error and
//transfer to the error handler via longjmp
void ParityError(const char* msg, uint8_t value, uint8_t parity, uint8_t stops);
void FrameError(const char* msg, uint8_t value, uint8_t parity, uint8_t stops);
void ProtocolError(const char* msg, uint8_t value);
void TimeoutError(const char* msg, uint8_t value);
void VerificationError(const char* msg, uint16_t index, uint8_t value, uint8_t expected);
void InternalError(const char* msg, uint8_t value);

void resetError();

//begin json output; add the "ok" key/value pair
void outputStart(BOOL ok);

//end the json output
void outputEnd();

//output a string with the given key. Note: No escaping
//is done for characters in the string.
void outputString(const char* key, const char* value);


//these are useful for outputting a long hex string
void outputStringStart(const char* key);
void outputByteInHexString(uint8_t b);
void outputStringEnd();

//output an integer value
void outputInt(const char* key, uint32_t value);

//begin outputting a list of numbers
void outputListStart(const char* key);

//output another item in the list of numbers; outputListStart must
//have been called already.
void outputListItem(uint32_t value);
void outputListByteHex(uint8_t value);

//end the list of numbers
void outputListEnd();

// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.


// struct _reent* _impure_ptr;

//called when dividing by zero. We just ignore the error.
long long  __aeabi_ldiv0(long long q){
    return 0;
}
//called when dividing by zero. We just ignore the error.
long  __aeabi_idiv0(long q){
    return 0;
}
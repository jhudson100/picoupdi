
// struct _reent* _impure_ptr;

//called when dividing by zero
long long  __aeabi_ldiv0(long long q){
    return 0;
}
//called when dividing by zero
long  __aeabi_idiv0(long q){
    return 0;
}
// Copyright (c) 2026 J Hudson
// See the LICENSE file for more information.

int strlen(const char* s){
    int size=0;
    while(*s){
        size++;
        s++;
    } 
    return size;
}
 
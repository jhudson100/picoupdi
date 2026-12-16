#pragma once
#include <functional>

class RAII{
    std::function<void(void)> callback;

    public:
        RAII(std::function<void(void)> f): callback(f);
        ~RAII(){
            callback();
        }
};

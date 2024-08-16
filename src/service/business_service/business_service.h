#pragma once

#include <string>
#include "business_handle.h"

class BusinessService
{
private:
    BusinessService(){}
public:
    ~BusinessService(){}

    static BusinessService* Instance()
    {
        static BusinessService instance;
        return &instance;
    }

    void OnInit();

    template<typename T>
    int exec_handle(T data){
        return BusinessHandle::exec_handle(data);
    }
private:
    // TODO: implement
};
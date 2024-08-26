
#pragma once

#include <memory>
#include <map>
#include <string>
#include <type_traits>
#include <nlohmann/json.hpp>

class ServiceManager
{

public:
    ServiceManager() {}
    ~ServiceManager(){}

    void OnInit();
    
    void Start();
    
private:
    
};

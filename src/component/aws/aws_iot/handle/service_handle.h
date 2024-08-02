#pragma once
#include <string>

namespace Aws{

namespace Iot{

class ServiceHandle{

public:

static int volume_set_handle(void* obj, const std::string& msg);

static int voice_set_handle(void* obj, const std::string& msg);

};

}
}
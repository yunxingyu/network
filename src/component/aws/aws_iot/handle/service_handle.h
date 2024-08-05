#pragma once
#include <string>

namespace Aws{

namespace Iot{

namespace AwsHandle{

// public:

int volume_set_handle(void* obj, const std::string& msg);

int voice_set_handle(void* obj, const std::string& msg);

};

}
}
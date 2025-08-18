# IoT平台产品结构说明

## 概述

现在项目支持根据IoT平台选择不同的product目录，每个平台都有自己独立的CMakeLists.txt配置文件。

## 目录结构

```
network/
├── CMakeLists.txt                    # 主配置文件，根据IOT_PLATFORM选择product目录
└── product/
    ├── aws/                          # AWS IoT平台配置
    │   └── CMakeLists.txt           # AWS平台特定的编译配置
    └── iRobot/                       # iRobot IoT平台配置
        └── CMakeLists.txt           # iRobot平台特定的编译配置
```

## 平台选择逻辑

### 1. **AWS IoT平台**
- **触发条件**: `./mm --iot aws` 或默认（不指定参数）
- **使用的目录**: `network/product/aws/`
- **CMakeLists.txt**: `network/product/aws/CMakeLists.txt`
- **编译定义**: `IOT_PLATFORM_NAME=1`

### 2. **iRobot IoT平台**
- **触发条件**: `./mm --iot irobot`
- **使用的目录**: `network/product/iRobot/`
- **CMakeLists.txt**: `network/product/iRobot/CMakeLists.txt`
- **编译定义**: `IOT_PLATFORM_NAME=2`

## 配置差异

### AWS平台配置特点
- 包含AWS CRT C++库依赖
- 链接AWS特定的库文件
- 包含AWS IoT和AWS S3相关代码

### iRobot平台配置特点
- 包含iRobot SDK依赖
- 链接iRobot特定的库文件
- 包含iRobot IPC相关代码
- 不包含AWS相关依赖

## 使用方法

### 编译AWS IoT版本
```bash
./mm --iot aws
# 或者默认
./mm
```

### 编译iRobot IoT版本
```bash
./mm --iot irobot
```

## 编译流程

### 1. **参数传递**
```
mm脚本 → CMake → network/CMakeLists.txt → 选择product目录
```

### 2. **目录选择**
```cmake
# network/CMakeLists.txt
IF("${IOT_PLATFORM_UPPER}" MATCHES "AWS")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/aws)
ELSEIF("${IOT_PLATFORM_UPPER}" MATCHES "IROBOT")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/iRobot)
ENDIF()
```

### 3. **配置执行**
- AWS平台：执行 `network/product/aws/CMakeLists.txt`
- iRobot平台：执行 `network/product/iRobot/CMakeLists.txt`

## 优势

### 1. **模块化设计**
- 每个平台有独立的配置文件
- 便于维护和扩展
- 减少配置冲突

### 2. **依赖隔离**
- AWS平台只包含AWS相关依赖
- iRobot平台只包含iRobot相关依赖
- 避免不必要的库链接

### 3. **配置灵活性**
- 每个平台可以有不同的编译选项
- 可以包含平台特定的源文件
- 可以有不同的链接库配置

### 4. **扩展性**
- 添加新平台只需创建新的product目录
- 在network/CMakeLists.txt中添加选择逻辑
- 实现新平台的CMakeLists.txt

## 添加新平台

如果需要添加新的IoT平台（例如"huawei"），需要：

### 1. **创建目录结构**
```bash
mkdir -p network/product/huawei
```

### 2. **创建CMakeLists.txt**
```cmake
# network/product/huawei/CMakeLists.txt
# 添加华为平台特定的配置
```

### 3. **修改选择逻辑**
```cmake
# network/CMakeLists.txt
ELSEIF("${IOT_PLATFORM_UPPER}" MATCHES "HUAWEI")
    SET(IOT_PLATFORM_NAME "HUAWEI_IOT")
    add_subdirectory(${TOP_CMAKE_DIR}/network/product/huawei)
```

### 4. **更新mm脚本**
```bash
# 在mm脚本的help函数中添加说明
echo "  --iot        specify IoT platform (aws|irobot|huawei), default is aws"
```

### 5. **更新main.cpp**
```cpp
// network/src/main.cpp
#elif IOT_PLATFORM_NAME == "HUAWEI_IOT"
    LOGI("Using Huawei IoT platform");
    iot_network_ptr = std::make_shared<Huawei::Iot::HuaweiIotPlatFrom>();
```

## 注意事项

1. **重新编译**: 切换平台时建议使用 `-r` 参数重新编译
2. **依赖管理**: 确保每个平台的依赖库都正确配置
3. **代码兼容性**: 确保平台特定的代码不会影响其他平台
4. **测试验证**: 每个平台都需要独立测试验证

## 调试信息

编译时会显示当前选择的平台和目录：

```
-- Building with IoT platform: irobot (2)
-- Using product directory: network/product/iRobot
```

这样可以为每个IoT平台提供完全独立的编译配置！ 
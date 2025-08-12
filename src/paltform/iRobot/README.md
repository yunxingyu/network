# iRobot IoT Platform 使用说明

## 概述

iRobot IoT Platform 是一个基于IPC通信的消息处理系统，与AWS IoT保持一致的协议处理逻辑，用于处理指令和消息上报。系统采用协议映射驱动的方式，只处理预定义协议中的命令。

## 架构设计

```
┌─────────────────┐    ┌─────────────────┐    ┌─────────────────┐
│ irobot_iot_platform│    │ irobot_task_execute│    │ irobot_ipc_wrapper│
│                 │    │                 │    │                 │
│  OnInit()      │───▶│  Init()         │───▶│  init()         │
│                 │    │                 │    │                 │
│  Start()       │───▶│  Start()        │───▶│  startReceiveLoop│
│                 │    │                 │    │                 │
│  PushData()    │───▶│  ProcessMessage │◀───│  回调函数       │
└─────────────────┘    └─────────────────┘    └─────────────────┘
                                │
                                ▼
                    ┌─────────────────┐
                    │ Protocol::protocol_map│
                    │                 │
                    │ 协议映射查询     │
                    │ 协议转换        │
                    │ 业务服务调用     │
                    └─────────────────┘
```

## 核心组件

### 1. irobot_iot_platform
- 平台抽象层，实现ModelIotNetwork接口
- 管理TaskExecute和IPCWrapper的生命周期
- 提供数据推送接口
- 不直接处理SDK初始化，委托给TaskExecute

### 2. irobot_task_execute
- 消息处理核心组件
- 负责IPC SDK初始化和回调注册
- 使用Protocol::protocol_map进行命令映射
- 调用BusinessService执行具体业务逻辑
- 支持耗时任务的异步处理

### 3. irobot_message_parser
- JSON消息解析器
- 消息格式验证
- 响应消息构建

### 4. irobot_ipc_wrapper
- IPC通信封装
- 基于Unix Socket的进程间通信
- 异步消息接收

## 消息处理流程

### 1. 消息接收
```
IPC消息 → irobot_ipc_wrapper → 静态回调函数 → ProcessReceivedMessage()
```

### 2. 消息解析
```
JSON字符串 → irobot_message_parser → ParseResult(命令+数据)
```

### 3. 协议映射
```
命令 → Protocol::protocol_map查找 → 获取iot_cmd枚举值
```

### 4. 协议转换
```
JSON数据 → CovertToProtocolData() → LDCtrlCmd::ProtocolAnyType
```

### 5. 业务执行
```
协议数据 → BusinessService::Instance()->exec_handle() → 执行结果
```

### 6. 响应返回
```
执行结果 → 构建响应JSON → 通过IPC发送
```

## 消息格式

### 请求消息格式
```json
{
    "command": "volume_ctl",
    "data": {
        "volume": 80
    },
    "timestamp": 1234567890,
    "message_id": "msg_001"
}
```

### 响应消息格式
```json
{
    "command": "volume_ctl",
    "success": true,
    "timestamp": 1234567890,
    "response": {
        "ret": 0,
        "cmd": "volume_ctl",
        "timestamp": 1234567890
    }
}
```

### 错误响应格式
```json
{
    "command": "unknown_command",
    "success": false,
    "timestamp": 1234567890,
    "error_code": -4,
    "error_message": "Unknown command: unknown_command"
}
```

## 支持的命令

iRobot IoT支持所有在`Protocol::protocol_map`中定义的命令，包括但不限于：

### 常用命令示例
- `volume_ctl` - 音量控制
- `param_set` - 参数设置
- `distribute_net` - 网络分发
- `voice_set` - 语音设置
- `ota_start` - OTA升级
- `silent_ota` - 静默OTA升级

### 命令处理特性
- **协议映射驱动**：只处理Protocol::protocol_map中定义的命令
- **统一处理流程**：所有命令都通过相同的协议转换和业务服务调用流程
- **耗时任务支持**：对于`voice_set`、`ota_start`、`silent_ota`等耗时任务，支持异步处理
- **重复执行防护**：防止同一耗时命令重复执行

## 使用方法

### 1. 基本使用
```cpp
#include "irobot_iot_platform.h"

int main() {
    // 创建平台实例
    auto platform = std::make_shared<iRobot::Iot::iRobotIotPlatFrom>();
    
    // 初始化（会自动初始化SDK和注册回调）
    platform->OnInit();
    
    // 启动
    platform->Start();
    
    // 推送数据
    const char* data = "{\"test\": \"data\"}";
    platform->PushData(data, strlen(data));
    
    // 等待处理
    SleepMs(5000);
    
    // 停止
    platform->Stop();
    
    return 0;
}
```

### 2. 初始化流程
```cpp
// 1. 创建TaskExecute实例
task_execute_ = std::make_shared<iRobotTaskExecute>(ipc_wrapper_);

// 2. 初始化（包含SDK初始化和回调注册）
task_execute_->Init();

// 3. 启动
task_execute_->Start();
```

### 3. 消息处理示例
```cpp
// 接收到的IPC消息
{
    "command": "volume_ctl",
    "data": {"volume": 80}
}

// 处理流程：
// 1. 解析消息 → ParseResult
// 2. 查找协议映射 → Protocol::protocol_map["volume_ctl"]
// 3. 协议转换 → CovertToProtocolData()
// 4. 业务执行 → BusinessService::Instance()->exec_handle()
// 5. 返回结果 → {"ret": 0, "cmd": "volume_ctl", ...}
```

## 配置参数

### IPC Socket路径
```cpp
#define IROBOTSDK_DEFAULT_UPSTREAM_SOCKET_PATH    "/tmp/irobotsdk_ipc_socket.upstream"
#define IROBOTSDK_DEFAULT_DOWNSTREAM_SOCKET_PATH  "/tmp/irobotsdk_ipc_socket.downstream"
```

### 心跳超时时间
```cpp
static constexpr uint64_t HEARTBEAT_TIMEOUT_MS = 30000;  // 30秒
```

## 错误码定义

| 错误码 | 描述 |
|--------|------|
| 0 | 成功 |
| -1 | JSON解析错误 |
| -2 | 命令正在执行中 |
| -4 | 未知命令（不在协议映射中） |
| 100 | 协议转换失败 |
| 100 | 耗时命令重复执行 |

## 线程安全

- 所有公共接口都是线程安全的
- 使用互斥锁保护共享资源
- 支持多线程并发处理消息
- 耗时任务使用独立线程异步执行

## 与AWS IoT的一致性

### 1. 协议映射一致性
- 使用相同的`Protocol::protocol_map`
- 支持所有AWS IoT支持的命令

### 2. 协议转换一致性
- 使用相同的`Protocol::ProtocolCovert`
- 相同的转换逻辑和错误处理

### 3. 业务服务一致性
- 使用相同的`BusinessService::Instance()->exec_handle()`
- 相同的耗时任务处理逻辑

### 4. 处理流程一致性
- 相同的消息处理流程
- 相同的错误处理机制

## 性能优化

- 使用智能指针管理内存
- 异步消息处理
- 协议映射快速查找
- 耗时任务异步执行
- 重复执行防护机制

## 扩展性

- 协议映射驱动，易于添加新命令
- 模块化设计，易于扩展
- 与AWS IoT保持一致的扩展方式
- 配置驱动的行为

## 调试和日志

系统提供详细的日志输出：
- DEBUG级别：详细的消息处理信息
- INFO级别：重要的状态变化
- WARN级别：警告信息
- ERROR级别：错误信息

### 关键日志点
```cpp
LOGI("iRobotTaskExecute created");
LOGI("IPC SDK initialized successfully with callbacks");
LOGD("Processing received message: %s", json_str.c_str());
LOGE("Command not found in protocol map: %s", parse_result.command.c_str());
```

## 开发历史

### 版本演进
1. **初始版本**：实现基本的IPC消息处理
2. **协议同步**：与AWS IoT保持一致的协议处理逻辑
3. **架构简化**：移除默认命令处理器，采用协议映射驱动
4. **最终版本**：优化初始化流程，完善错误处理

### 关键设计决策
- **SDK初始化位置**：在TaskExecute::Init()中完成，而不是在平台层
- **回调注册方式**：使用静态函数和静态实例指针解决C++到C的回调问题
- **协议处理方式**：采用协议映射驱动，与AWS IoT保持一致
- **错误处理策略**：未知命令直接返回错误，不尝试默认处理

## 注意事项

1. **协议映射**：只有Protocol::protocol_map中定义的命令才会被处理
2. **SDK初始化**：必须在TaskExecute::Init()中完成，包含回调注册
3. **耗时任务**：voice_set、ota_start、silent_ota等命令支持异步处理
4. **重复执行**：系统会自动防止耗时命令的重复执行
5. **错误处理**：未知命令会直接返回错误，不会尝试默认处理 
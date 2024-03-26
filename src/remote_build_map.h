
#pragma once

typedef enum {
    REMOTE_BUILD_MAP_NULL,              // 初始化
    REMOTE_BUILD_MAP_START,             // APP遥控建图开始
    REMOTE_BUILD_MAP_PROCESS,           // APP遥控建图过程中
    REMOTE_BUILD_MAP_SUBGRAPH_COMPLETE, // APP遥控建图子图完成
    REMOTE_BUILD_MAP_PAUSE,             // APP遥控建图暂停
    REMOTE_BUILD_MAP_STOP,              // APP遥控建图结束
} remote_build_map_status;

class RemoteBuildMap {
private:
    bool is_thread_running{false};
    remote_build_map_status build_map_event;

public:
    RemoteBuildMap();
    ~RemoteBuildMap();
    void Init();
    void Start();
    void Stop();
    void Process();
};

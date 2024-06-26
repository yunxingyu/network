#ifndef _WIFI_CLIENT_H_
#define _WIFI_CLIENT_H_

#include <thread>

#include "event_bus.h"
#include "occupancy_msg.h"
#include "shm_mod.h"
#include "shm_mpmc_frame.h"
#include "shm_path.h"
#include "shm_navi_map.h"
#include "system_log.h"
#include <functional>
#include <inttypes.h>
#include <map>
#include <vector>
#pragma pack(push, 1)   // 让编译器对这个结构作1字节对齐
#define SEND_CUR_PATH_POINT_NUM 32 // 实时路径滑窗发送的点数
enum {
    DT_PATH=1,           // data_type:路径
    DT_REMOTE_MAP,     // data_type:遥控地图
    DT_PRECEPTION_MAP, // data_type:感知地图
};
typedef struct {
    uint32_t header_len;    // 头部长度
    uint32_t data_type;     // 数据类型：1:路径;2:遥控地图;3感知地图
    uint32_t data_len;      // 有效数据长度
    uint32_t total_pos;     // 本包数据全部路径点数
    uint32_t start_pos;     // 本包数据起始路径点位数
    uint64_t id;            // 数据ID
    uint64_t time_stamp;    // 发送时候的时间戳
} s_data_head_t;
#pragma pack(pop)   // 取消1字节对齐，恢复为默认4字节对齐

#define WIFI_CLIENT WifiClient::GetInstance()
class WifiClient {
public:
    static WifiClient *GetInstance();
    explicit WifiClient();
    ~WifiClient();

    int Init();

    bool Start(void);
    void Stop(void);
    void SetSendAllPathFlag(bool status);
    bool Isconnected(void);

private:
    int SendData(const uint8_t *log_buffer, int32_t log_buffer_len, int flag, int time_out = 15, int32_t count = 3);

    int PushPerceptionMap(void);
    int PushMap(void);
    bool PushPath(bool all_path = false);
    uint32_t path_offset_{0}; ///< 路径总长度
    uint64_t path_id_{0};     ///< 路径ID
    MowPath mow_path_;
    MapData map_data_;
    void PushLocalDataToApp(void);
    void ControlProcessThread(void);
private:
    bool isconnected{false};
    static WifiClient *instance_;
    static std::mutex instance_mutex_;
    void *zmq_context_{NULL};
    void *control_pull_socket_{NULL};
    void *log_pub_socket_{NULL};

    bool control_thread_status_{false};
    std::thread control_thread_;
    ShmMod shm_mod_;
    typedef std::function<int32_t(const LogHead *log_data)> ProcssFunction;
    std::map<int32_t, ProcssFunction> mod_process_map_;
    EventBus evb_;

    bool push_log_thread_status_{false};
    std::thread push_log_thread_;
    const int32_t log_head_len_{sizeof(LogHead)};
    int32_t buffer_size_{0};
    uint8_t *frame_buffer_{NULL};
    perception_map::GridMapInfo perception_map_info_;
    std::vector<perception_map::OccupancyGrid> perception_map_;
    bool send_all_path{false};
    
    s_data_head_t app_data_head{0};
    std::vector<char> global_buffer;
};

#endif // _MOWER_DEBUGER_SERVICE_H_

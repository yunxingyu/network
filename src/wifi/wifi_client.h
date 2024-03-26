#ifndef _WIFI_CLIENT_H_
#define _WIFI_CLIENT_H_

#include <thread>

#include "event_bus.h"
#include "occupancy_msg.h"
#include "shm_mod.h"
#include "shm_mpmc_frame.h"
#include "shm_path.h"
#include "system_log.h"
#include <functional>
#include <inttypes.h>
#include <map>
#include <vector>
class WifiClient {
public:
    explicit WifiClient(LogHead log_head, int32_t buffer_size);
    ~WifiClient();

    int Init(bool enable_debuger_stream);

    bool Start(void);
    void Stop(void);

private:
    int32_t ChassisCtl(const LogHead *log_data);
    int32_t MowerCtl(const LogHead *log_data);
    int ControlProcess(const LogHead *log_info);

    void ControlProcessThread(void);

    int SendData(const uint8_t *log_buffer, int32_t log_buffer_len, int flag, int time_out = 15, int32_t count = 3);

    int PushPerceptionMap(void);

    bool PushPath(void);
    uint32_t path_offset_{0}; ///< 路径总长度
    uint64_t path_id_{0};     ///< 路径ID
    MowPath mow_path_;

    void PushLocalLogToDebuger(void);

private:
    bool enable_debuger_stream_{false};
    void *zmq_context_;
    void *control_pull_socket_;
    void *log_pub_socket_;

    bool control_thread_status_{false};
    std::thread control_thread_;
    ShmMod shm_mod_;
    typedef std::function<int32_t(const LogHead *log_data)> ProcssFunction;
    std::map<int32_t, ProcssFunction> mod_process_map_;
    EventBus evb_;

    bool push_log_thread_status_{false};
    std::thread push_log_thread_;
    const int32_t log_head_len_{sizeof(LogHead)};
    int32_t buffer_size_;
    uint8_t *frame_buffer_{NULL};
    ShmMpmcFrame::Frame log_frame_;
    ShmMpmcFrame log_consumer_;

    LogHead send_log_head_;
    perception_map::GridMapInfo perception_map_info_;
    std::vector<perception_map::OccupancyGrid> perception_map_;
};

#endif // _MOWER_DEBUGER_SERVICE_H_

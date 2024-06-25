
#pragma once
#include "inttypes.h"
#include "json_keypath.h"
#include "occupancy_msg.h"
#include "shm_mod.h"
#include "shm_mpmc_frame.h"
#include "shm_path.h"
#include "shm_perception_map.h"
#include <map>
#include <vector>
#include <stdarg.h>

#define JSON_STR_BUF_SIZE (16 * 1024)
#define CMD_DATA_BUF_SIZE 1024
#define CMD_BUF_SIZE 1024
#define GLOBAL_POST_BUFF_SIZE (300 * 1024)
#define LZ4_BUFF_SIZE (300 * 1024)
#define BASE64_BUFF_SIEZ (300 * 1024)
#define TEXT_LOG_SIZE (4 * 1024 * 1024)
typedef struct {           // 为了兼容一代的app尽量不修改一代的结构体，修改变量的含义
    int32_t header_len;    // sizeof(PathHeader);
    uint32_t mow_task_cnt; // 割草任务次数的累计，用于校验实时路径和历史路径是不是同一个包
    int32_t pack_index;    // 当前路径包
    int32_t pack_max;      // 单包有效路径点数
    int32_t data_len;      // 路径数据pathdata总的大小，为pack_max*sizeof(pose2D)
    int32_t start_pos;     // 本包路径数据起始计数，//全量为0增量为动态变化的第n个路径点
    int32_t init_x;        // x坐标点
    int32_t init_y;        // y坐标点
    int32_t angle;         // 位姿角度，
    uint32_t time_stamp;   // 发送时候的时间戳
} file_data_head_t;
typedef struct {
    uint32_t mow_cnt;         // 割草次数，单位次
    uint32_t mow_time;        // 割草时间，单位ms
    uint16_t mowing_area;     // 割草面积
    float mowing_progress;    // 割草进度
    uint16_t charge_cnt;      // 割草任务中的充电次数
    uint64_t charge_time;     // 割草任务充电时长，单位ms
    Pose2D pos;               // 当前机器位置
    ModRtcFb rtc;             // 割草开始时间，RTC
    std::string sn;           // 机器的SN
    uint16_t start_cause;     // 此次割草任务开始的原因:按键，app，预约割草
    uint16_t finish_cause;    // 此次割草任务结束原因:割草完成，人为按键关机，被困休眠关机
    uint16_t mow_mode;        // 割草类型:全局割草，划区割草，预约割草
    std::string map_name;     // 地图名字
    std::string path_name;    // 路径名字
} mow_record_data;

#define BASECOMPONENT BaseComponent::GetInstance()
class BaseComponent :public JsonKeyPath{
public:
    BaseComponent();
    ~BaseComponent();
    static BaseComponent *GetInstance();
    //局部发送
    char *PropertyToJson(int date_num, const char *key_path, ...);
    //全局发送
    char *PropertyToJson(void);
    void SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len), void *user_arg = NULL);
    int32_t ParseCmd(const char *cmd_json_data);
    char *json_string_buffer_, *cmd_data_buffer_, *cmd_;
    int32_t max_json_string_len_;
    cJSON *response_json_;
    int32_t cmd_len_;
    char *GetPathData(uint32_t increment, int32_t *len);
    char *GetHistoryPathData(int32_t *len);
    char *GetPerceptionMapData(int32_t *len);
    char *GetRecordData(int32_t *len);
    char *GetRemoteMapData(int32_t *len);
    char *GetTextLogData(const char *filename, int32_t *len);
    int32_t (*new_ctrl_msg_callback_)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len);
    void *new_ctrl_msg_callback_user_arg_;
    void SetSn(const std::string& sn) { sn_ = sn; }
    void SetStartTime();
    void SetMapName(const std::string &name) { mow_record.map_name = name; }
    void SetPathName(const std::string &name) { mow_record.path_name = name; }
public:
    bool is_need_update_record_{false};     // 是否需要更新割草记录
private:
    ShmMod shm_mod_;
    static BaseComponent *instance;
    perception_map::GridMapInfo perception_map_info_;
    std::vector<perception_map::OccupancyGrid> perception_map_;
    MowPath mow_path_;
    MapData map_data_;
    file_data_head_t s3_file_head = {0};
    std::vector<char> lz4_buffer;
    std::vector<char> base64_buffer;
    std::vector<char> global_buffer;
    mow_record_data mow_record = {0};
    std::string sn_ = "";
};

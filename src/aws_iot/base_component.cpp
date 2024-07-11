#include "base_component.h"
#include "base64_encode.h"
#include "date_time.h"
#include "file_utils.h"
#include "jsoncpp/json/json.h"
#include "jsoncpp/jsonparse.h"
#include "ld_log.h"
#include "lz4.h"
#include "shm_cfg.h"
#include "shm_navi_map.h"
#include <sstream>
#include <unistd.h>
#include <stdio.h>
#include <stdarg.h>

BaseComponent *BaseComponent::instance = nullptr;
BaseComponent *BaseComponent::GetInstance() {
    if (instance == nullptr)
        instance = new BaseComponent();
    return instance;
}

BaseComponent::BaseComponent() {
    extern const unsigned char _binary_iot_json_start[];
    extern const unsigned char _binary_iot_json_end[];
    uintptr_t _binary_iot_json_size = (uintptr_t)_binary_iot_json_end - (uintptr_t)_binary_iot_json_start;
    json_root_ = cJSON_ParseWithLength((const char *)_binary_iot_json_start, _binary_iot_json_size);
    new_ctrl_msg_callback_ = NULL;
    new_ctrl_msg_callback_user_arg_ = NULL;
    response_json_ = cJSON_Parse("{\"state\":{\"reported\":{\"cmd\":\"xxxxxxxxxxxxxxxxxxxxxxx\",\"state\":0}}}");

    cmd_data_buffer_ = new char[CMD_DATA_BUF_SIZE];
    json_string_buffer_ = new char[JSON_STR_BUF_SIZE];
    cmd_ = new char[CMD_BUF_SIZE];
    max_json_string_len_ = 0;
    cmd_len_ = 0;
}

BaseComponent::~BaseComponent() {
    if (json_root_) cJSON_Delete(json_root_);
    if (json_string_buffer_ != NULL) delete[] json_string_buffer_;
    if (cmd_data_buffer_ != NULL) delete[] cmd_data_buffer_;
    if (response_json_ != NULL) cJSON_Delete(response_json_);
}

void BaseComponent::SetNewCtrlMsgCallback(int32_t (*callback)(void *user_arg, const char *ctrl_cmd, const char *cmd_data, int32_t cmd_len_), void *user_arg) {
    new_ctrl_msg_callback_ = callback;
    new_ctrl_msg_callback_user_arg_ = user_arg;
}

int32_t BaseComponent::ParseCmd(const char *cmd_json_data) {
    memset(cmd_, 0, CMD_BUF_SIZE);
    memset(cmd_data_buffer_, 0, CMD_DATA_BUF_SIZE);
    cJSON *root = cJSON_Parse((const char *)cmd_json_data);
    if (root != NULL) {
        cJSON *state = cJSON_GetObjectItem(root, "state");
        cJSON *desired = cJSON_GetObjectItem(state, "desired");
        cJSON *cmd_node = cJSON_GetObjectItem(desired, "cmd");
        cJSON *data_node = cJSON_GetObjectItem(desired, "data");
        if (cmd_node != NULL && cJSON_IsString(cmd_node)) {
            memcpy(cmd_, cmd_node->valuestring, strlen(cmd_node->valuestring));
            if (data_node) {
                if (cJSON_IsNumber(data_node)) {
                    memcpy(cmd_data_buffer_, &data_node->valueint, sizeof(int32_t));
                    cmd_len_ = sizeof(int32_t);
                } else if (cJSON_IsArray(data_node)) { //弄成通用接口，如果是还嵌套了结构体直接返回，在外面做处理
                    cJSON_PrintPreallocated(data_node, cmd_data_buffer_, CMD_DATA_BUF_SIZE, 1);
                    cmd_len_ += strlen(cmd_data_buffer_);
                } else if (cJSON_IsObject(data_node)) {
                    cJSON_PrintPreallocated(data_node, cmd_data_buffer_, CMD_DATA_BUF_SIZE, 1);
                    cmd_len_ += strlen(cmd_data_buffer_);
                } else if (cJSON_IsString(data_node)) {
                    strncpy(cmd_data_buffer_, data_node->valuestring, CMD_DATA_BUF_SIZE);
                    cmd_data_buffer_[CMD_DATA_BUF_SIZE - 1] = 0;
                    cmd_len_ = strlen(data_node->valuestring);
                } else if (cJSON_IsBool(data_node)) {
                    cmd_data_buffer_[0] = data_node->type & cJSON_True ? 1 : 0;
                    cmd_len_ = 1;
                } else {
                    LOGE("data_node type error\n");
                }
            }
            cJSON_Delete(root);
            return 0;
        }
        cJSON_Delete(root);
        return -1;
    }
    return -2;
}
char *BaseComponent::PropertyToJson(void) {
    cJSON *node = NULL;
    cJSON *head = cJSON_CreateObject();
    if (Get("/", &node) == false) return NULL;
    if (cJSON_PrintPreallocated(node, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return NULL;
    int32_t len = strlen(json_string_buffer_);
    if (len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    LOGI("global_data:\n%s\n", json_string_buffer_);
    cJSON_Delete(head);
    return json_string_buffer_;
}

char *BaseComponent::PropertyToJson(int date_num, const char *key_path, ...) {
    cJSON *head = cJSON_CreateObject();
    if (head == nullptr) return nullptr;
    cJSON *state = cJSON_CreateObject();
    if (state == nullptr) return nullptr;
    cJSON *reported = cJSON_CreateObject();
    if (reported == nullptr) return nullptr;

    va_list args;
    va_start(args, key_path);
    const char *param_str = key_path;
    int index = 0;
    while (param_str != nullptr &&  *param_str != '\0' && index < date_num) {
        LOGI("index:%d, date_num:%d, %s\n", index, date_num, param_str);
        if (strcmp(param_str, "") == 0) {
            param_str = va_arg(args, const char *);
            index++;
            break;
        }
        std::string str(param_str);
        std::string node_str;
        // 去除字符串末尾的斜杠（如果有的话）
        if (!str.empty() && str.back() == '/') {
            str.pop_back();
        }
        size_t pos = str.find_last_of('/');

        if (pos != std::string::npos) {
            // 截取最后一个斜杠之后的部分
            node_str = str.substr(pos + 1);
            LOGI("Node name: %s", node_str.c_str());
        } else {
            // 如果没有找到斜杠，说明整个字符串就是我们要找的节点名
            node_str = str;
            LOGI("Node name: %s (no slash found, assuming whole string is the node name)", node_str.c_str());
        }
        cJSON *node = nullptr;
        if (Get(param_str, &node) == false) break;
        if (node == nullptr) break;

        cJSON *data = nullptr;
        if (cJSON_GetObjectItemCaseSensitive(node, node_str.c_str()) == nullptr) {
            data = cJSON_Duplicate(node, 1); // 复制整个node对象
        } else {
            data = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str()), 1); // 复制整个node对象
        }
        if (data == nullptr) break;
        if (cJSON_AddItemToObject(reported, node_str.c_str(), data) == false) break;
        param_str = va_arg(args, const char *);
        if (param_str == nullptr) break;
        index++;
        if (index == 2) break;
    }
    va_end(args);
    
    if (reported == nullptr) return nullptr;
    if (cJSON_AddItemToObject(state, "reported", reported) == false) return nullptr;
    if (state == nullptr) return nullptr;
    if (cJSON_AddItemToObject(head, "state", state) == false) return nullptr;
    if (head == nullptr) return nullptr;
    char *json_string = cJSON_Print(head);

    cJSON_Delete(head);

    return json_string;
}

/**
 * @brief 获取路径信息
 * @param increment 路径点个数
 * @param len 
 * @return char* 
 */
char *BaseComponent::GetPathData(uint32_t increment, int32_t *len) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return nullptr;
    }
    uint32_t total_pos = mow_path_.path_len;
    if (SHM_PATH->GetPathPoint(increment, mow_path_) == false) {
        return nullptr;
    }
    uint32_t all_path_len = mow_path_.path_len;
    if (last_start_pos + last_send_pos == total_pos) {
        return nullptr;
    }
    uint32_t cur_start_pos = (total_pos <= increment) ? 0 : total_pos - mow_path_.path_len; // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数
    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return nullptr;
    }
    LOGD("total_pos:%d,last_start_pos:%d,cur_start_pos:%d",total_pos, last_start_pos, cur_start_pos);

    int32_t head_len = sizeof(file_data_head_t);
    int path_len = all_path_len * sizeof(Point2D);
    file_data_head_t s3_file_head;
    s3_file_head.header_len = head_len;
    s3_file_head.mow_task_cnt = 0;
    s3_file_head.pack_index = 0;
    s3_file_head.pack_max = all_path_len; // 有效路径点数
    s3_file_head.data_len = path_len;     // 有效点数所占字节数单位B
    s3_file_head.time_stamp = NowMs();
    s3_file_head.init_x = mow_path_.path_points[0].x;
    s3_file_head.init_y = mow_path_.path_points[0].y;
    s3_file_head.angle = 0;
    s3_file_head.start_pos = cur_start_pos; // 起始点位 0[全部]
    last_start_pos = s3_file_head.start_pos;
    last_send_pos = s3_file_head.pack_max;
    // 使用std::vector来存储合并后的数据
    size_t total_len = head_len + path_len;

    // 路径数据不需要压缩
    lz4_buffer.clear();
    base64_buffer.clear();
    lz4_buffer.resize(total_len);
    base64_buffer.resize(total_len * 2);
    memcpy(lz4_buffer.data(), &s3_file_head, head_len);
    memcpy(lz4_buffer.data() + head_len, (const char *)mow_path_.path_points.data(), path_len);
    // int32_t lz4_out_len = LZ4_compress_default((const char *)mow_path_.path_points.data(), (char *)(lz4_buffer.data() + head_len), path_len, new_size);
    LOGI("head_len:%d, all_path_len:%d, path_len:%d, total_len:%d", head_len, all_path_len, path_len, total_len);
    LOGD("head_len:%d\nx:%d\ny:%d,\ndata_len:%d\ntimestamp:%d\nstart_pos:%d", s3_file_head.header_len, s3_file_head.init_x, s3_file_head.init_y,
         s3_file_head.data_len, s3_file_head.time_stamp, s3_file_head.start_pos);

    base64_encode((const uint8_t *)lz4_buffer.data(), total_len, base64_buffer.data());
    *len = strlen(base64_buffer.data());
    return base64_buffer.data();
}

char *BaseComponent::GetHistoryPathData(int32_t *len) {
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        LOGE("GetAllPathPoint failed");
        return nullptr;
    }
    uint32_t all_path_len       = mow_path_.path_len;
    int32_t head_len            = sizeof(file_data_head_t);
    int path_len                = all_path_len * sizeof(Point2D);
    file_data_head_t s3_file_head;
    s3_file_head.header_len     = head_len;
    s3_file_head.mow_task_cnt   = 0;
    s3_file_head.pack_index     = 0;
    s3_file_head.pack_max       = all_path_len; // 有效路径点数
    s3_file_head.data_len       = path_len;     // 有效点数所占字节数单位B
    s3_file_head.start_pos      = 0; // 起始点位 0[全部]
    s3_file_head.time_stamp     = NowMs();
    s3_file_head.init_x         = mow_path_.path_points[0].x;
    s3_file_head.init_y         = mow_path_.path_points[0].y;
    s3_file_head.angle          = 0;
    size_t total_len            = head_len + path_len;

    // 路径数据不需要压缩
    totalpath_buffer.clear();
    totalpath_buffer.resize(total_len);
    memcpy(totalpath_buffer.data(), &s3_file_head, head_len);
    memcpy(totalpath_buffer.data() + head_len, (const char *)mow_path_.path_points.data(), path_len);
    LOGI("head_len:%d, all_path_len:%d, path_len:%d, total_len:%d", head_len, all_path_len, path_len, total_len);
    LOGD("head_len:%d\nx:%d\ny:%d,\ndata_len:%d\ntimestamp:%d\nstart_pos:%d", s3_file_head.header_len, s3_file_head.init_x, s3_file_head.init_y,
         s3_file_head.data_len, s3_file_head.time_stamp, s3_file_head.start_pos);
    *len = total_len;
    return totalpath_buffer.data();
}

char *BaseComponent::GetRemoteMapData(int32_t *len) {
    int32_t ret = SHM_NAVIMAP->getRemoteMapFromShm(map_data_);
    LOGD("map data get ret = %d", ret);
    // LOGI("ret:%d,offset:%d,path_size:%d,path_len:%d", ret, map_data_.GetId, mow_path_.path_points.size(), mow_path_.path_len);
    if (ret) {
        uint32_t map_len = map_data_.MapSize();
        MapParam map_param = map_data_.GetMapParam();
        uint32_t has_one = 0;
        for (uint32_t i = 0; i < map_len; i++) {
            if (map_data_.GetMapDataPtr()[i] != 0) {
                has_one++;
            }
        }
        LOGI("one has:%u,map_len:%u,map_id:%lu,width:%u,height:%u,resolution::%f",has_one, map_len, map_data_.GetId(), map_data_.Width(), map_data_.Height(), map_data_.GetMapParam().resolution_);
        LOGI("id:%d,x_min:%f,y_min:%f", map_param.GetId(), map_param.x_min_, map_param.y_min_);
 
        int32_t head_len = sizeof(file_data_head_t);
        int32_t info_len = sizeof(MapParam);
        size_t new_size = (map_len + info_len + head_len);
        file_data_head_t s3_file_head;
        s3_file_head.header_len = head_len + info_len;
        s3_file_head.mow_task_cnt = 0;
        s3_file_head.pack_index = head_len;
        s3_file_head.pack_max = info_len;
        s3_file_head.data_len = map_len;
        s3_file_head.time_stamp = NowMs();
        s3_file_head.init_x = 0;
        s3_file_head.init_y = 0;
        s3_file_head.angle = 0;
        s3_file_head.start_pos = 0;
        map_buffer.clear();

        LOGI("head_len:%d,info_len:%d,map_len:%u,new_size:%d", head_len, info_len, map_len, new_size);
        map_buffer.resize(new_size);
        memcpy(map_buffer.data(), &s3_file_head, head_len);
        memcpy(map_buffer.data() + head_len, &map_param, info_len);

        // int LZ4_compress_default(const void* source, void* dest, int inputSize,int maxOutputSize); 源数据指针、缓冲区指针、源数据大小、缓冲区最大空间
        int32_t lz4_out_len = LZ4_compress_default((const char *)map_data_.GetMapDataPtr(), (char *)(map_buffer.data() + head_len + info_len), map_len, new_size);
        *len = lz4_out_len + head_len + info_len;
        return map_buffer.data();
    }
    return NULL;
}

char *BaseComponent::GetRecordData(int32_t *len) {
    if (is_need_update_record_ == true) {
        // 更新本地割草记录
        if (SHM_PATH->GetMowTime(mow_record.mow_time) == false) {
            LOGD("get mow_time fail");
            return nullptr;
        }
        if (SHM_PATH->GetMowArea(mow_record.mowing_area) == false) {
            LOGD("get mowing_area fail");
            return nullptr;
        }
        if (SHM_PATH->GetRechargeTime(mow_record.charge_cnt) == false) {
            LOGD("get charge_cnt fail");
            return nullptr;
        }
        if (SHM_PATH->GetEndReason(mow_record.finish_cause) == false) {
            LOGD("get finish_cause fail");
            return nullptr;
        }
        mow_record.mow_cnt++;
        mow_record.mowing_progress = 100;
        mow_record.charge_time = 0;
        mow_record.pos.x = 0;
        mow_record.pos.y = 0;
        ModFusionPoseFb fusion_pose_fb;
        shm_mod_.GetModByID(MOD_ID_FUSION_POSE_FB, &fusion_pose_fb);
        mow_record.pos = Pose2D(fusion_pose_fb.trans_x / 1000.0f, fusion_pose_fb.trans_y / 1000.0f, fusion_pose_fb.yaw / 1000.0f);
        mow_record.sn = sn_;
        // TODO:charge_time,start_cause,mow_mode
    }
    
    Json::Value pos;
    pos["x"]        = mow_record.pos.x;
    pos["y"]        = mow_record.pos.y;
    pos["angle"]    = 0;
    Json::Value rtc;
    rtc["year"]     = mow_record.rtc.Year;
    rtc["month"]    = mow_record.rtc.Month;
    rtc["date"]     = mow_record.rtc.Date;
    rtc["weekday"]  = mow_record.rtc.WeekDay;
    rtc["hour"]     = mow_record.rtc.Hours;
    rtc["min"]      = mow_record.rtc.Minutes;
    rtc["sec"]      = mow_record.rtc.Seconds;
    rtc["rtc"]      = mow_record.rtc.power;
    
    // 创建一个Json::Value对象作为根对象
    Json::Value root;
    // 为mow_record_data创建一个子对象
    Json::Value mow_record_data;
    mow_record_data["mow_cnt"]          = mow_record.mow_cnt;
    mow_record_data["charge_cnt"]       = mow_record.charge_cnt;
    mow_record_data["mow_time"]         = mow_record.mow_time;
    mow_record_data["mowing_area"]      = mow_record.mowing_area * 0.05 * 0.05;
    mow_record_data["mowing_progress"]  = mow_record.mowing_progress;
    mow_record_data["start_cause"]      = mow_record.start_cause;
    mow_record_data["finish_cause"]     = mow_record.finish_cause;
    mow_record_data["mow_mode"]         = mow_record.mow_mode;
    mow_record_data["sn"]               = mow_record.sn.c_str();
    mow_record_data["map_name"]         = mow_record.map_name.c_str();
    mow_record_data["path_name"]        = mow_record.path_name.c_str();
    mow_record_data["pos"]              = pos;
    mow_record_data["tm"]               = rtc;

    // 将mow_record_data添加到根对象中
    root["mow_record_data"] = mow_record_data;

    Json::StreamWriterBuilder writer;
    std::string json_string = Json::writeString(writer, root);
    global_buffer.resize(strlen(json_string.c_str()));
    memcpy(global_buffer.data(),json_string.c_str(),strlen(json_string.c_str()));
    *len = json_string.length();

    return global_buffer.data();
}

void BaseComponent::SetStartTime() {
    shm_mod_.GetModByID(MOD_ID_RTC_FB, &mow_record.rtc);
}

char *BaseComponent::GetTextLogData(const char *filename, int32_t *len) {
    int data_len = FileUtils::GetFileSize(filename);
    if (data_len <= 0) {
        *len = 0;
        return nullptr;
    }
    log_buffer.clear();
    log_buffer.resize(data_len);
    FileUtils::ReadBinaryFile(filename, log_buffer.data(), data_len);
    *len = data_len;
    LOGD("log:%s, %d, %d", filename, log_buffer.size(), data_len);
    return log_buffer.data();
}
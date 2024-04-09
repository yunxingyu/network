#include "base_component.h"
#include "base64_encode.h"
#include "date_time.h"
#include "file_utils.h"
#include "ld_log.h"
#include "lz4.h"
#include "shm_cfg.h"
#include <sstream>
#include <unistd.h>
BaseComponent *BaseComponent::instance = nullptr;
BaseComponent *BaseComponent::GetInstance() {
    if (instance == nullptr)
        instance = new BaseComponent();
    return instance;
}

BaseComponent::BaseComponent() {
    extern const unsigned char _binary_iot_json_start[];
    extern const unsigned char _binary_iot_json_end[];
    int32_t _binary_iot_json_size = _binary_iot_json_end - _binary_iot_json_start;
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
char *BaseComponent::PropertyToJson(const char *key_path) {
    cJSON *node = NULL;
    cJSON *head = cJSON_CreateObject();
    cJSON *state = cJSON_CreateObject();
    cJSON *property = cJSON_CreateObject();
    // 将char*转换为std::string
    std::string str(key_path);
    std::string node_str;

    // 去除字符串末尾的斜杠（如果有的话）
    if (!str.empty() && str.back() == '/') {
        str.pop_back(); // 移除最后一个字符（斜杠）
    }

    // 现在，无论原字符串是否以斜杠结尾，str都不应该以斜杠结尾
    size_t pos = str.find_last_of('/');

    if (pos != std::string::npos) {
        // 截取最后一个斜杠之后的部分
        node_str = str.substr(pos + 1);
        // LOGI("Node name: %s", node_str.c_str());
    } else {
        // 如果没有找到斜杠，说明整个字符串就是我们要找的节点名
        node_str = str;
        LOGI("Node name: %s (no slash found, assuming whole string is the node name)", node_str.c_str());
    }

    if (Get(key_path, &node) == false) return NULL;
    cJSON *data = NULL;
    if(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str())==NULL){
        data = cJSON_Duplicate(node, 1); // 复制整个node对象
    }else{
        data = cJSON_Duplicate(cJSON_GetObjectItemCaseSensitive(node, node_str.c_str()), 1); // 复制整个node对象
    }
    // char *a_str = NULL;
    // a_str = cJSON_Print(node);
    // printf("%s", a_str);
    // free(a_str);
    cJSON_AddItemToObject(property, node_str.c_str(),data);
    cJSON_AddItemToObject(state, "reported", property);
    cJSON_AddItemToObject(head, "state", state);
    // cJSON_AddItemReferenceToObject();
    if (cJSON_PrintPreallocated(head, json_string_buffer_, JSON_STR_BUF_SIZE, 0) == 0) return NULL;
    int32_t len = strlen(json_string_buffer_);
    if (len > max_json_string_len_) {
        max_json_string_len_ = len;
        LOGD("max_json_string_len_ = %d\n", max_json_string_len_);
    }
    // LOGD("key_path:%s\n", key_path);
    // LOGI("json_str:%s\n", json_string_buffer_);
    cJSON_Delete(head);
    return json_string_buffer_;
}

char *BaseComponent::GetPathData(uint32_t increment, int32_t *len) {
    static uint32_t all_path_len = -1;
    int start_offset = 0;
    int32_t head_len = sizeof(file_data_head_t);
    start_offset = (increment == 0) ? 0 : increment;
    int ret = SHM_PATH->GetPathPoint(start_offset, mow_path_);
    if (ret) {
        if (all_path_len == mow_path_.path_len) {
            return NULL;
        }
        all_path_len = mow_path_.path_len;
        int path_len = mow_path_.path_len * sizeof(Point2D);
        // for (size_t i = 0; i < mow_path_.path_points.size(); ++i) {
        //     const Point2D &point = mow_path_.path_points[i];
        //     LOGI("index:%d,point_x:%d,point_y:%d,type_id:%hhu\n", i, point.x, point.y, point.type);
        // }
        s3_file_head.header_len = head_len;
        s3_file_head.mow_task_cnt = 0;
        s3_file_head.pack_index = 0;
        s3_file_head.pack_max = all_path_len;
        s3_file_head.data_len = path_len;
        s3_file_head.time_stamp = NowMs();
        s3_file_head.init_x = mow_path_.path_points[0].x;
        s3_file_head.init_y = mow_path_.path_points[0].y;
        s3_file_head.angle = 0;
        s3_file_head.start_pos = increment == 0 ? 0 : path_len - increment;
        // 使用std::vector来存储合并后的数据
        size_t new_size = (head_len + path_len);

        lz4_buffer.resize(new_size);
        base64_buffer.resize(new_size);
        memcpy(lz4_buffer.data(), &s3_file_head, head_len);
        int32_t lz4_out_len = LZ4_compress_default(lz4_buffer.data(), (char *)(lz4_buffer.data() + head_len),
                                                   (head_len + path_len), new_size);
        LOGI("head_len:%d\tx:%d\ty:%d,\tdata_len:%d\ttimestamp:%d\tstart_pos:%d\n", s3_file_head.header_len, s3_file_head.init_x, s3_file_head.init_y, s3_file_head.data_len, s3_file_head.time_stamp, s3_file_head.start_pos);
        if (start_offset == 0) {
            *len = lz4_out_len + head_len;
            return lz4_buffer.data();
        } else {
            base64_encode((const uint8_t *)lz4_buffer.data(), head_len + lz4_out_len, base64_buffer.data());
            *len = strlen(base64_buffer.data()) + head_len;
            return base64_buffer.data();
        }
    }
    return NULL; // 没有更新数据
}

char *BaseComponent::GetPerceptionMapData(void) {
    // static uint64_t lastTimeStamp = 0; // 定义上一帧地图的时间戳
    // int ret = 0;
    // // std::vector<perception_map::BlockGrid> map_block;
    // return -1;
    // // bool getdataFlag = false;
    // //  getdataFlag = SHM_PERCEPTIONMAP->getLocalInfoFromShm(&info);//获取局部地图信息
    // //  getdataFlag = SHM_PERCEPTIONMAP->getGlobalInfoFromShm(&info);//获取全局
    // //  getdataFlag = SHM_PERCEPTIONMAP->getBlockInfoFromShm(&info);//获取全局

    // if (SHM_PERCEPTIONMAP->getLocalInfoFromShm(perception_map_info_) == false) {
    //     LOGE("get local info from shm fail !!!");
    //     return -1;
    // }
    // // LOGD("getLocalInfoFromShm");
    // if (perception_map_info_.frameMsg_.timeStamp_ == lastTimeStamp) {
    //     LOGE("local map info don`t updata !!!");
    //     return 0; // 没有更新地图
    // }
    // // 更新局部地图
    // // getdataFlag = SHM_PERCEPTIONMAP->getLocalMapFromShm(info, map); //
    // // getdataFlag = SHM_PERCEPTIONMAP->getGlobalMapFromShm(&info, map);//全局地图
    // // getdataFlag = SHM_PERCEPTIONMAP->getBlockMapFromShm(&info, map_block);//分块

    // if (SHM_PERCEPTIONMAP->getLocalMapFromShm(perception_map_info_, perception_map_) == false) {
    //     LOGE("get local map from shm fail !!!");
    //     return -1;
    // }
    // // LOGD("getLocalMapFromShm");
    // int32_t info_len = sizeof(perception_map_info_);
    // int32_t map_data_len = perception_map_.size() * sizeof(perception_map::OccupancyGrid);

    // // to do send map to mower_debuger
    // // 处理地图map_local（发送或显示）
    // // 解析数据与画图
    // // cv::Mat grayImage_obs;
    // // uchar typeMask = OBSTACLE_MASK;
    // // getMapImage(grayImage_obs, info.width_, info.height_, map, typeMask); // 调用接口获取点云障碍物地图的画图。

    // // cv::imwrite("grayImage_obs.jpg", grayImage_obs);

    // // TODO:info&map写入文件，测试用后期删
    // // char map_file_name[128] = {0};
    // // tm *t = GetSystemLocalTime();
    // // snprintf(map_file_name, sizeof(map_file_name), "%s/local_%02d%02d%02d_%02d%02d%02d.perception_map_", "/mnt/maps",
    // //          t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    // // if (FileUtils::AppendBinaryToFile(map_file_name, (char *)(&perception_map_info_), sizeof(perception_map_info_)) != sizeof(perception_map_info_)) {
    // //     FLOGE("error write len:%d", sizeof(perception_map_info_));
    // // }
    // // LOGD("%s, write info len:%d", map_file_name, sizeof(perception_map_info_));
    // // int ret_len = FileUtils::AppendBinaryToFile(map_file_name, (char *)perception_map_.data(), map_data_len);
    // // if (ret_len != map_data_len) {
    // //     FLOGE("Error writting to %s file map_data_len:%d ret_len:%d\n", map_file_name, map_data_len, ret_len);
    // // }
    // // LOGD("perception_map_.size():%d file map_data_len:%d ret_len:%d\n", perception_map_.size(), map_data_len, ret_len);

    // // 发送数据到上位机
    // int32_t total_len = log_head_len_ + info_len + map_data_len;
    // send_log_head_.protocol_head.systick_ms = GetCurrentTickMs();
    // send_log_head_.protocol_head.len = total_len - sizeof(send_log_head_.protocol_head);
    // send_log_head_.small_head.mod_offset = (total_len - sizeof(send_log_head_.protocol_head) - sizeof(send_log_head_.small_head)) / 256;
    // send_log_head_.small_head.mod_len = (total_len - sizeof(send_log_head_.protocol_head) - sizeof(send_log_head_.small_head)) % 256;
    // send_log_head_.data_type = LogType::PERCEP_SUBMAP;
    // send_log_head_.real_len = info_len + map_data_len;

    // // send data
    // // LOGD("log_head");
    // if ((ret = SendData((uint8_t *)(&send_log_head_), log_head_len_, ZMQ_RCVMORE)) < log_head_len_) {
    //     LOGE("error log_head send, ret:%d, data_len:%d", ret, log_head_len_);
    //     return -1;
    // }
    // // LOGD("map_info");
    // if ((ret = SendData((uint8_t *)(&perception_map_info_), info_len, ZMQ_RCVMORE)) < info_len) {
    //     LOGE("error map_info send, ret:%d, data_len:%d", ret, info_len);
    //     return -1;
    // }
    // // LOGD("map");
    // if ((ret = SendData((uint8_t *)perception_map_.data(), map_data_len, 0)) < map_data_len) {
    //     LOGE("error map send, ret:%d, data_len:%d", ret, map_data_len);
    //     return -1;
    // }

    // lastTimeStamp = perception_map_info_.frameMsg_.timeStamp_;

    // FLOGD("log_head_len_:%d, info_len:%d, map_data_len:%d", log_head_len_, info_len, map_data_len);
    // return total_len;
    return NULL;
}

char *BaseComponent::GetRemoteMapData(void) {
    return NULL;
}

#include "date_time.h"
#include "default_config.h"
#include "file_utils.h"
#include "wifi_client.h"
#include "shm_perception_map.h"
#include "zmq.h"
#include "ld_log.h"
#include <functional>

WifiClient::WifiClient(LogHead log_head, int32_t buffer_size) : log_consumer_(SHM_SYSTEM_LOG_FILE, SHM_SYSTEM_LOG_SIZE) {
    send_log_head_ = log_head;
    buffer_size_ = buffer_size;
    mod_process_map_.insert(std::make_pair(MOD_ID_CHASSIS_CTL, std::bind(&WifiClient::ChassisCtl, this, std::placeholders::_1)));
    mod_process_map_.insert(std::make_pair(MOD_ID_MOWER_CTL, std::bind(&WifiClient::MowerCtl, this, std::placeholders::_1)));
}

WifiClient::~WifiClient() {
    if (NULL != frame_buffer_) {
        delete[] frame_buffer_;
        frame_buffer_ = NULL;
        log_frame_.buffer = NULL;
        log_frame_.buffer_len = 0;
    }
    Stop();
    zmq_close(log_pub_socket_);
    zmq_close(control_pull_socket_);
    zmq_ctx_destroy(zmq_context_);
}

int WifiClient::Init(bool enable_debuger_stream) {
    LOGI("wifi_client init");
    // ZMQ 的初始化
    enable_debuger_stream_ = enable_debuger_stream;
    if (enable_debuger_stream_) {
        zmq_context_ = zmq_ctx_new();
        control_pull_socket_ = zmq_socket(zmq_context_, ZMQ_PULL);
        zmq_bind(control_pull_socket_, ZMQ_APP_PULL_URL);

        log_pub_socket_ = zmq_socket(zmq_context_, ZMQ_PUB);
        zmq_bind(log_pub_socket_, ZMQ_APP_PUB_URL);

        int32_t mod_socket_sndhwm = 200;
        zmq_setsockopt(log_pub_socket_, ZMQ_SNDHWM, &mod_socket_sndhwm, sizeof(mod_socket_sndhwm));

        frame_buffer_ = new uint8_t[buffer_size_];
        if (NULL == frame_buffer_) {
            LOGE(" new memroy failed buffer_size_:%d ", buffer_size_);
            return -1;
        }
        log_frame_.buffer = frame_buffer_;
        log_frame_.buffer_len = buffer_size_;
    }

    return 0;
}

bool WifiClient::Start(void) {
    LOGI("wifi_client start");
    if (enable_debuger_stream_) {
        if (!control_thread_status_) {
            control_thread_status_ = true;
            control_thread_ = std::thread(std::bind(&WifiClient::ControlProcessThread, this));
        }
        if (!push_log_thread_status_) {
            push_log_thread_status_ = true;
            push_log_thread_ = std::thread(std::bind(&WifiClient::PushLocalLogToDebuger, this));
        }
    }
    return true;
}

void WifiClient::Stop(void) {
    if (control_thread_status_) {
        control_thread_status_ = false;
        if (control_thread_.joinable()) {
            control_thread_.join();
        }
    }
    if (push_log_thread_status_) {
        push_log_thread_status_ = false;
        if (push_log_thread_.joinable()) {
            push_log_thread_.join();
        }
    }
}

int WifiClient::SendData(const uint8_t *log_buffer, int32_t log_buffer_len, int flag, int32_t time_out, int32_t count) {
    int32_t send_total = 0;
    int32_t send_count = 0;
    zmq_pollitem_t item = {log_pub_socket_, 0, ZMQ_POLLOUT, 0};
    int32_t ret = 0;
    int32_t time = time_out / count;
    while (send_total <= log_buffer_len) {
        ret = zmq_poll(&item, 1, time);
        if ((ret > 0) && (item.revents & ZMQ_POLLOUT)) {
            int send_len = zmq_send(log_pub_socket_, log_buffer + send_total, log_buffer_len - send_total, flag);
            if (send_len > 0) {
                send_total += send_len;
            }
        }
        if (++send_count >= count) {
            break;
        }
    }
    return send_total;
}

int WifiClient::PushPerceptionMap(void) {
    static uint64_t lastTimeStamp = 0; // 定义上一帧地图的时间戳
    int ret = 0;
    // std::vector<perception_map::BlockGrid> map_block;
    return -1;
    // bool getdataFlag = false;
    //  getdataFlag = SHM_PERCEPTIONMAP->getLocalInfoFromShm(&info);//获取局部地图信息
    //  getdataFlag = SHM_PERCEPTIONMAP->getGlobalInfoFromShm(&info);//获取全局
    //  getdataFlag = SHM_PERCEPTIONMAP->getBlockInfoFromShm(&info);//获取全局

    if (SHM_PERCEPTIONMAP->getLocalInfoFromShm(perception_map_info_) == false) {
        LOGE("get local info from shm fail !!!");
        return -1;
    }
    // LOGD("getLocalInfoFromShm");
    if (perception_map_info_.frameMsg_.timeStamp_ == lastTimeStamp) {
        LOGE("local map info don`t updata !!!");
        return 0; // 没有更新地图
    }
    // 更新局部地图
    // getdataFlag = SHM_PERCEPTIONMAP->getLocalMapFromShm(info, map); //
    // getdataFlag = SHM_PERCEPTIONMAP->getGlobalMapFromShm(&info, map);//全局地图
    // getdataFlag = SHM_PERCEPTIONMAP->getBlockMapFromShm(&info, map_block);//分块

    if (SHM_PERCEPTIONMAP->getLocalMapFromShm(perception_map_info_, perception_map_) == false) {
        LOGE("get local map from shm fail !!!");
        return -1;
    }
    // LOGD("getLocalMapFromShm");
    int32_t info_len = sizeof(perception_map_info_);
    int32_t map_data_len = perception_map_.size() * sizeof(perception_map::OccupancyGrid);

    // to do send map to mower_debuger
    // 处理地图map_local（发送或显示）
    // 解析数据与画图
    // cv::Mat grayImage_obs;
    // uchar typeMask = OBSTACLE_MASK;
    // getMapImage(grayImage_obs, info.width_, info.height_, map, typeMask); // 调用接口获取点云障碍物地图的画图。

    // cv::imwrite("grayImage_obs.jpg", grayImage_obs);

    // TODO:info&map写入文件，测试用后期删
    // char map_file_name[128] = {0};
    // tm *t = GetSystemLocalTime();
    // snprintf(map_file_name, sizeof(map_file_name), "%s/local_%02d%02d%02d_%02d%02d%02d.perception_map_", "/mnt/maps",
    //          t->tm_year + 1900, t->tm_mon + 1, t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
    // if (FileUtils::AppendBinaryToFile(map_file_name, (char *)(&perception_map_info_), sizeof(perception_map_info_)) != sizeof(perception_map_info_)) {
    //     FLOGE("error write len:%d", sizeof(perception_map_info_));
    // }
    // LOGD("%s, write info len:%d", map_file_name, sizeof(perception_map_info_));
    // int ret_len = FileUtils::AppendBinaryToFile(map_file_name, (char *)perception_map_.data(), map_data_len);
    // if (ret_len != map_data_len) {
    //     FLOGE("Error writting to %s file map_data_len:%d ret_len:%d\n", map_file_name, map_data_len, ret_len);
    // }
    // LOGD("perception_map_.size():%d file map_data_len:%d ret_len:%d\n", perception_map_.size(), map_data_len, ret_len);

    // 发送数据到上位机
    int32_t total_len = log_head_len_ + info_len + map_data_len;
    send_log_head_.protocol_head.systick_ms = GetCurrentTickMs();
    send_log_head_.protocol_head.len = total_len - sizeof(send_log_head_.protocol_head);
    send_log_head_.small_head.mod_offset = (total_len - sizeof(send_log_head_.protocol_head) - sizeof(send_log_head_.small_head)) / 256;
    send_log_head_.small_head.mod_len = (total_len - sizeof(send_log_head_.protocol_head) - sizeof(send_log_head_.small_head)) % 256;
    send_log_head_.data_type = LogType::PERCEP_SUBMAP;
    send_log_head_.real_len = info_len + map_data_len;

    // send data
    // LOGD("log_head");
    if ((ret = SendData((uint8_t *)(&send_log_head_), log_head_len_, ZMQ_RCVMORE)) < log_head_len_) {
        LOGE("error log_head send, ret:%d, data_len:%d", ret, log_head_len_);
        return -1;
    }
    // LOGD("map_info");
    if ((ret = SendData((uint8_t *)(&perception_map_info_), info_len, ZMQ_RCVMORE)) < info_len) {
        LOGE("error map_info send, ret:%d, data_len:%d", ret, info_len);
        return -1;
    }
    // LOGD("map");
    if ((ret = SendData((uint8_t *)perception_map_.data(), map_data_len, 0)) < map_data_len) {
        LOGE("error map send, ret:%d, data_len:%d", ret, map_data_len);
        return -1;
    }

    lastTimeStamp = perception_map_info_.frameMsg_.timeStamp_;

    FLOGD("log_head_len_:%d, info_len:%d, map_data_len:%d", log_head_len_, info_len, map_data_len);
    return total_len;
}

bool WifiClient::PushPath(void) {
    bool ret = SHM_PATH->GetPathPoint(path_offset_, mow_path_);
    if (ret) {
        LOGI("path_id:%d,send_path_id:%d", mow_path_.path_id, path_id_);
        int path_len = mow_path_.path_len * sizeof(Point2D);
        for (size_t i = path_offset_; i < mow_path_.path_points.size(); ++i) {
            const Point2D &point = mow_path_.path_points[i];
            LOGI("point_x:%f,point_y:%f\n", point.x, point.y);
        }
        int32_t send_len = SendData((uint8_t *)mow_path_.path_points.data(), path_len, 0);
        if (send_len < path_len) {
            LOGE("send path faile send_len:%d,path_len:%d", send_len, path_len);
            return false;
        } else {
            if (mow_path_.path_id == path_id_) {
                path_offset_ += mow_path_.path_len;
            } else {
                path_offset_ = mow_path_.path_len;
                path_id_ = mow_path_.path_id;
            }
        }
    }
    return true; // 没有更新数据
}

void WifiClient::PushLocalLogToDebuger(void) {
    uint64_t last_send_path_time = 0;
    uint64_t last_send_map_time = 0;
    uint64_t cur_time = NowMs();
    path_offset_ = 0;
    path_id_ = 0;
    // bool send_path_success_flag = false;
    while (push_log_thread_status_ && frame_buffer_) {
        // send log
        do {
            int32_t pop_len = log_consumer_.PopFrame(log_frame_, 20);
            if (pop_len <= 0) {
                break;
            }
            int32_t send_len = SendData(log_frame_.buffer, pop_len, 0);
            if (send_len < pop_len) {
                LOGE("send log faile send_len:%d,pop_len:%d", send_len, pop_len);
            }
            // LogType pop_frame_type = ((LogHead *)frame_buffer_)->data_type;
            // uint8_t *log_data = frame_buffer_ + log_head_len_;
            //printf("send log to debuger pop_len:%d pop_frame_type:%d frame_buffer_:%s send_len:%d\n", pop_len, (int8_t)pop_frame_type, log_data, send_len);
        } while (true);

        cur_time = NowMs();

        // send path
        if (cur_time - last_send_path_time >= 2000) {
            if (PushPath()) {
                last_send_path_time = cur_time;
            }
        }

        // send perception map
        if (cur_time - last_send_map_time >= 2000) {
            // LOGD("PushPerceptionMap");
            if (PushPerceptionMap() == -1) {
                continue;
            }
            last_send_map_time = cur_time;
        }

        //send map


        // sleepMs = loop_interval - (GetCurrentTickMs() - startTime);
        // if (sleepMs > 0) {
        //     SleepMs(sleepMs);
        // } else {
        //     LOGD("WriteLog loop too long time! , WriteLog:%d ms", (loop_interval - sleepMs));
        // }
    }
}

int32_t WifiClient::ChassisCtl(const LogHead *log_info) {
    uint8_t mod_offset = log_info->small_head.mod_offset;
    uint8_t mod_data_len = log_info->small_head.mod_len;
    uint8_t mod_type_id = log_info->small_head.mod_type_id;
    if (MOD_ID_CHASSIS_CTL > mod_type_id) {
        LOGE("mod_id:%d don`t is ctrl mod_id", mod_type_id);
        return -1;
    }

    LOGD("ctrl mod_type_id:%d mod_offset:%d mod_len:%d ", mod_type_id, mod_offset, mod_data_len);
    uint8_t *log_data = (uint8_t *)log_info + sizeof(RobotProtocolHeader) + sizeof(SmallPackHead);
    uint8_t mod_data[mod_data_len + 1] = {0};
    mod_data[0] = mod_type_id;
    uint8_t *mod_data_ptr = mod_data + 1;
    int32_t shm_mod_len = shm_mod_.GetModByID(mod_type_id, mod_data_ptr);
    if (0 >= shm_mod_len) {
        LOGE("mod_id:%d shm_mod_len:%d", mod_type_id, shm_mod_len);
        return -1;
    }
    printf("mod_data_ptr: ");
    HEXDUMP(mod_data_ptr, mod_data_len);
    memcpy(mod_data_ptr + mod_offset, log_data, mod_data_len);
    shm_mod_.SetModByID(mod_type_id, mod_data_ptr);
    printf("updata mod_data_ptr:");
    HEXDUMP(mod_data_ptr, mod_data_len);
    evb_.SendEvent(EV_CARRIER_CTRL_MOD, mod_data, mod_data_len + 1);
    return 0;
}

int32_t WifiClient::MowerCtl(const LogHead *log_info) {
    // uint8_t mod_offset = log_info->small_head.mod_offset;
    // uint8_t mod_len = log_info->small_head.mod_len;
    uint8_t *log_data = (uint8_t *)log_info + sizeof(LogHead);
    ModMowerCtl *mower_ctl = (ModMowerCtl *)log_data;
    LOGD("mower_debuger mowerctrl ctrl_type:%d ", mower_ctl->ctrl_type);
    switch (mower_ctl->ctrl_type) {
    case 1: {
        LOGE("mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }
    case 2: {
        LOGE("mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }
    case 3: {
        LOGE("mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }
    case 4: {
        LOGE("mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }
    case 5: {
        LOGE("mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }
    case 6: {
        LOGE("mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }

    default:
        LOGE("don`t support mowerctrl ctrl_type:%d Need to do", mower_ctl->ctrl_type);
        break;
    }

    return 0;
}

int32_t WifiClient::ControlProcess(const LogHead *log_info) {
    int32_t ret = ChassisCtl(log_info);
    // uint8_t mod_type_id = log_info->small_head.mod_type_id;
    // LOGD("ctrl mod id %d ", mod_type_id);
    // auto process = mod_process_map_.find(mod_type_id);
    // if (process != mod_process_map_.end()) {
    //     ret = process->second(log_info);
    // } else {
    //     LOGD("not find mod_type_id:%d", mod_type_id);
    // }

    return ret;
}

void WifiClient::ControlProcessThread(void) {
    int32_t ret = 0;
    int32_t recv_len = 0;
    const int32_t control_data_size = 512;
    uint8_t control_data_buffer[control_data_size] = {0}; // 动态申请内存空间 ??
    zmq_pollitem_t item = {control_pull_socket_, 0, ZMQ_POLLIN, 0};
    while (control_thread_status_) {
        ret = zmq_poll(&item, 1, 50);
        if ((ret > 0) && (item.revents & ZMQ_POLLIN)) { // 拉取日志数据
            recv_len = zmq_recv(control_pull_socket_, control_data_buffer, control_data_size, 0);
            if (recv_len <= 0 || control_data_size < recv_len) {
                LOGE("zmq recv failed control_data_size:%d recv_len:%d ", control_data_size, recv_len);
            } else {
                HEXDUMP(control_data_buffer, recv_len);
                // SendData((uint8_t *)(&control_data_buffer), recv_len, ZMQ_RCVMORE);
                ret = ControlProcess((LogHead *)control_data_buffer);
            }
        }
    }
}

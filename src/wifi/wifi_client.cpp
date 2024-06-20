#include "wifi_client.h"
#include "date_time.h"
#include "default_config.h"
#include "file_utils.h"
#include "ld_log.h"
#include "shm_navi_map.h"
#include "shm_perception_map.h"
#include "zmq.h"
#include <functional>
#include "base_component.h"
WifiClient *WifiClient::instance_ = nullptr;
std::mutex WifiClient::instance_mutex_;
WifiClient::WifiClient(){
}

WifiClient::~WifiClient() {
    if (instance_) {
        delete instance_;
        instance_ = nullptr;
    }
    Stop();
    LOGD("zmq_close(log_pub_socket_)");
    zmq_close(log_pub_socket_);
    LOGD("zmq_close(control_pull_socket_)");
    zmq_close(control_pull_socket_);
    LOGD("zmq_ctx_destroy(zmq_context_)");
    zmq_ctx_destroy(zmq_context_);
    LOGD("~WifiClient()");
}
//单例模式可能不用
WifiClient* WifiClient::GetInstance(){
    if (instance_ == nullptr) {
        instance_mutex_.lock();
        if (instance_ == nullptr) {
            instance_ = new WifiClient();
        }
        instance_mutex_.unlock();
    }
    return instance_;
}


int WifiClient::Init() {
    LOGI("wifi_client init");
    // ZMQ 的初始化

    zmq_context_ = zmq_ctx_new();

    control_pull_socket_ = zmq_socket(zmq_context_, ZMQ_PULL);
    zmq_bind(control_pull_socket_, ZMQ_APP_PULL_URL);

    log_pub_socket_ = zmq_socket(zmq_context_, ZMQ_PUB);
    zmq_bind(log_pub_socket_, ZMQ_APP_PUB_URL);

    int32_t mod_socket_sndhwm = 200;
    zmq_setsockopt(log_pub_socket_, ZMQ_SNDHWM, &mod_socket_sndhwm, sizeof(mod_socket_sndhwm));

    return 0;
}

bool WifiClient::Start(void) {
    if (isconnected == true) {
        return false;
    }
    LOGI("wifi_client start");
    isconnected = true;
    if (!control_thread_status_) {
        control_thread_status_ = true;
        control_thread_ = std::thread(std::bind(&WifiClient::ControlProcessThread, this));
    }
    if (!push_log_thread_status_) {
        push_log_thread_status_ = true;
        push_log_thread_ = std::thread(std::bind(&WifiClient::PushLocalLogToDebuger, this));
    }
    return true;
}

void WifiClient::Stop(void) {
    LOGI("WifiClient::Stop");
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
    LOGI("wifi_client stop");
    isconnected = false;
}
bool WifiClient::Isconnected(void){
    return isconnected;
}
int WifiClient::SendData(const uint8_t *log_buffer, int32_t log_buffer_len, int flag, int32_t time_out, int32_t count) {
    int32_t send_total = 0;
    int32_t send_count = 0;
    zmq_pollitem_t item = {log_pub_socket_, 0, ZMQ_POLLOUT, 0};
    int32_t ret = 0;
    int32_t time = time_out / count;
    while (send_total < log_buffer_len) {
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
    return -1;
}

void WifiClient::SetSendAllPathFlag(bool status){
    send_all_path = status;
}

bool WifiClient::PushPath(bool all_path) {
    static uint32_t all_path_len=-1;
    int start_offset = 0;
    if (all_path) {
        start_offset = 0;
    } else {
        if (path_offset_ > SEND_CUR_PATH_POINT_NUM)
            start_offset = path_offset_ - SEND_CUR_PATH_POINT_NUM;
        else
            start_offset = path_offset_;
    }
    start_offset = 0;
    int ret = SHM_PATH->GetPathPoint(start_offset, mow_path_);
    //LOGI("ret:%d,offset:%d,path_size:%d,path_len:%d", ret, start_offset, mow_path_.path_points.size(), mow_path_.path_len);
    if (ret) {
        if (all_path_len == mow_path_.path_len) {
            return false;
        }
        all_path_len = mow_path_.path_len;
        int path_len = mow_path_.path_len * sizeof(Point2D);
        // for (size_t i = 0; i < mow_path_.path_points.size(); ++i) {
        //     const Point2D &point = mow_path_.path_points[i];
        //     LOGI("index:%d,point_x:%d,point_y:%d,type_id:%hhu\n", i, point.x, point.y, point.type);
        // }
        app_data_head.header_len = sizeof(s_data_head_t);
        app_data_head.data_type = DT_PATH;
        app_data_head.data_len = path_len;
        app_data_head.time_stamp = NowMs();
        app_data_head.start_pos = 0;
        app_data_head.id = mow_path_.path_id;

        // 使用std::vector来存储合并后的数据
        std::vector<uint8_t> combined_data(sizeof(s_data_head_t) + path_len);

        // 将app_head的内容复制到vector的开始位置
        memcpy(combined_data.data(), &app_data_head, sizeof(s_data_head_t));

        // 将map数据的内容复制到vector的剩余位置
        memcpy(combined_data.data() + sizeof(s_data_head_t), mow_path_.path_points.data(), path_len);

        // 现在combined_data包含合并后的数据，可以直接使用它的data()方法获取指针
        const uint8_t *data_ptr = combined_data.data();
        int32_t data_len = combined_data.size();
        
        // if (((uint32_t)(ret = SendData((uint8_t *)(&app_data_head), sizeof(s_data_head_t), ZMQ_SNDMORE))) < app_data_head.header_len) {
        //     LOGE("error path_info send, ret:%d, data_len:%d", ret, sizeof(s_data_head_t));
        //     return -1;
        // }


        LOGI("head_len:%d\tdata_type:%d\tdata_len:%d\ttimestamp:%d\tstart_pos:%d\tdata_len:%d\n", app_data_head.header_len, app_data_head.data_type, app_data_head.data_len, app_data_head.time_stamp, app_data_head.start_pos, data_len);
        int32_t send_len = SendData(data_ptr, data_len, 0);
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

int WifiClient::PushMap(void) {
    int32_t ret = SHM_NAVIMAP->getRemoteMapFromShm(map_data_);
    LOGI("map data get ret = %d", ret);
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
        LOGI("one has :%u", has_one);
        LOGI("map_len:%u,map_id:%lu,width:%u,height:%u,resolution::%f\n", map_len, map_data_.GetId(), map_data_.Width(), map_data_.Height(), map_data_.GetMapParam().resolution_);
        LOGI("id:%d,x_min:%f,y_min:%f", map_param.GetId(), map_param.x_min_, map_param.y_min_);
        app_data_head.header_len = sizeof(s_data_head_t);
        app_data_head.data_type = DT_REMOTE_MAP;
        app_data_head.data_len = map_data_.DataSize();
        app_data_head.time_stamp = NowMs();
        app_data_head.start_pos = 0;
        
        LOGI("head_len:%d\tdata_type:%d\tdata_len:%d\ttimestamp:%d\tstart_pos:%d\n", app_data_head.header_len, app_data_head.data_type, app_data_head.data_len, app_data_head.time_stamp, app_data_head.start_pos);
        // 使用std::vector来存储合并后的数据
        std::vector<uint8_t> combined_data(sizeof(s_data_head_t) + sizeof(MapParam) + map_len);

        // 将app_head的内容复制到vector的开始位置
        memcpy(combined_data.data(), &app_data_head, sizeof(s_data_head_t));

        memcpy(combined_data.data() + sizeof(s_data_head_t), &map_param, sizeof(MapParam));
        // 将map数据的内容复制到vector的剩余位置
        memcpy(combined_data.data() + sizeof(s_data_head_t) + sizeof(MapParam), map_data_.GetMapDataPtr(), map_len);

        // 现在combined_data包含合并后的数据，可以直接使用它的data()方法获取指针
        const uint8_t *data_ptr = combined_data.data();
        int32_t data_len = combined_data.size();
        
        // 发送数据...
        if (SendData(data_ptr, data_len, 0) != data_len) {
            LOGE("error sending combined data, sent size does not match expected size");
            return -1;
        }
        // if (((uint32_t)(ret = SendData((uint8_t *)(&app_data_head), sizeof(s_data_head_t), ZMQ_SNDMORE))) < app_data_head.header_len) {
        //     LOGE("error path_info send, ret:%d, data_len:%d", ret, sizeof(s_data_head_t));
        //     return -1;
        // }

        // if (((uint32_t)(ret = SendData(map_data_.GetMapDataPtr(), map_len, 0))) < map_len) {
        //     LOGE("error map send, ret:%d, data_len:%d", ret, map_len);
        //     return -1;
        // }
        return 0;
    }
    return -1; // 没有更新数据
}

void WifiClient::PushLocalLogToDebuger(void) {
    uint64_t last_send_path_time = 0;
    uint64_t last_send_perception_map_time = 0;
    uint64_t last_send_map_time = 0;
    uint64_t cur_time = NowMs();
    bool send_map_success = false;
    path_offset_ = 0;

    path_id_ = 0;
    // bool send_path_success_flag = false;
    while (push_log_thread_status_) {
        cur_time = NowMs();
        // send path
        if (cur_time - last_send_path_time >= 2000) {
            bool ret = false;
            if (send_all_path) {
                ret = PushPath(true);
            } else {
                ret = PushPath(false);
            }
            if (ret) {
                
                send_all_path = false;
    
            }
            last_send_path_time = cur_time;
        }

        // send perception map
        if (cur_time - last_send_perception_map_time >= 10000) {
            
            // LOGD("PushPerceptionMap");
            if (PushPerceptionMap() == -1) {
            }
            last_send_perception_map_time = cur_time;
        }

        // send map
        // 每隔10s检查一次有没有地图
        if (cur_time - last_send_map_time >= 10000 && !send_map_success) {
            if (PushMap() == 0) {
               // send_map_success = true;
                LOGI("send map success!");
            }
            last_send_map_time = cur_time;
        }

        // sleepMs = loop_interval - (GetCurrentTickMs() - startTime);
        // if (sleepMs > 0) {
        //     SleepMs(sleepMs);
        // } else {
        //     LOGD("WriteLog loop too long time! , WriteLog:%d ms", (loop_interval - sleepMs));
        // }
    }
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
                ret = BASECOMPONENT->ParseCmd((const char*)control_data_buffer);
                BASECOMPONENT->new_ctrl_msg_callback_(BASECOMPONENT->new_ctrl_msg_callback_user_arg_, BASECOMPONENT->cmd_, BASECOMPONENT->cmd_data_buffer_, BASECOMPONENT->cmd_len_);
            }
        }
    }
}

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
#include "lz4.h"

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
        push_log_thread_ = std::thread(std::bind(&WifiClient::PushLocalDataToApp, this));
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
    LOGD("send_total:%d", send_total);
    return send_total;
}

void WifiClient::SetSendAllPathFlag(bool status){
    send_all_path = status;
}

bool WifiClient::PushPath(bool all_path) {
    static uint32_t last_start_pos = 0;
    static uint32_t last_send_pos = 0;
    if (SHM_PATH->GetAllPathPoint(mow_path_) == false) {
        return false;
    }
    uint32_t cur_total_pos = mow_path_.path_len;
    if (SHM_PATH->GetPathPoint(SEND_CUR_PATH_POINT_NUM, mow_path_) == false) {
        return false;
    }
    if (last_start_pos + last_send_pos == cur_total_pos) {
        return false;   // 数据没有更新
    }
    // 计算起始点位在总点位中的排序 = 获取全部路径点 - 发送路径点个数，小于32点位，从0开始发
    uint32_t cur_start_pos = (cur_total_pos <= SEND_CUR_PATH_POINT_NUM) ? 0 : cur_total_pos - mow_path_.path_len;
    if (last_start_pos != 0 && last_start_pos == cur_start_pos) {
        return false; // 数据没更新
    }
    LOGI("last_start_pos:%d, last_send_pos:%d, cur_start_pos:%d, cur_send_pos:%d", last_start_pos, last_send_pos, cur_start_pos, mow_path_.path_len);

    send_mutex_.lock();

    last_start_pos              = cur_start_pos;
    last_send_pos               = mow_path_.path_len;
    uint32_t headlen            = sizeof(s_data_head_t);
    uint32_t datalen            = mow_path_.path_len * sizeof(Point2D);
    app_data_head.header_len    = headlen;
    app_data_head.data_type     = DT_PATH;
    app_data_head.data_len      = datalen;
    app_data_head.total_pos     = mow_path_.path_len;
    app_data_head.start_pos     = cur_start_pos;
    app_data_head.id            = mow_path_.path_id;
    app_data_head.time_stamp    = NowMs();
    LOGI("%d, %d, %d, %d, %d, %ld, %ld", app_data_head.header_len, app_data_head.data_type,app_data_head.data_len, app_data_head.total_pos,
    app_data_head.start_pos,app_data_head.id,app_data_head.time_stamp);
    
    global_buffer.clear();
    global_buffer.resize(headlen + datalen);
    memcpy(global_buffer.data(), &app_data_head, headlen);
    memcpy(global_buffer.data() + headlen, mow_path_.path_points.data(), datalen);
    LOGI("send path: headlen:%d start_pos:%d, total_pos:%d, datalen:%d, totallen:%d", headlen, app_data_head.start_pos, app_data_head.total_pos, datalen, headlen + datalen);

    uint32_t send_len = SendData((uint8_t *)(global_buffer.data()), headlen + datalen, 0);
    if (send_len < headlen + datalen) {
        LOGE("send path failed send_len:%d, total_len:%d", send_len, headlen + datalen);
        send_mutex_.unlock();
        return false;
    }

    send_mutex_.unlock();
    return true;
}

bool WifiClient::PushMap(void) {
    if (SHM_NAVIMAP->getRemoteMapFromShm(map_data_) == false) {
        return false;
    }
    send_mutex_.lock();

    uint32_t headlen            = sizeof(s_data_head_t);
    uint32_t infolen            = sizeof(MapParam);
    uint32_t map_len            = map_data_.MapSize();
    MapParam map_param          = map_data_.GetMapParam();
    std::vector<char> lz4_buffer(map_len);
    uint32_t lz4_len            = LZ4_compress_default((const char *)map_data_.GetMapDataPtr(), (char *)lz4_buffer.data(), map_len, map_len);
    uint32_t total_len          = headlen + infolen + lz4_len;

    global_buffer.clear();
    global_buffer.resize(total_len);

    app_data_head.header_len    = headlen;
    app_data_head.data_type     = DT_REMOTE_MAP;
    app_data_head.data_len      = infolen + lz4_len;
    app_data_head.time_stamp    = NowMs();

    memcpy(global_buffer.data(), &app_data_head, headlen);
    memcpy(global_buffer.data() + headlen, &map_param, infolen);
    memcpy(global_buffer.data() + headlen + infolen, (char *)lz4_buffer.data(), lz4_len);

    LOGI("ap send map: head_len:%d,info_len:%d,map_len:%u,lz4_len:%d,send_total_len:%d", headlen, infolen, map_len, lz4_len, total_len);

    uint32_t send_len = SendData((uint8_t *)(global_buffer.data()), total_len, 0);
    if (send_len < total_len) {
        LOGE("send path failed send_len:%d, total_len:%d", send_len, total_len);
        send_mutex_.unlock();
        return false;
    }

    send_mutex_.unlock();
    return true;
}

void WifiClient::PushLocalDataToApp(void) {
    uint64_t last_send_path_time = 0;
    uint64_t cur_time = NowMs();
    path_offset_ = 0;
    path_id_ = 0;

    while (push_log_thread_status_) {
        cur_time = NowMs();

        // send path
        if (cur_time - last_send_path_time >= 2000) {
            if (PushPath() == true) {
                last_send_path_time = cur_time;
            }
        }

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

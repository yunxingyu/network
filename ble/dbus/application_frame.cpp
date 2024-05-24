// #include "application_frame.h"
// // #include "json.h"
// //SignalQueue<int> PublishEvent;

// //ApplicationFrame *ApplicationFrame::instance_ = nullptr;
// //std::mutex ApplicationFrame::m_mutex_;

// ApplicationFrame::ApplicationFrame() {
// }

// ApplicationFrame::~ApplicationFrame() {}

// ApplicationFrame *ApplicationFrame::GetInstance() {
//     if (instance_ == nullptr) {
//         std::lock_guard<std::mutex> lock(m_mutex_);
//         instance_ = new ApplicationFrame();
//     }
//     return instance_;
// }

// void ApplicationFrame::LoadConfig() {
//     // Json::Value config_json;
//     // JsoncppParseRead::ReadFileToJson(CONFIG_FILE_BLE_SERVICE, config_json);
// }

// void ApplicationFrame::Init() {
//     LoadConfig();

//     // ble_client_ = new BleClient();
//     // if (!ble_client_) {
//     //     LOGE("ApplicationFrame::Init --- ble_client_ is null pointer!!!");
//     //     LD_ASSERT(false);
//     // }
// }

// void ApplicationFrame::Start() {
//     BLE_CLIENT->Start();
// }

// void ApplicationFrame::Stop() {
//     BLE_CLIENT->Stop();
// }

// void ApplicationFrame::BleServiceHandler(const std::string topic_param,
//                                          const std::string &event_id, const Json::Value &params) {
//     BLE_CLIENT->EventHandler(topic_param, event_id, params);
// }

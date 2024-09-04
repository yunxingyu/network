#include "log_writer.h"
#include "date_time.h"
#include "ld_log.h"
#include "file_utils.h"
#include "system_log.h"
#include "default_config.h"
#include "dev_model_status.h"
#include "log_data_defined.h"

const char *ModeStrings[] = {"idle", "pause", "charge", "sleep", "ota", "position", "globalmowing",
                             "zonemowing", "pointmowing", "mapping", "backtodock", "resume_point",
                             "shutdown", "remotectrl", "factory", "dormant", "camera_cleaning", "gototarget"};


LogWriter::LogWriter()
{
    log_consumer_ptr_ = std::make_shared<ShmMpmcFrame>(SHM_SYSTEM_LOG_FILE, SHM_SYSTEM_LOG_SIZE);
}

LogWriter::~LogWriter()
{

}

void LogWriter::OnInit()
{
    std::string log_root_dir = DEVICE_TEXT_LOG_FILE_PATH;
    int current_mow_status = (int)DevModelStatus::dev_model();

    std::vector<std::string> file;
    char log_file_name[128] = {0};
    FileUtils::GetRegFileListWaitoutDots(log_root_dir, file);
    int txt_log_nums = 0;
    if (file.empty() == true) {
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);
        snprintf(log_file_name, sizeof(log_file_name), "%02d%02d%02d_%02d%02d%02d_%s_log.txt", t->tm_year + 1900, t->tm_mon + 1,
                t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, ModeStrings[current_mow_status]);
        txt_cur_size_ = MAX_TXT_LOG_SIZE;
        txt_log_nums = 1;

        log_file_name_ = log_file_name;
        log_file_path_ = log_root_dir + "/" + log_file_name_;
    } else {
        txt_log_nums = file.size();
        int index = 0;
        while (index < txt_log_nums) {
            if (strcmp(file[index].c_str() + strlen(file[index].c_str()) - 4, ".zip") != 0) {
                break;
            }
            index++;
        }

        log_file_name_ = file[index];
        log_file_path_ = log_root_dir + "/" + log_file_name_;
        txt_cur_size_ = MAX_TXT_LOG_SIZE - FileUtils::GetFileSize(log_file_path_);
    }

    LOGD("txt_log_nums:%d, log_file_path:%s, log_file_name:%s, txt_cur_size_:%d", txt_log_nums, log_file_path_.c_str(), log_file_name_.c_str(), txt_cur_size_);
}

void LogWriter::WriteLogData()
{
    // LOGD("*************************************WriteClosedData");
    std::string log_root_dir = DEVICE_TEXT_LOG_FILE_PATH;
    int current_mow_status = (int)DevModelStatus::dev_model();
    int32_t pop_len = 0;
    ShmMpmcFrame::Frame log_frame_;
    log_frame_.buffer = new uint8_t[10240];
    log_frame_.buffer_len = 10240;
    do {
        // 读取共享内存日志数据
        memset(log_frame_.buffer, 0, log_frame_.buffer_len);
        log_frame_.head.frame_type = (int8_t)LogType::STRING_LOG;
        pop_len = log_consumer_ptr_->PopTypeFrame(log_frame_, 5);
        if (pop_len <= 0) {
            // LOGD("WriteTextLog pop_len:%d, pop_frame_type:%d\n", pop_len, (int8_t)log_frame_.head.frame_type);
            break;
        }

        // 判断当前文件可用空间
        if (pop_len > 0 && pop_len != static_cast<int>(((LogHead *)(log_frame_.buffer))->real_len + sizeof(LogHead))) {
            LogType pop_frame_type = ((LogHead *)log_frame_.buffer)->data_type;
            uint8_t *log_data = log_frame_.buffer + sizeof(LogHead);
            log_data[pop_len] = '\0';
            LOGD("WriteTextLog pop_len:%d, real_data_len:%d, pop_frame_type:%d frame_buffer_:%s\n", pop_len,
                   ((LogHead *)(log_frame_.buffer))->real_len + sizeof(LogHead), (int8_t)pop_frame_type, log_data);
            break;
        }

        int32_t write_len = ((LogHead *)(log_frame_.buffer))->real_len;
        if (txt_cur_size_ < write_len) {
            char command[612] = {0};
            snprintf(command, sizeof(command), "cd %s && tar -zcvf %s.zip %s", DEVICE_TEXT_LOG_FILE_PATH, log_file_name_.c_str(), log_file_name_.c_str());
            system(command);
            memset(command, 0, sizeof(command));
            snprintf(command, sizeof(command), "cd %s && rm %s", DEVICE_TEXT_LOG_FILE_PATH, log_file_name_.c_str());
            system(command);
            std::vector<std::string> file;
            FileUtils::GetRegFileListWaitoutDots(DEVICE_TEXT_LOG_FILE_PATH, file);
            int txt_log_nums = file.size();
            while (txt_log_nums >= MAX_TXT_LOG_NUM) {
                char oldest_file_name[128] = {0};
                FileUtils::GetOldestFile(DEVICE_TEXT_LOG_FILE_PATH, oldest_file_name, sizeof(oldest_file_name));
                FileUtils::RemoveFile(oldest_file_name);
                txt_log_nums -= 1;
                LOGD("remove oldest log file %s", oldest_file_name);
            }
            txt_cur_size_ = MAX_TXT_LOG_SIZE;
            uint64_t now = GetSystemTick();
            struct tm *t = GetSystemLocalTime(now);

            char log_file_name[128] = {0};
            snprintf(log_file_name, sizeof(log_file_name), "%02d%02d%02d_%02d%02d%02d_%s_log.txt", t->tm_year + 1900, t->tm_mon + 1, 
                    t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec, ModeStrings[current_mow_status]);

            txt_log_nums += 1;
            log_file_name_ = log_file_name;
            log_file_path_ = log_root_dir + "/" + log_file_name_;
            LOGD("new txt log file:%s, txt_log_nums:%d", log_file_path_.c_str(), txt_log_nums);
        }

        int32_t ret = FileUtils::AppendTextToFile(log_file_path_.c_str(), (char *)(log_frame_.buffer + sizeof(LogHead)), write_len);
        if (ret != write_len) {
            LOGE("Error writting to file\n");
        }
        txt_cur_size_ -= ret;
    } while (pop_len > 0);

    delete[] log_frame_.buffer;
    log_frame_.buffer = nullptr;
}


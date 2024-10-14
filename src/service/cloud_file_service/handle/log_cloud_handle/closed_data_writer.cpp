#include "closed_data_writer.h"
#include "date_time.h"
#include "ld_log.h"
#include "file_utils.h"
#include "system_log.h"
#include "default_config.h"
#include "dev_model_status.h"
#include "log_data_defined.h"

ClosedDataWriter::ClosedDataWriter()
{
    shm_closed_loop_ptr_ = std::make_shared<SharedMemory>(SHM_PERCEPTION_CLOSE_LOOP_FILE, MAX_PERCEPTION_CLOSE_LOOP_SIZE);
}

ClosedDataWriter::~ClosedDataWriter()
{

}

void ClosedDataWriter::OnInit()
{
    std::string cl_root_dir = CLOSED_LOOP_FILE_DIR;
    char cl_drc_name[128] = {0};

    // init closed lopp data
    if (FileUtils::FileDirExists(CLOSED_LOOP_FILE_DIR) == false) {
        if (FileUtils::CreateDir(CLOSED_LOOP_FILE_DIR) == false) {
            LOGE("%s mkdir fail\n", CLOSED_LOOP_FILE_DIR);
            return;
        }
    }
    std::vector<std::string> cl_file;
    FileUtils::GetRegFileListWaitoutDots(CLOSED_LOOP_FILE_DIR, cl_file);
    int cl_drc_nums = 0;
    if (cl_file.empty() == true) {
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);
        snprintf(cl_drc_name, sizeof(cl_drc_name), "%02d%02d%02d_%02d%02d%02d_image.drc", t->tm_year + 1900, t->tm_mon + 1,
                t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);
        
        cl_drc_name_ = cl_drc_name;
        cl_drc_path_ = cl_root_dir + "/" + cl_drc_name_;
        cl_cur_size = CLOSED_LOOP_FILE_SIZE;
        cl_drc_nums = 1;
    } else {
        cl_drc_nums = cl_file.size();
        int index = 0;
        while (index < cl_drc_nums) {
            if (strcmp(cl_file[index].c_str() + strlen(cl_file[index].c_str()) - 4, ".zip") != 0) {
                break;
            }
            index++;
        }
        cl_drc_name_ = cl_file[index];
        cl_drc_path_ = cl_root_dir + "/" + cl_drc_name_;
        cl_cur_size = CLOSED_LOOP_FILE_SIZE - FileUtils::GetFileSize(cl_drc_path_.c_str());
    }
    LOGD("cl_drc_nums:%d, cl_drc_path:%s, cl_drc_name:%s, cl_cur_size:%d", cl_drc_nums, cl_drc_path_.c_str(), cl_drc_name_.c_str(), cl_cur_size);

}

void ClosedDataWriter::WriteClosedData()
{
    // LOGD("*************************************WriteClosedData");
    std::string cl_root_dir = CLOSED_LOOP_FILE_DIR;
    uint8_t *closed_loop_data_ = new uint8_t[MAX_PERCEPTION_CLOSE_LOOP_SIZE];

    if (FileUtils::FileDirExists(CLOSED_LOOP_FILE_DIR) == false) {
        LOGE("%s mkdir fail\n", CLOSED_LOOP_FILE_DIR);
        delete [] closed_loop_data_;
        return;
    }
    static uint64_t last_time = 0;

    if (shm_closed_loop_ptr_->GetDataWriteTime() == last_time || shm_closed_loop_ptr_->GetDataUseLen() == 0) {
        // LOGE("last_time:%llu, time:%llu, len:%d",last_time, shm_closed_loop_ptr_->GetDataWriteTime(), shm_closed_loop_ptr_->GetDataUseLen());
        delete [] closed_loop_data_;
        return;
    }
    int32_t closed_loop_data_len = shm_closed_loop_ptr_->GetDataUseLen();
    if (shm_closed_loop_ptr_->MemGet(closed_loop_data_, closed_loop_data_len) != closed_loop_data_len) {
        LOGE("get closed_loop data fail");
        delete [] closed_loop_data_;
        return;
    }

    last_time = shm_closed_loop_ptr_->GetDataWriteTime();

    if (cl_cur_size < closed_loop_data_len) {
        char command[612] = {0};
        snprintf(command, sizeof(command), "cd %s && tar -zcvf %s.zip %s", CLOSED_LOOP_FILE_DIR, cl_drc_name_.c_str(), cl_drc_name_.c_str());
        system(command);
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "cd %s && rm %s", CLOSED_LOOP_FILE_DIR, cl_drc_name_.c_str());
        system(command);
        std::vector<std::string> cl_file;
        FileUtils::GetRegFileListWaitoutDots(CLOSED_LOOP_FILE_DIR, cl_file);
        int cl_drc_nums = cl_file.size();
        while (cl_drc_nums >= CLOSED_LOOP_FILE_NUM) {
            char oldest_file_name[128] = {0};
            FileUtils::GetOldestFile(CLOSED_LOOP_FILE_DIR, oldest_file_name, sizeof(oldest_file_name));
            FileUtils::RemoveFile(oldest_file_name);
            LOGD("remove oldest log file %s", oldest_file_name);
            cl_drc_nums -= 1;
        }
        cl_cur_size = CLOSED_LOOP_FILE_SIZE;
        uint64_t now = GetSystemTick();
        struct tm *t = GetSystemLocalTime(now);

        char cl_drc_name[128] = {0};
        snprintf(cl_drc_name, sizeof(cl_drc_name), "%02d%02d%02d_%02d%02d%02d_image.drc", t->tm_year + 1900, t->tm_mon + 1,
                 t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec);

        cl_drc_name_ = cl_drc_name;
        cl_drc_path_ = cl_root_dir + "/" + cl_drc_name_;         
        cl_drc_nums += 1;
        LOGD("new closed loop file:%s, cl_drc_nums:%d", cl_drc_path_.c_str(), cl_drc_nums);
    }

    int32_t ret = FileUtils::AppendBinaryToFile(cl_drc_path_.c_str(), (const char *)closed_loop_data_, closed_loop_data_len);
    if (ret != closed_loop_data_len) {
        LOGE("Error writting to %s file %d\n", cl_drc_path_.c_str(), closed_loop_data_len);
    }
    cl_cur_size -= ret;
    delete [] closed_loop_data_;
}
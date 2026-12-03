#include "http_transfer.h"
#include "ld_log.h"
#include <curl/curl.h>
#include <cstring>
#include <cstdio>
#include <mutex>
#include <chrono>
#include <thread>

namespace Net {

// ========== libcurl 全局初始化（多线程安全） ==========

static bool EnsureCurlGlobalInit() {
    static std::once_flag g_curl_init_once;
    static bool g_curl_init_ok = false;
    std::call_once(g_curl_init_once, []() {
        CURLcode code = curl_global_init(CURL_GLOBAL_DEFAULT);
        g_curl_init_ok = (code == CURLE_OK);
        if (!g_curl_init_ok) {
            LOGE("curl_global_init failed: %d", static_cast<int>(code));
        }
    });
    return g_curl_init_ok;
}

// ========== 内部数据结构 ==========

struct TransferContext {
    std::atomic<bool>* cancel_flag = nullptr;
    ProgressCallback progress_cb;
    bool is_upload = false;
};

struct MemoryReader {
    const char* data = nullptr;
    size_t len = 0;
    size_t pos = 0;
};

struct FileReader {
    FILE* fp = nullptr;
};

// ========== libcurl 回调 ==========

static size_t curl_write_string_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* str = static_cast<std::string*>(userdata);
    str->append(ptr, size * nmemb);
    return size * nmemb;
}

static size_t curl_discard_cb(char* /*ptr*/, size_t size, size_t nmemb, void* /*userdata*/) {
    return size * nmemb;
}

static size_t curl_write_file_cb(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* fp = static_cast<FILE*>(userdata);
    return fwrite(ptr, 1, size * nmemb, fp);
}

static size_t curl_read_memory_cb(char* buffer, size_t size, size_t nitems, void* userdata) {
    auto* reader = static_cast<MemoryReader*>(userdata);
    size_t total = size * nitems;
    size_t remaining = reader->len - reader->pos;
    size_t to_copy = (total < remaining) ? total : remaining;
    if (to_copy > 0) {
        std::memcpy(buffer, reader->data + reader->pos, to_copy);
        reader->pos += to_copy;
    }
    return to_copy;
}

static size_t curl_read_file_cb(char* buffer, size_t size, size_t nitems, void* userdata) {
    auto* reader = static_cast<FileReader*>(userdata);
    return fread(buffer, size, nitems, reader->fp);
}

static int curl_xferinfo_cb(void* userdata,
                            curl_off_t dltotal, curl_off_t dlnow,
                            curl_off_t ultotal, curl_off_t ulnow) {
    auto* ctx = static_cast<TransferContext*>(userdata);
    if (ctx->cancel_flag && ctx->cancel_flag->load(std::memory_order_relaxed)) {
        return 1; // 非零返回值中止传输
    }
    if (ctx->progress_cb) {
        if (ctx->is_upload) {
            ctx->progress_cb(static_cast<int64_t>(ultotal), static_cast<int64_t>(ulnow));
        } else {
            ctx->progress_cb(static_cast<int64_t>(dltotal), static_cast<int64_t>(dlnow));
        }
    }
    return 0;
}

// ========== 通用 CURL 配置（不涉及读写回调） ==========

static void ConfigureCurlCommon(CURL* curl, const TransferConfig& config, TransferContext* ctx) {
    curl_easy_setopt(curl, CURLOPT_URL, config.url.c_str());

    // TLS
    curl_easy_setopt(curl, CURLOPT_CAINFO, config.ca_info.c_str());
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, config.verify_ssl ? 1L : 0L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, config.verify_ssl ? 2L : 0L);

    // 超时
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, config.timeout_sec);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, config.connect_timeout_sec);
    // 低速超时：传输速度低于 1 byte/s 持续 60 秒则失败，避免网络断开时长时间阻塞
    // （网络断开后 curl 不自动重连，靠此选项快速失败以触发上层重试续传）
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 60L);

    // 多线程必须禁用信号，防止域名解析异常导致 crash
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);

    // 进度与取消
    if (ctx) {
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, curl_xferinfo_cb);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, ctx);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    }
}

// ========== HTTP PUT 上传（内存数据） ==========

int HttpPutData(const TransferConfig& config,
                const char* data, size_t len,
                std::string* response,
                std::atomic<bool>* cancel_flag,
                ProgressCallback progress) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        LOGE("HttpPutData: curl_easy_init failed");
        return -1;
    }

    struct curl_slist* headers = nullptr;
    for (const auto& h : config.headers) {
        headers = curl_slist_append(headers, h.c_str());
    }

    MemoryReader reader{data, len, 0};
    TransferContext ctx;
    ctx.cancel_flag = cancel_flag;
    ctx.progress_cb = std::move(progress);
    ctx.is_upload = true;

    std::string response_body;

    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, curl_read_memory_cb);
    curl_easy_setopt(curl, CURLOPT_READDATA, &reader);
    curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(len));

    if (response) {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_string_cb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
    } else {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_discard_cb);
    }

    ConfigureCurlCommon(curl, config, &ctx);

    CURLcode res = curl_easy_perform(curl);

    long http_code = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    }

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res == CURLE_ABORTED_BY_CALLBACK) {
        LOGW("HttpPutData: cancelled");
        return -1;
    }
    if (res != CURLE_OK) {
        LOGE("HttpPutData: curl error: %s", curl_easy_strerror(res));
        return -1;
    }
    if (http_code < 200 || http_code >= 300) {
        LOGE("HttpPutData: HTTP error %ld", http_code);
        return -1;
    }

    if (response) {
        *response = std::move(response_body);
    }
    return 0;
}

// ========== HTTP PUT 上传（文件） ==========

int HttpPutFile(const TransferConfig& config,
                const std::string& file_path,
                std::string* response,
                std::atomic<bool>* cancel_flag,
                ProgressCallback progress) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }

    FILE* fp = fopen(file_path.c_str(), "rb");
    if (!fp) {
        LOGE("HttpPutFile: failed to open file %s", file_path.c_str());
        return -1;
    }

    if (fseek(fp, 0, SEEK_END) != 0) {
        LOGE("HttpPutFile: fseek failed");
        fclose(fp);
        return -1;
    }
    long file_size = ftell(fp);
    if (file_size < 0) {
        LOGE("HttpPutFile: ftell failed");
        fclose(fp);
        return -1;
    }
    if (file_size == 0) {
        LOGE("HttpPutFile: file is 0 byte, refuse to upload: %s", file_path.c_str());
        fclose(fp);
        return -1;
    }
    fseek(fp, 0, SEEK_SET);

    CURL* curl = curl_easy_init();
    if (!curl) {
        LOGE("HttpPutFile: curl_easy_init failed");
        fclose(fp);
        return -1;
    }

    struct curl_slist* headers = nullptr;
    for (const auto& h : config.headers) {
        headers = curl_slist_append(headers, h.c_str());
    }

    FileReader reader{fp};
    TransferContext ctx;
    ctx.cancel_flag = cancel_flag;
    ctx.progress_cb = std::move(progress);
    ctx.is_upload = true;

    std::string response_body;

    curl_easy_setopt(curl, CURLOPT_UPLOAD, 1L);
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_READFUNCTION, curl_read_file_cb);
    curl_easy_setopt(curl, CURLOPT_READDATA, &reader);
    curl_easy_setopt(curl, CURLOPT_INFILESIZE_LARGE, static_cast<curl_off_t>(file_size));

    if (response) {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_string_cb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
    } else {
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_discard_cb);
    }

    ConfigureCurlCommon(curl, config, &ctx);

    CURLcode res = curl_easy_perform(curl);

    long http_code = 0;
    if (res == CURLE_OK) {
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    }

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    fclose(fp);

    if (res == CURLE_ABORTED_BY_CALLBACK) {
        LOGW("HttpPutFile: cancelled");
        return -1;
    }
    if (res != CURLE_OK) {
        LOGE("HttpPutFile: curl error: %s", curl_easy_strerror(res));
        return -1;
    }
    if (http_code < 200 || http_code >= 300) {
        LOGE("HttpPutFile: HTTP error %ld", http_code);
        return -1;
    }

    if (response) {
        *response = std::move(response_body);
    }
    return 0;
}

// 读取已下载文件大小（用于断点续传），文件不存在或失败返回 0
static curl_off_t get_downloaded_file_size(const char* filename) {
    FILE* fp = fopen(filename, "rb");
    if (!fp) {
        return 0;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0;
    }
    curl_off_t size = ftello(fp);
    fclose(fp);
    return size > 0 ? size : 0;
}

// ========== HTTP GET 下载到文件 ==========

int HttpGetFile(const TransferConfig& config,
                const std::string& file_path,
                std::atomic<bool>* cancel_flag,
                ProgressCallback progress) {
    if (!EnsureCurlGlobalInit()) {
        return -1;
    }

    const bool resume = config.enable_resume;
    const long total_timeout = config.timeout_sec > 0 ? config.timeout_sec : 300;
    const auto start_ts = std::chrono::steady_clock::now();

    while (true) {
        // 总超时兜底（续传模式下覆盖整个下载周期，含多次重试）
        auto elapsed_sec = std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - start_ts).count();
        if (elapsed_sec >= total_timeout) {
            LOGE("HttpGetFile: total timeout %lds exceeded, file=%s", total_timeout, file_path.c_str());
            return -1;
        }
        if (cancel_flag && cancel_flag->load(std::memory_order_relaxed)) {
            LOGW("HttpGetFile: cancelled");
            return -1;
        }

        // 断点续传：读取已下载文件大小，续传时用追加模式打开
        curl_off_t resume_offset = 0;
        const char* open_mode = "wb";
        if (resume) {
            resume_offset = get_downloaded_file_size(file_path.c_str());
            open_mode = "ab";
            LOGI("HttpGetFile: resume download, offset=%lld, file=%s", (long long)resume_offset, file_path.c_str());
        }

        FILE* fp = fopen(file_path.c_str(), open_mode);
        if (!fp) {
            LOGE("HttpGetFile: failed to open file %s", file_path.c_str());
            return -1;
        }

        CURL* curl = curl_easy_init();
        if (!curl) {
            LOGE("HttpGetFile: curl_easy_init failed");
            fclose(fp);
            return -1;
        }

        struct curl_slist* headers = nullptr;
        for (const auto& h : config.headers) {
            headers = curl_slist_append(headers, h.c_str());
        }

        TransferContext ctx;
        ctx.cancel_flag = cancel_flag;
        ctx.is_upload = false;
        // 续传时 curl 返回 206，dltotal 为剩余大小，需换算成整体进度避免 percent 从 0 跳
        if (resume_offset > 0 && progress) {
            ctx.progress_cb = [progress, resume_offset](int64_t total, int64_t now) {
                int64_t full_total = resume_offset + total;
                int64_t full_now = resume_offset + now;
                if (full_total > 0) {
                    progress(full_total, full_now);
                }
            };
        } else {
            ctx.progress_cb = progress;
        }

        curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write_file_cb);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, fp);
        if (resume_offset > 0) {
            curl_easy_setopt(curl, CURLOPT_RESUME_FROM_LARGE, resume_offset);
        }

        ConfigureCurlCommon(curl, config, &ctx);

        CURLcode res = curl_easy_perform(curl);

        long http_code = 0;
        if (res == CURLE_OK) {
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
        }

        curl_slist_free_all(headers);
        curl_easy_cleanup(curl);
        fclose(fp);

        int ret = -1;
        if (res == CURLE_ABORTED_BY_CALLBACK) {
            LOGW("HttpGetFile: cancelled");
        } else if (res != CURLE_OK) {
            LOGE("HttpGetFile: curl error: %s", curl_easy_strerror(res));
        } else if (http_code < 200 || http_code >= 300) {
            LOGE("HttpGetFile: HTTP error %ld", http_code);
        } else {
            ret = 0;
        }

        if (ret == 0) {
            return 0;  // 下载成功
        }

        // 续传模式 + curl 层失败（网络中断/低速超时）：保留文件，等待 5 秒后重试续传
        // 由 total_timeout 兜底，网络恢复后自动从断点继续
        if (resume && res != CURLE_OK) {
            LOGW("HttpGetFile: network error, keep partial file, retry resume after 5s");
            for (int i = 0; i < 50; ++i) {
                if (cancel_flag && cancel_flag->load(std::memory_order_relaxed)) break;
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
            continue;  // 回到循环开头，重新读 offset 续传
        }

        // HTTP 错误（收到完整响应但状态码非 2xx）：文件可能含错误响应体，删除
        // 未启用续传：保持原有删除行为
        if (res == CURLE_OK || !resume) {
            ::remove(file_path.c_str());
        }
        return -1;
    }
}

} // namespace Net

#include "http_client.h"

namespace Net {

HttpClient::HttpClient()
{
    
}

HttpClient::~HttpClient()
{
    if(curl_)
    {
        curl_easy_cleanup(curl_);
        curl_ = nullptr;
    }
}

int HttpClient::SendGetRequest(const std::string& url, std::vector<std::string> header_lst, std::string& response_str, 
                        const std::string& cert_file)
{ 
    return 0; 
}

int HttpClient::SendPostRequest(const std::string& url, std::vector<std::string> header_lst, const std::string& request_str, 
                    std::string& response_str, const std::string& cert_file)
{
    return 0;
}


int HttpClient::SendPostFromRequest(const std::string& url, std::vector<std::string> header_lst, std::map<std::string, std::string> request_form, 
                    std::string& response_str, const std::string& cert_file)
{ 
    return 0; 
}


int HttpClient::UploadStreamFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, 
                    std::string& response_str, const std::string& cert_file)
{ 
    return 0; 
}   


int HttpClient::UploadFromFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, std::map<std::string, std::string> request_form, 
                    std::string& response_str, const std::string& cert_file)
{
    return 0;
}


int HttpClient::DownloadFile(const std::string& url, std::vector<std::string> header_lst, const std::string& file_path, 
                    const std::string& cert_file)
{
    return 0;
}


void HttpClient::StopRequest()
{

}

void HttpClient::RegisterDownloadProgressCallback(std::function<void(int)>& callback)
{
    download_progress_callback_ = std::move(callback);
}

void HttpClient::RegisterUploadProgressCallback(std::function<void(int)>& callback)
{
    upload_progress_callback_ = std::move(callback);
}

}
#include "http_client.h"

namespace Net {

HttpClient::HttpClient()
{
    curl_ = curl_easy_init();
}

HttpClient::~HttpClient()
{
    if(curl_ != nullptr){
        curl_easy_cleanup(curl_);
    }

    if(header_list_ != nullptr){
        curl_slist_free_all(header_list_);
    }

    if(post_ != nullptr){
        curl_formfree(post_);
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

}
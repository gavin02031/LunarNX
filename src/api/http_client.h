#pragma once

#include <string>
#include <map>
#include <functional>
#include <mutex>
#include <cstdio>

namespace lunar::api {

struct HttpResponse {
    int status_code = 0;
    bool network_error = false;
    std::string error_message;
    std::string body;
    std::map<std::string, std::string> headers;
};

class HttpClient {
public:
    using CancelCallback = std::function<bool()>;
    using FileProgress = std::function<void(size_t)>;

    HttpClient();
    ~HttpClient();

    HttpResponse get(const std::string& url, const std::map<std::string, std::string>& headers = {},
                     CancelCallback cancel = {});
    HttpResponse getSensitive(const std::string& url, const std::string& diagnostic_url,
                              const std::map<std::string, std::string>& headers = {},
                              CancelCallback cancel = {}, size_t max_bytes = 0);
    // Bounded streaming GET into a caller-owned file (no payload retained in RAM).
    HttpResponse getToFile(const std::string& url, const std::string& diagnostic_url,
                           FILE* output, size_t max_bytes, CancelCallback cancel = {}, FileProgress progress = {});
    HttpResponse post(const std::string& url, const std::string& body,
                      const std::map<std::string, std::string>& headers = {},
                      CancelCallback cancel = {});
    HttpResponse postSensitive(const std::string& url, const std::string& diagnostic_url,
                               const std::string& body,
                               const std::map<std::string, std::string>& headers,
                               CancelCallback cancel = {});
    HttpResponse del(const std::string& url, const std::map<std::string, std::string>& headers = {},
                     CancelCallback cancel = {});

    void setDefaultHeader(const std::string& key, const std::string& value);

private:
    std::map<std::string, std::string> default_headers_;
    void* curl_handle_ = nullptr;
    std::string body_buf_;
    std::map<std::string, std::string> resp_headers_;
    std::timed_mutex mutex_;

    HttpResponse getImpl(const std::string& url, const std::string& diagnostic_url,
                         const std::map<std::string, std::string>& headers,
                         CancelCallback cancel, size_t max_bytes = 0, FILE* output = nullptr, FileProgress progress = {});
};

} // namespace lunar::api

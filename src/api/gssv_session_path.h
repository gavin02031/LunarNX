#pragma once

#include <string>

namespace lunar::api {

// GSSV may return either a relative sessionPath or an absolute session URL.
// Keep that route intact for all follow-up session resources. Older responses
// that only expose sessionId continue to use the canonical v5 path.
inline std::string gssvSessionResourceUrl(const std::string& base_url,
                                          const std::string& session_path,
                                          const std::string& session_id,
                                          const std::string& session_kind,
                                          const std::string& resource) {
    std::string path = session_path;
    if (path.empty()) {
        path = "/v5/sessions/" + session_kind + "/" + session_id;
    }

    while (!path.empty() && path.back() == '/') {
        path.pop_back();
    }

    const bool absolute =
        path.rfind("https://", 0) == 0 || path.rfind("http://", 0) == 0;
    if (!absolute) {
        std::string origin = base_url;
        while (!origin.empty() && origin.back() == '/') {
            origin.pop_back();
        }
        if (path.empty() || path.front() != '/') {
            path.insert(path.begin(), '/');
        }
        path = origin + path;
    }

    if (!resource.empty()) {
        path += "/" + resource;
    }
    return path;
}

} // namespace lunar::api

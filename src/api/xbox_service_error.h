#pragma once

#include <string>

namespace lunar::api {

enum class XboxServiceErrorCategory {
    Unknown,
    Entitlement,
    Authentication,
    AccessDenied,
    RegionRestriction,
    CloudCapacity,
    UnsupportedClient,
    TransientService,
};

struct XboxServiceError {
    XboxServiceErrorCategory category = XboxServiceErrorCategory::Unknown;
    int http_status = 0;
    bool retryable = false;
    std::string code;
    std::string message;
    std::string user_message;
};

// Parses the public error fields returned by Xbox session endpoints. It never
// reads request headers or credentials and does not attempt to alter eligibility.
XboxServiceError classifyXboxServiceError(const std::string& response_body,
                                          int http_status);

} // namespace lunar::api

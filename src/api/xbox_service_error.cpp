#include "xbox_service_error.h"

#include <cJSON.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

namespace lunar::api {
namespace {

bool equalsIgnoreCase(const char* lhs, const char* rhs) {
    if (!lhs || !rhs) return false;
    while (*lhs && *rhs) {
        const auto a = static_cast<unsigned char>(*lhs++);
        const auto b = static_cast<unsigned char>(*rhs++);
        if (std::tolower(a) != std::tolower(b)) return false;
    }
    return *lhs == '\0' && *rhs == '\0';
}

std::string findStringField(const cJSON* node,
                            const std::vector<const char*>& keys,
                            int depth = 0) {
    if (!node || depth > 10) return {};

    if (cJSON_IsObject(node)) {
        for (const cJSON* child = node->child; child; child = child->next) {
            if (child->string) {
                for (const char* key : keys) {
                    if (equalsIgnoreCase(child->string, key) &&
                        cJSON_IsString(child) && child->valuestring &&
                        child->valuestring[0]) {
                        return child->valuestring;
                    }
                }
            }
        }
    }

    for (const cJSON* child = node->child; child; child = child->next) {
        const std::string value = findStringField(child, keys, depth + 1);
        if (!value.empty()) return value;
    }
    return {};
}

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) {
                       return static_cast<char>(std::tolower(ch));
                   });
    return value;
}

bool containsAny(const std::string& value,
                 const std::vector<const char*>& needles) {
    for (const char* needle : needles) {
        if (value.find(needle) != std::string::npos) return true;
    }
    return false;
}

std::string conciseServerDetail(const std::string& code,
                                const std::string& message,
                                int http_status) {
    std::string detail;
    if (!code.empty() && !message.empty()) {
        detail = code + ": " + message;
    } else if (!message.empty()) {
        detail = message;
    } else if (!code.empty()) {
        detail = code;
    } else if (http_status > 0) {
        detail = "Xbox returned HTTP " + std::to_string(http_status) + ".";
    }
    if (detail.size() > 240) {
        detail.resize(237);
        detail += "...";
    }
    return detail;
}

} // namespace

XboxServiceError classifyXboxServiceError(const std::string& response_body,
                                          int http_status) {
    XboxServiceError result;
    result.http_status = http_status;

    cJSON* root = response_body.empty() ? nullptr
                                        : cJSON_Parse(response_body.c_str());
    if (root) {
        result.code = findStringField(root, {
            "code", "errorCode", "error_code", "errorCodeName"
        });
        result.message = findStringField(root, {
            "message", "error_description", "description", "error"
        });
        cJSON_Delete(root);
    }

    const std::string normalized_code = lowercase(result.code);
    const std::string normalized_message = lowercase(result.message);
    const std::string combined = normalized_code + " " + normalized_message;

    // Entitlement is a title/account license decision, not an authentication,
    // device-profile, or transport failure. It must win even when the HTTP
    // status is also 401/403.
    if (containsAny(combined, {
            "noentitlement", "notentitled", "missing entitlement",
            "license required", "licence required"
        })) {
        result.category = XboxServiceErrorCategory::Entitlement;
        result.retryable = false;
        result.user_message =
            "Xbox says this account is not currently entitled to launch this "
            "cloud title. Confirm the game is owned by this Microsoft account "
            "or included with an active license, and that an eligible cloud-play "
            "option/time is available. This happens before video streaming starts.";
        return result;
    }

    // Specific service codes take precedence over generic HTTP statuses. Xbox
    // can use 403 for several non-auth failures, so do not flatten all of them
    // into an account sign-in error.
    if (containsAny(combined, {
            "unsupportedclient", "unsupporteddevice", "deviceunsupported",
            "devicetypenotallowed", "device type not allowed",
            "device_type_not_allowed", "platformunsupported",
            "clientnot supported"
        })) {
        result.category = XboxServiceErrorCategory::UnsupportedClient;
        result.retryable = false;
        result.user_message =
            "Xbox rejected this client or device profile for the requested "
            "session. This is a service compatibility response, not a decoder "
            "or network failure.";
        return result;
    }

    if (containsAny(combined, {
            "region", "marketnotavailable", "locationnotallowed",
            "georestricted", "country not supported"
        })) {
        result.category = XboxServiceErrorCategory::RegionRestriction;
        result.retryable = false;
        result.user_message =
            "Xbox reports that this cloud title or account is not available "
            "in the current region. Check the title's supported markets and "
            "account region.";
        return result;
    }

    if (http_status == 429 ||
        containsAny(combined, {
            "capacity", "servicebusy", "serverbusy", "waitingforresources",
            "resource exhausted", "too many requests", "queue full"
        })) {
        result.category = XboxServiceErrorCategory::CloudCapacity;
        result.retryable = true;
        result.user_message =
            "Xbox Cloud Gaming could not allocate a session right now. "
            "Wait briefly and retry; changing video or controller settings "
            "will not free server capacity.";
        return result;
    }

    if (http_status == 401 ||
        containsAny(combined, {
            "unauthorized", "invalidtoken", "tokenexpired",
            "authenticationrequired", "invalid_grant"
        })) {
        result.category = XboxServiceErrorCategory::Authentication;
        result.retryable = true;
        result.user_message =
            "Xbox rejected the session credentials. Sign out and sign back in "
            "to refresh the Microsoft account session, then try again.";
        return result;
    }

    if (http_status == 403 ||
        containsAny(combined, {
            "accessdenied", "forbidden", "permissiondenied"
        })) {
        result.category = XboxServiceErrorCategory::AccessDenied;
        result.retryable = false;
        result.user_message =
            "Xbox denied this request but did not identify the exact cause. "
            "It may be an account entitlement, account restriction, region, "
            "or client-eligibility issue. Check the server code below; signing "
            "in again or changing video settings may not resolve it.";
        const detail = conciseServerDetail(result.code, result.message, http_status);
        if (!detail.empty() && detail != "Xbox returned HTTP 403.") {
            result.user_message += " Service detail: " + detail;
        }
        return result;
    }

    if ((http_status >= 500 && http_status <= 599) ||
        containsAny(combined, {
            "serviceunavailable", "temporarily unavailable", "gateway timeout",
            "internal server error", "timeout"
        })) {
        result.category = XboxServiceErrorCategory::TransientService;
        result.retryable = true;
        result.user_message =
            "An Xbox service error interrupted session setup. Retry shortly; "
            "the response does not by itself indicate a problem with the Switch.";
        return result;
    }

    result.category = XboxServiceErrorCategory::Unknown;
    result.retryable = http_status == 408 || http_status == 429 ||
                       http_status >= 500;
    result.user_message = conciseServerDetail(
        result.code, result.message, http_status);
    return result;
}

} // namespace lunar::api

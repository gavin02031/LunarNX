#pragma once
#include <cJSON.h>
#include <string>

namespace lunar::api {
// The streaming service reports entitlement, not a purchase receipt. Only
// classify a direct license when subscription/free access is ruled out.
enum class CloudAccess { Unknown, Unavailable, Direct, Subscription, Free, Entitled };
inline CloudAccess classifyCloudAccess(const cJSON* details) {
    const auto* entitlement = cJSON_GetObjectItemCaseSensitive(details, "hasEntitlement");
    const auto* subscriptions = cJSON_GetObjectItemCaseSensitive(details, "userSubscriptions");
    const auto* programs = cJSON_GetObjectItemCaseSensitive(details, "userPrograms");
    const auto* free = cJSON_GetObjectItemCaseSensitive(details, "isFreeInStore");
    if (!cJSON_IsBool(entitlement)) return CloudAccess::Unknown;
    if (cJSON_IsFalse(entitlement)) return CloudAccess::Unavailable;
    bool byog_only = cJSON_IsArray(programs), f2p = cJSON_IsTrue(free);
    const cJSON* program;
    cJSON_ArrayForEach(program, programs) {
        if (!cJSON_IsString(program)) { byog_only = false; continue; }
        const std::string name = program->valuestring;
        if (name == "F2P") f2p = true;
        if (name != "BYOG") byog_only = false;
    }
    if (f2p) return CloudAccess::Free;
    if (cJSON_IsArray(subscriptions) && cJSON_GetArraySize(subscriptions) > 0)
        return CloudAccess::Subscription;
    if (cJSON_IsFalse(free) && cJSON_IsArray(subscriptions) &&
        cJSON_GetArraySize(subscriptions) == 0 && byog_only)
        return CloudAccess::Direct;
    return CloudAccess::Entitled;
}
inline bool canAttemptCloudLaunch(CloudAccess access) {
    return access != CloudAccess::Unavailable;
}
inline const char* cloudAccessKey(CloudAccess access) {
    switch (access) {
        case CloudAccess::Direct: return "lunarnx/dashboard/access_direct";
        case CloudAccess::Subscription: return "lunarnx/dashboard/access_subscription";
        case CloudAccess::Free: return "lunarnx/dashboard/access_free";
        case CloudAccess::Entitled: return "lunarnx/dashboard/access_entitled";
        case CloudAccess::Unavailable: return "lunarnx/dashboard/access_unavailable";
        default: return "lunarnx/dashboard/access_unknown";
    }
}
} // namespace lunar::api

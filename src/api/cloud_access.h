#pragma once
#include <cJSON.h>
#include <string>

namespace lunar::api {
// The streaming service reports entitlement, not a purchase receipt. Only
// classify a direct license when subscription/free access is ruled out.
enum class CloudAccess { Unknown, Unavailable, Direct, Subscription, Free, Entitled };
inline CloudAccess classifyCloudAccess(const cJSON* details, const cJSON* item=nullptr) {
    // Title list and MRU responses can split user flags between the row and details.
    auto field=[&](const char* key) {
        auto* value=cJSON_GetObjectItem(details,key);
        return value ? value : cJSON_GetObjectItem(item,key);
    };
    const auto* entitlement=field("hasEntitlement");
    const auto* subscriptions=field("userSubscriptions");
    const auto* programs=field("userPrograms");
    const auto* free=field("isFreeInStore");
    const auto* owned=field("isOwned");
    if (cJSON_IsFalse(entitlement)) return CloudAccess::Unavailable;
    if (!cJSON_IsTrue(entitlement) && !cJSON_IsTrue(owned)) return CloudAccess::Unknown;
    bool free_access=cJSON_IsTrue(free);
    bool byog=false, other=false;
    const cJSON* program;
    cJSON_ArrayForEach(program,programs) {
        if (!cJSON_IsString(program)) { other=true; continue; }
        std::string name=program->valuestring;
        for (auto& ch : name) if (ch>='a' && ch<='z') ch-=32;
        if (name=="F2P") free_access=true;
        if (name=="BYOG") byog=true;
        else other=true;
    }
    if (free_access) return CloudAccess::Free;
    if (cJSON_IsTrue(owned)) return CloudAccess::Direct;
    if (cJSON_IsArray(subscriptions) && cJSON_GetArraySize(subscriptions)>0)
        return CloudAccess::Subscription;
    const bool noSubscriptions=cJSON_IsArray(subscriptions) && cJSON_GetArraySize(subscriptions)==0;
    if (!owned && !other && cJSON_IsArray(programs) &&
        ((byog && (!subscriptions || noSubscriptions)) || (noSubscriptions && cJSON_IsFalse(free))))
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

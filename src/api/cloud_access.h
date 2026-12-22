#pragma once
#include <cJSON.h>
#include <string>

namespace lunar::api {
// The streaming service reports entitlement, not a purchase receipt. Only
// classify a direct license when subscription/free access is ruled out.
enum class CloudAccess { Unknown, Unavailable, Direct, Subscription, Free, Entitled };
// Store ownership is independent of the cloud session permission. Only
// account-specific evidence counts. "programs" describes the catalog.
enum class Ownership { Unknown, No, Yes };
inline Ownership cloudOwnership(const cJSON* details, const cJSON* item=nullptr) {
    auto field=[&](const char* key) {
        auto* v=cJSON_GetObjectItem(details,key);
        return v && !cJSON_IsNull(v) ? v : cJSON_GetObjectItem(item,key);
    };
    const auto* owned=field("isOwned");
    if (cJSON_IsBool(owned)) return cJSON_IsTrue(owned) ? Ownership::Yes : Ownership::No;
    const auto* programs=field("userPrograms");
    if (!cJSON_IsArray(programs) || !cJSON_IsTrue(field("hasEntitlement")) ||
        cJSON_IsTrue(field("isFreeInStore"))) return Ownership::Unknown;
    bool byog=false;
    const cJSON* program;
    cJSON_ArrayForEach(program,programs) {
        if (!cJSON_IsString(program)) continue;
        std::string name=program->valuestring;
        for (auto& c : name) if (c>='a' && c<='z') c-=32;
        if (name=="F2P") return Ownership::Unknown;
        if (name=="BYOG") byog=true;
    }
    return byog ? Ownership::Yes : Ownership::Unknown;
}
inline CloudAccess classifyCloudAccess(const cJSON* details, const cJSON* item=nullptr) {
    // Title list and MRU responses can split user flags between the row and details.
    auto field=[&](const char* key) {
        auto* value=cJSON_GetObjectItem(details,key);
        return value ? value : cJSON_GetObjectItem(item,key);
    };
    const auto* entitlement=field("hasEntitlement");
    const auto* subscriptions=field("userSubscriptions");
    if (cJSON_IsFalse(entitlement)) return CloudAccess::Unavailable;
    if (cloudOwnership(details,item)==Ownership::Yes) return CloudAccess::Direct;
    if (!cJSON_IsTrue(entitlement)) return CloudAccess::Unknown;
    if (cJSON_IsTrue(field("isFreeInStore"))) return CloudAccess::Free;
    const cJSON* program;
    cJSON_ArrayForEach(program,field("userPrograms")) {
        if (!cJSON_IsString(program)) continue;
        std::string name=program->valuestring;
        for (auto& c : name) if (c>='a' && c<='z') c-=32;
        if (name=="F2P") return CloudAccess::Free;
    }
    if (cJSON_IsArray(subscriptions) && cJSON_GetArraySize(subscriptions)>0)
        return CloudAccess::Subscription;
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

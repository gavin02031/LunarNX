#include "../src/app/stream_profile.h"
#include "../src/api/xbox_api_client.h"
#include "../src/api/xbox_service_error.h"
#include "../src/api/gssv_session_path.h"
#include "../src/auth/auth_manager.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << "\n";
        std::exit(1);
    }
}

} // namespace

int main() {
    auto home = lunar::app::makeHomeStreamProfile("console-1", 1280, 720);
    require(home.type == lunar::app::SessionType::Home, "home type");
    require(home.server_id == "console-1", "home server id");
    require(home.title_id.empty(), "home title empty");
    require(!home.prefer_ipv6, "home prefer lan");

    auto cloud = lunar::app::makeCloudStreamProfile("TITLE123", 1920, 1080);
    require(cloud.type == lunar::app::SessionType::Cloud, "cloud type");
    require(cloud.title_id == "TITLE123", "cloud title id");
    require(cloud.server_id.empty(), "cloud server empty");
    require(cloud.prefer_ipv6, "cloud prefer public/ipv6");
    require(cloud.os_name == "windows", "cloud 1080 os");

    auto cloud_hq = lunar::app::makeCloudStreamProfile(
        "TITLE123", 1920, 1080, 30000);
    require(cloud_hq.bitrate_kbps == 30000, "cloud 1080 HQ bitrate");
    require(cloud_hq.os_name == "windows", "cloud 1080 HQ stays strict 1080p");

    require(std::string(lunar::api::gssvSessionKindPath(lunar::api::GssvSessionKind::Home)) == "home",
            "home path");
    require(std::string(lunar::api::gssvSessionKindPath(lunar::api::GssvSessionKind::Cloud)) == "cloud",
            "cloud path");

    require(lunar::api::gssvSessionResourceUrl(
                "https://gssv.example", "/v5/sessions/cloud/session-123",
                "session-123", "cloud", "state") ==
                "https://gssv.example/v5/sessions/cloud/session-123/state",
            "relative server-returned sessionPath should be retained");
    require(lunar::api::gssvSessionResourceUrl(
                "https://gssv.example/", "v5/sessions/cloud/session-456/",
                "session-456", "cloud", "configuration") ==
                "https://gssv.example/v5/sessions/cloud/session-456/configuration",
            "relative sessionPath should normalize origin and slashes");
    require(lunar::api::gssvSessionResourceUrl(
                "https://gssv.example",
                "https://regional.example/v5/sessions/cloud/session-789",
                "session-789", "cloud", "sdp") ==
                "https://regional.example/v5/sessions/cloud/session-789/sdp",
            "absolute server-returned sessionPath should preserve its host");
    require(lunar::api::gssvSessionResourceUrl(
                "https://gssv.example/", "", "legacy-session", "cloud", "ice") ==
                "https://gssv.example/v5/sessions/cloud/legacy-session/ice",
            "sessionId-only responses should retain the canonical URL fallback");

    lunar::auth::StreamingToken token;
    require(!token.valid(), "empty token invalid");
    token.gs_token = "abc";
    require(token.valid(), "token with gsToken valid");

    lunar::api::CloudTitle title;
    title.title_id = "HALOINFINITE";
    title.product_id = "9NP1P1WFS0LB";
    title.name = "Halo Infinite";
    title.is_recent = true;
    require(title.is_recent, "recent flag");
    require(!title.product_id.empty(), "product id");

    const auto entitlement = lunar::api::classifyXboxServiceError(
        R"({"errorDetails":{"code":"NoEntitlement","message":"not entitled"}})", 400);
    require(entitlement.category == lunar::api::XboxServiceErrorCategory::Entitlement,
            "nested NoEntitlement category");
    require(!entitlement.retryable, "entitlement errors are not transient");
    require(entitlement.user_message.find("owned by this Microsoft account") != std::string::npos,
            "entitlement guidance explains ownership");
    const auto entitlement_forbidden = lunar::api::classifyXboxServiceError(
        R"({"errorDetails":{"code":"NoEntitlement","message":"not entitled"}})", 403);
    require(entitlement_forbidden.category == lunar::api::XboxServiceErrorCategory::Entitlement,
            "explicit NoEntitlement wins over generic HTTP 403");

    const auto auth_error = lunar::api::classifyXboxServiceError(
        R"({"error":{"code":"Unauthorized","message":"token rejected"}})", 401);
    require(auth_error.category == lunar::api::XboxServiceErrorCategory::Authentication,
            "nested authentication category");
    require(auth_error.retryable, "authentication can be retried after sign-in");

    const auto generic_forbidden = lunar::api::classifyXboxServiceError(
        R"({"message":"request forbidden"})", 403);
    require(generic_forbidden.category == lunar::api::XboxServiceErrorCategory::AccessDenied,
            "generic HTTP 403 must not be mislabeled as expired authentication");
    require(generic_forbidden.user_message.find("exact cause") != std::string::npos,
            "generic 403 must explain its ambiguity");

    const auto explicit_forbidden = lunar::api::classifyXboxServiceError(
        R"({"code":"Forbidden","message":"policy denied"})", 403);
    require(explicit_forbidden.category == lunar::api::XboxServiceErrorCategory::AccessDenied,
            "explicit forbidden code maps to access denied");

    const auto region_error = lunar::api::classifyXboxServiceError(
        R"({"code":"MarketNotAvailable","message":"region blocked"})", 400);
    require(region_error.category == lunar::api::XboxServiceErrorCategory::RegionRestriction,
            "region category");

    const auto region_forbidden = lunar::api::classifyXboxServiceError(
        R"({"code":"MarketNotAvailable","message":"region blocked"})", 403);
    require(region_forbidden.category == lunar::api::XboxServiceErrorCategory::RegionRestriction,
            "specific region code wins over generic HTTP 403");

    const auto client_forbidden = lunar::api::classifyXboxServiceError(
        R"({"code":"UnsupportedClient","message":"client rejected"})", 403);
    require(client_forbidden.category == lunar::api::XboxServiceErrorCategory::UnsupportedClient,
            "specific client code wins over generic HTTP 403");

    const auto capacity_error = lunar::api::classifyXboxServiceError(
        R"({"code":"ServerBusy","message":"no capacity"})", 503);
    require(capacity_error.category == lunar::api::XboxServiceErrorCategory::CloudCapacity,
            "capacity category");
    require(capacity_error.retryable, "capacity errors are retryable");

    const auto client_error = lunar::api::classifyXboxServiceError(
        R"({"errorDetails":{"code":"UnsupportedClient","message":"client rejected"}})", 400);
    require(client_error.category == lunar::api::XboxServiceErrorCategory::UnsupportedClient,
            "unsupported client category");

    const auto device_type_error = lunar::api::classifyXboxServiceError(
        R"({"error":{"code":"DeviceTypeNotAllowed","message":"User is not allowed to play title"}})", 400);
    require(device_type_error.category == lunar::api::XboxServiceErrorCategory::UnsupportedClient,
            "DeviceTypeNotAllowed must be classified as a client/device compatibility rejection");
    require(!device_type_error.retryable,
            "device-type rejection must not be treated as a transient retry");

    const auto transient_error = lunar::api::classifyXboxServiceError(
        "not-json", 502);
    require(transient_error.category == lunar::api::XboxServiceErrorCategory::TransientService,
            "malformed 5xx response is transient");

    const auto unknown_error = lunar::api::classifyXboxServiceError(
        R"({"code":"FutureXboxError","message":"new server detail"})", 400);
    require(unknown_error.category == lunar::api::XboxServiceErrorCategory::Unknown,
            "unknown codes stay unknown");
    require(unknown_error.user_message.find("FutureXboxError") != std::string::npos,
            "unknown codes retain server detail");

    std::cout << "xcloud_session_support_test OK\n";
    return 0;
}

# GTA VI cloud compatibility audit (Switch)

Status: investigation branch; no entitlement bypass or platform impersonation is implemented.

## Verified from the current LunarNX source

- Cloud streaming uses the existing GSSV session flow: create session, poll state, fetch configuration, authorize the cloud connection, then exchange SDP/ICE and start WebRTC.
- `XboxApiClient::createSession` sends the requested title ID to the cloud `/v5/sessions/cloud/play` endpoint. It does not grant ownership or cloud-play entitlement.
- The session request's `os_name` is copied into both the device-info header and session settings.
- `makeCloudStreamProfile` currently selects `windows` for 1080p-or-higher profiles and `android` below 1080p. Its comment mentions Tizen as an experimental 1440p profile override.
- The Tizen device-info value found in `cleanupActiveSessions` is only used for the active-session cleanup request. It does not mean actual game-session creation is already using a Samsung TV profile.
- A response containing `NoEntitlement` means the service refused to authorize that title for the signed-in account. It is not evidence of a video decoder, WebRTC, Wi-Fi, or controller failure.

## Important boundary

Do not treat a Samsung/Tizen device label as a way to unlock a title or bypass an entitlement check. The client must use the platform/session flow Microsoft authorizes for it. A changed user-agent or device-info string cannot legitimately create ownership, cloud-playtime eligibility, or a supported-device entitlement.

## GTA VI validation plan

1. Verify the title's current Xbox Cloud Gaming availability and account requirements through Microsoft's official product/account surfaces.
2. On a supported Samsung TV, sign in with the same Microsoft account and verify that the account can launch the title. This separates account entitlement from Switch-client compatibility.
3. In LunarNX, record the exact cloud catalog entry/title ID and the structured error response for the same account. Redact access tokens, refresh tokens, cookies, device codes, and other credentials from all logs.
4. Only after the account successfully launches the title on an officially supported cloud endpoint, compare the documented session negotiation and media requirements with LunarNX's implementation.
5. Implement only protocol-compatible, authorized client changes; retain the existing Windows/Android profile behavior and add regression tests.
6. Build the Switch NRO and test on hardware. Do not call the title working until a real session reaches provisioned state and video/audio/input are verified.

## Current diagnosis from the user's latest screenshot

The Switch client reached Xbox cloud session creation and received HTTP 400 `DeviceTypeNotAllowed` for title `GRANDTHETAUTOVI`. This is a device/client eligibility rejection, not a missing decoder or a WebRTC failure. The user has separately confirmed GTA VI launches on the Samsung TV using a friend's account; that confirms the TV client can launch the title, but does not establish that the user's Switch session has an equivalent signed device identity. The user has since purchased the game on their own account, but purchase ownership alone does not authorize an unsupported client device.

The five user-provided DLLs were described as coming from another Xbox-related source. They are reference material for understanding the boundary between account authentication and console-specific device services. They do not provide a usable console certificate, attestation, or device token, and LunarNX must not attempt to synthesize or impersonate those trust signals.

The next validation should preserve the exact server error and compare account-side access independently from client/device eligibility. No Tizen/console identity spoofing is a valid fix.

## Regression checklist for a future implementation

- Existing Xbox sign-in and token refresh remain unchanged.
- Existing Xbox Cloud catalog browsing remains unchanged.
- Home/Remote Play session creation remains unchanged.
- Cloud session create/state/config/connect/SDP/ICE/delete lifecycle remains intact.
- No secrets are written to diagnostics.
- No unsupported platform identity is presented as a compatibility fix.
- Switch hardware test confirms video, audio, controls, reconnect, and clean session teardown.

## Implemented diagnostics in this branch

- `XboxServiceError` now classifies service responses as entitlement, authentication, generic access denied, region restriction, cloud capacity, unsupported client, transient service, or unknown.
- The classifier is used by cloud session creation, state polling, configuration, connect, SDP, ICE, and keepalive error paths. Unknown server details are retained in a bounded user-facing string.
- Specific service codes take precedence over generic HTTP status codes. An Xbox 403 with a `MarketNotAvailable` or `UnsupportedClient` code is not mislabeled as a sign-in failure; a generic 403 is reported as ambiguous access denied rather than assumed to be expired authentication.
- C++ regression cases cover nested error payloads, malformed 5xx responses, retryability, unknown codes, and 403 precedence.
- Run the focused host test with `make -f Makefile.desktop xcloud_session_support_test`.

## Current Microsoft purchase/cloud-play requirement (checked 2026-12-18)

Microsoft's GTA VI Xbox listing states that the game must be purchased separately and that cloud play requires eligible cloud playtime or an eligible subscription. The listing does not include GTA VI in Game Pass; the purchase and cloud-play access are separate requirements. This establishes the account-side requirements, not LunarNX client compatibility.

References:
- https://www.xbox.com/en-us/games/grand-theft-auto-vi
- https://www.xbox.com/en-us/play/games/grand-theft-auto-vi/9np019g7nzxt
- https://news.xbox.com/en-us/2026/12/08/grand-theft-auto-6-xbox-cloud-samsung-tvs-gta/

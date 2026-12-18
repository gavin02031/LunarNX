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

## Current diagnosis from the user's screenshot

The Switch client reached the Xbox cloud session-creation endpoint and received HTTP 400 with `NoEntitlement` for title `GRANDTHETAUTOVI`. This proves the request reached the service, but it does not prove that the account is entitled to play the title or that the Switch can decode its stream. The next useful test is an authorized launch using the same account on the user's already-working Samsung TV, after the account has the required purchase/cloud-play eligibility.

## Regression checklist for a future implementation

- Existing Xbox sign-in and token refresh remain unchanged.
- Existing Xbox Cloud catalog browsing remains unchanged.
- Home/Remote Play session creation remains unchanged.
- Cloud session create/state/config/connect/SDP/ICE/delete lifecycle remains intact.
- No secrets are written to diagnostics.
- No unsupported platform identity is presented as a compatibility fix.
- Switch hardware test confirms video, audio, controls, reconnect, and clean session teardown.

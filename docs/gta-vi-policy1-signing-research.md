# GTA VI: Policy 1 signing findings and Switch decision

Date: 2026-12-18
Branch: `gta-vi-cloud-compat-audit`

## Why this note exists

Research PR [starsix55/gta-vi-cloud-research#8](https://github.com/starsix55/gta-vi-cloud-research/pull/8)
corrects the earlier conclusion that `XblaSignDigest` was unrelated to the XSTS
signature header. LunarNX should preserve that correction, while keeping the Windows
desktop findings separate from SystemOS and hardware-attestation findings.

## What PR #8 establishes

The inspected binary is the Windows AMD64 desktop
`XblAuthManager.dll`, file version `10.0.26100.9974`, display version
`10.0.26100.8117`, SHA-256
`68f48f9a3ab7f945c6936114abe2f17ee2e4c2f2b170e784336f337dfcd7bc06`.

Static analysis reports:

- The XSTS builder at RVA `0xaa6c0` calls the Policy 1 request signer at
  `0x61a24`.
- The signer hashes a multi-field request envelope. It is not equivalent to
  signing the raw HTTP body or `SHA256(body)`.
- The packed signature header is 76 bytes before Base64 encoding: 4-byte
  big-endian policy version, 8-byte big-endian FILETIME, and 64-byte raw
  ECDSA P-256 `r||s`.
- The crypto initializer at RVA `0x4f30c` opens SHA-256 in both branches.
  It generates a software P-256 key only when `XblaIsConsole()` is false.
- The digest-signing wrapper at RVA `0x4f454` calls `BCryptSignHash` on
  the desktop branch and delay-imported `XblaSignDigest` on the console
  branch.

This is evidence about the inspected Windows binary's client-side control
flow. It is not proof that the SystemOS build uses the same implementation,
that its signing key is exportable, or that Xbox accepts a signature produced
by a different client identity.

## What the old experiments do and do not show

Earlier direct calls to `XblaSignDigest` using the raw request body or
`SHA256(body)` returned HTTP 403. Those tests did not reproduce the
multi-field Policy 1 digest described above. They therefore do not establish
that `XblaSignDigest` is irrelevant.

A captured console request's signature header decoded to 76 bytes. An earlier
replay returned HTTP 200 and a later replay returned 403. This is consistent
with freshness enforcement, but the exact rejection reason and freshness
window were not established.

The SystemOS implementation that produced the captured signatures, its key
storage, and the server's verification rules remain unknown.

## Why this is not yet a Switch fix

LunarNX's current GTA VI failure is HTTP 400 `DeviceTypeNotAllowed` at
GSSV session creation. That happens before SDP, ICE, WebRTC, decoding, audio,
or controller input.

A valid Policy 1 signature is an authentication/request-integrity mechanism;
it does not by itself change the signed device class or manufacture an
approved device attestation. The uploaded Windows DLLs are static-analysis
references, not a source of a usable Samsung/Xbox certificate, security
processor attestation, or trusted device token.

The Samsung TV path is a distinct supported client path. Copying its
`osName`, user-agent, device-info string, or session settings into LunarNX
would not reproduce its trusted identity. LunarNX must not synthesize
console/TV identity claims or attempt to mint/forge attestation.

## Engineering decision and next experiments

1. Keep the existing account sign-in and ordinary supported-device flows
   unchanged. Do not add a fake `SAMSUNGTV`, `XboxOne`, or `Scarlett`
   identity mode.
2. If implementing Policy 1 signing for a legitimately supported client
   flow, first recover the complete envelope field order, encodings,
   timestamp units, and key lifecycle from the relevant client implementation.
   Add deterministic unit tests against known non-secret test vectors before
   wiring it into any request path. Do not reuse captured signatures or keys.
3. Determine whether the official Samsung client can launch GTA VI using the
   user's own account, separately from the friend's account previously used
   on that TV. This is an account/eligibility check, not a Switch workaround.
4. Continue comparing LunarNX's request lifecycle only after a supported
   client has established that the account is eligible. Preserve exact
   structured server errors and redact all tokens, cookies, device codes,
   signatures, and personal identifiers from diagnostics.
5. Treat a session as working only after the service provisions it and the
   Switch receives verified video, audio, and controller input.

## Current status

- LunarNX classifies `DeviceTypeNotAllowed` as `UnsupportedClient` and
  does not retry it as a transient/network failure.
- The current branch's documented diagnosis remains that the rejection is
  at session eligibility, not media transport.
- No Policy 1 signer has been implemented in LunarNX.
- No trusted Samsung/Xbox device identity has been established for Switch.
- No new NRO build or hardware validation is claimed by this note.

## References

- [Research PR #8](https://github.com/starsix55/gta-vi-cloud-research/pull/8)
- [LunarNX compatibility audit](gta-vi-cloud-compatibility-audit.md)

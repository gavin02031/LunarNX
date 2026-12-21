# Social service implementation notes

LunarNX 0.6.5 uses a distinct implementation of the Xbox friends and messaging protocol, informed by [NXCloud by denpingus](https://github.com/denpingus/NXCloud/blob/de7268e27362acb655e3ea047c893d324a74f892/source/xbox.cpp) (GPL-3.0). No NXCloud source files are included or copied. The independently written LunarNX implementation remains under its existing license.

The Friends route uses the minimal PeopleHub decoration set and locale. The profile fallback does not imply offline status when presence is unknown. Messages use the authenticated account's own XUID, skip group conversations, omit deleted messages and support read-only text. No message content is logged or stored deliberately. Version 0.7 adds explicitly initiated text-only POST requests. Compose and Send are separate, failures retain the draft and never auto-retry. RTA and friend management remain deferred; live send and receipt require account validation.

The service endpoints may change and access depends on Xbox account permissions.

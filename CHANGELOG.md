# Changelog

Notable Xphere changes (including historical LunarNX releases) are recorded here by the automated release workflow.

## [2.8.4] (2026-12-25)

- Keep the focused Home recent-row title above the shelf, ellipsized and clipped to safe bounds, and hide it while the Guide is open so it no longer overflows the tile or collides with the X|S and cloud badges.
- Strengthen the Home top-bar scrim and shortcut backings over bright hero art, give the Friends and Free to play promo cards dark-glass depth, and add a focused-tile shadow without changing the integer recent-row slots.
- Improve Guide readability with a top-right HUD scrim, extra gamerpic margin, white Gamerscore with a G badge, and more footer padding on Profile & system.
- Keep My profile Recent cloud games above a dedicated A/B footer, fill the stat and highest-unlock cards with charcoal surfaces, and add bio and motto spacing under the profile header.

## [2.8.3] (2026-12-24)

- Add 21 Xbox mobile library titles to the Owned games seed, bringing the compiled catalog to 63 titles. New matches include Candy Crush Saga, Minecraft, PUBG: Battlegrounds, Red Dead Redemption 2, Roblox, Rocket League, The Sims 4, SMITE, and Vigor, plus store aliases such as Red Dead Redemption II, PLAYERUNKNOWN'S BATTLEGROUNDS, Little Nightmares II Demo, and PUBG Public Test Server.
- Keep Xbox-confirmed ownership and local marks, skip titles missing from the cloud catalog, and leave launch access unchanged.

## 2.8.2 (2026-12-24)

- Restore the Home recent-games row after v2.8.0 Yoga slot widths overflowed the 1144px shelf and pushed every cover except the first off-screen. Integer non-shrinking slots keep up to eight recent tiles plus the My games & apps collage on screen, with the focused cover still popping larger.
- Restore a charcoal top scrim behind the Home profile bar and a lower scrim behind the recent row and promo cards so white text stays readable over bright hero art.
- Keep the four Home promo card titles on a single line, and tighten Game Hub header/poster layout plus the Cloud Gaming launch progress track so those screens no longer clip or overflow.

## 2.8.1 (2026-12-24)

- Add the 42 Series X photographed library titles to the Owned games seed, matching catalog product IDs and names such as Apex Legends, the Assassin's Creed entries, Call of Duty, Fortnite, Grand Theft Auto V, and Overwatch 2.
- Keep Xbox-confirmed ownership and local marks, skip titles missing from the cloud catalog, and leave launch access unchanged.

## 2.8.0 (2026-12-24)

- Open Home hero art edge-to-edge with a lighter vignette, a floating three-zone top bar, larger focused covers with My color focus rings, and four Series X promo cards.
- Restyle the Game Hub as a translucent Series X sheet with inline title metadata, a 2:3 poster, recent achievement art, an accent PLAY button and GAME DETAILS.
- Tighten Full library with a Series X sidebar, underline category tabs, X|S and cloud badges, focused-only titles, a storage ring and a bottom-right hint pill.
- Match Cloud Gaming launch to the Series X connecting screen with full-bleed art, live status text and a thin white progress bar.

## 2.7.0 (2026-12-24)

- Restore the Series X Guide bottom-up accent gradient so the live My color wash rises from the bottom edge into deep charcoal, with a hairline border and readable rows, icons and footer badges.
- Expand My profile Recent cloud games across the full width, show Gamerscore with a G suffix, and restyle the action strip as charcoal rounded pills with hairline borders and the white breathing focus ring.
- Unify remaining dashboard screens with Series X charcoal surfaces, hairline borders and circular A/B/X/Y footer badges.

## 2.6.0 (2026-12-24)

- Redesign My profile as a Series X hero page with a full-width banner, ringed gamerpic, Gamerscore pill, charcoal action pills and Overview / Achievements tabs.
- Draw Guide and Game Hub button badges with the Borealis `regular` font so L/R pills and A/B/X/Y circles show their labels, and clip Guide drawing to the panel.
- Resolve missing Messages conversation pictures through Xbox Live batch profile lookup, then load them with the existing thumbnail normalizer and disk cache.
- Polish the chat drawer, My color checkmark, Settings tile borders and controller hints to match the Series X dashboard.

## 2.5.0 (2026-12-24)

- Show real gamerpics and achievement icons by rewriting TLS-broken Xbox image hosts and requesting supported 208px PNG/JPEG thumbnails.
- Keep the signed-in Guide profile picture in sync with Library and My profile, including after a cold start.
- Fill missing Game Hub Gamerscore from fetched achievement rewards when Title History omits the summary.
- Save Xbox Live profile, friends, achievements and the signed-in gamerpic in a bounded `cache/xboxlive` snapshot, then refresh in the background without wiping valid cached data.
- Darken Guide, Settings, My profile and Game Hub surfaces to Series X charcoal, and keep friend Gamerscore clear of the Guide scrollbar.

## 2.4.0 (2026-12-24)

- Restyle Home, Guide and Settings with Series X charcoal surfaces, hairline borders and high-contrast white text. Accent colors still drive active states.
- Highlight the focused tile with a white ring, inner gap and accent glow on Home, the Guide, library covers and Settings.
- Darken the lower Home scrim so hero art stays visible while Recently Played and the four action tiles remain readable on Switch Lite.
- Give the Guide a deeper translucent charcoal panel, circular A/B/X/Y and L/R badges, and a tighter clock and gamertag HUD.
- Keep streaming, sign-in, automatic updates and controller navigation unchanged.

## 2.3.0 (2026-12-23)

- Press + on a game to open its cover, access status and actions in a compact overlay. Press B or + to return.
- Guide panels slide in, Game details rises into view, and highlighted library covers and toolbar icons zoom in place. Reduced motion disables these effects.
- Five new dashboard sounds cover navigation, selection, back, opening the Guide and saved changes. Adjust menu volume in Settings → General → Console experience.
- Keep the existing audio toggle and preserve a separate audio path for streams.

## 2.2.0 (2026-12-23)

- Press ZR from Home for an Owned games shelf that includes both your manual marks and confirmed games. L and R page through the covers.
- Save your accent and wallpaper per gamertag. Choose Ribbons, Tide or Prism from the expanded background gallery.
- Preview related artwork when focusing the library and groups shortcuts. Home icons now show their names on focus.
- See the game title in animated confirmations for pins, favorites, Play later and ownership changes. Motion preferences apply to previews and confirmations.

## 2.1.0 (2026-12-23)

- Add games from Game details to Owned games with a single check. Manage local marks under Settings → Account. Xbox still determines streaming access.
- Filter any library tab by your marks, with sorting and counts in a separate toolbar above the covers.
- Show your gamerpic in Full library and Settings, and carry your profile banner into the Guide.
- Hide duplicate Home indicators behind the Guide and improve contrast for bright accents.

## 2.0.0 (2026-12-22)

- Home fits nine covers, with a title on the expanded game and gamerscore under the account name.
- The Guide has horizontal tabs, five dashboard shortcuts, a profile banner and markers for unread conversations. Chat opens in a narrower overlay.
- Full library moves filters above the grid and groups account, apps, groups and settings on the left.
- Settings uses a category sidebar and two columns of controls. Xphere updates show separate download, verification and installation segments.

## 1.5.0 (2026-12-22)

- Cycle Home collections with ZL and ZR. Page with L and R, open details with A or launch a focused game with X. B returns to Home.
- See saved favorites and Play later badges on the covers. Browse Surprise me or open More like this from a game hub.
- Press Y in the dashboard Guide to choose a collection, or X on a recent game to play. The Guide shows a clock, social counts and links from achievements to matching game hubs.

## 1.4.1 (2026-12-22)

- Contact OpenXBL directly with the entered key first. Verify the account using the Xbox ID from Home or the same native profile lookup Home uses.
- Distinguish connection failures, rejected keys, incomplete profiles, Xbox verification and worker errors. A failed link attempt leaves the previous saved account intact.

## 1.4.0 (2026-12-22)

- Link a matching personal OpenXBL account in Settings to sync profile, friends, play history and recent achievements.
- Save snapshots on the SD card across launches and load per-game awards and playtime on demand.
- Keep previous data during failed refreshes and rate limits. Use Sync now to refresh or Disconnect to remove the saved link and data.

## 1.3.0 (2026-12-22)

- Open the achievement gallery from the game popup to browse artwork, points, unlock dates and locked goals.
- Show per-game Gamerscore progress, with a fallback using complete paginated Xbox achievement data.
- Replace the Store QR card with a browsable US Xbox add-on preview and expand the About card.
- Check Xbox inventory during library refresh and report the sync status independently of cloud access. Existing caches refresh once after updating.

## 1.2.2 (2026-12-21)

- Retrieve Store descriptions when the lightweight cloud catalog omits them and preserve longer descriptions.
- Show Xbox-reported playtime, Gamerscore and achievement progress by numeric title ID, with recent game unlocks.
- Display unavailable values without substituting zero or estimating Xbox playtime.

## 1.2.1 (2026-12-21)

- Show the game hub in a centered popup with the dashboard or library visible above and below.
- Keep game artwork inside the popup and place the controller hints alongside the action buttons.

## 1.2.0 (2026-12-21)

- Open a game hub from Home, library, catalog, groups, profile and Guide. Choose Play explicitly to start a stream.
- Show landscape art, account access, recent matching achievements, a summary and a phone link to the official store when available.
- Draw focus inside the selected action tile to prevent detached rectangles on the catalog details screen.
- Separate ownership from launch permission, recognize account BYOG alongside subscriptions and refresh the account cache. Empty license lists no longer imply a purchase.

## 1.1.0 (2026-12-21)

- Introduce a skippable Xphere orbit animation with a synthesized startup chord.
- Add dashboard and settings sounds with a separate mute switch.
- Preview landscape artwork when a Home game stays focused. Keep the chosen wallpaper underneath and restore it when focus leaves.
- Add Settings → Console experience for saved device-wide preferences and Settings → Power options for sleep, restart and exit.
- Keep the existing in-game Guide disconnect action and streaming defaults.

## 1.0.0 (2026-12-21)

- Add Cloud playtime in Settings, with an official Xbox checkout QR handoff and a refresh-access action; no local payment processing or invented balance.
- Add Library status with actual loaded catalog, confirmed ownership and refresh status.
- Personalize Home with a persistent pins-only shelf and a move-pin-to-front action; keep existing account preferences backward compatible.
- Pin/unpin games from their details page. Search all cloud titles directly when a filtered library search has no matches.
- Make dashboard menus controller-friendly with explicit vertical focus routes and compact rows for larger option menus.
- Switch About and updater URLs to the renamed Xphere repository while retaining legacy download aliases and verified update installation.
- Preserve the v0.9 streaming engine and original-license attribution. Stability on real hardware, owned-library completeness and post-rename upgrade behavior still require verification.

## 0.9.9 (2026-12-21)

- Xphere v1.0 preview: new original icon, release banner and startup video asset, updated app metadata and user-facing branding. The video is supplied as a release asset, not played during app startup yet.
- Copy supported account and personalization files into the new installation directory with a staged migration and byte verification. Preserve the original LunarNX files as a recovery copy.
- Publish canonical Xphere.nro and SD-ready Xphere.zip while retaining identical legacy updater assets and checksums.
- Improve owned-game detection by combining authenticated title and MRU access evidence, and show ownership as unconfirmed rather than zero when the service does not identify purchases.
- Refine the library sidebar and focus order; preserve separate ownership and cloud catalog categories.
- v1.0 stability remains subject to Switch hardware testing, including streaming sessions and upgrade/restart behavior.

## 0.9.1 (2026-12-21)

- Unify Stream settings and Personalize Home with the existing Settings tile style, with category pages, larger color swatches and wallpaper previews.
- Preserve all existing settings and save behavior; restore the focused category when backing out of a detail page.
- Restore the live accent-color gradient on the lower portion of the dashboard and in-game Guide.
- Retain all v0.9.0 streaming changes without further performance tuning in this UI follow-up.

## 0.9.0 (2026-12-21)

- Start the streaming performance phase: cap cloud encoded-video ingress at 12 access units, 8 MiB and 180 ms, using keyframe recovery on overflow rather than displaying a growing backlog.
- Drop stale decoded frames in balanced/recovery playback without discarding the only available picture.
- Reduce bitrate on sustained decoder pressure even when network quality looks healthy, and count loss finalized in otherwise empty receive windows.
- Return to low-latency audio and video after distinct healthy network windows; do not count idle or duplicated samples as recovery.
- Preserve dashboard, Guide, updater, input cadence and Home/PlayStation scheduling.

## 0.8.10 (2026-12-21)

- Centralize stable updates under Settings → Software updates, with a persistent automatic-update toggle and installed version.
- Show a full-screen update activity with real downloaded bytes and percentage, verification, installation, current-version and error states.
- Offer Restart Now or Restart later after a verified update; request only an app relaunch through hbloader, after shutdown and successful deferred replacement when necessary.
- Preserve bounded downloads, NRO verification, backup and rollback behavior. Avoid opening an automatic update screen over an active game.

## 0.8.9 (2026-12-21)

- Add a profile overview with a controller-friendly recent cloud cover grid and an independent achievement tab.
- Feature an unlocked achievement on the local profile, persist it per account, and reset it to the automatic spotlight at any time.
- Recover additional friend and achievement artwork from alternate account fields, a profile lookup for missing friend photos, normalized thumbnail parameters, and alternate PNG/JPEG/original requests. Retain bounded downloads and focus retries.
- Preserve the in-game Capture Guide and the verified v0.8.8 updater changes.

## 0.8.8 (2026-12-21)

- Stream updater downloads directly to the SD card with bounded memory and verify the staged executable before replacing it.
- Respect the running NRO path, retain the previous executable, and retry a locked-file replacement after normal shutdown.
- Report distinct connection, checksum, installation-path and SD-card errors and persist sanitized updater diagnostics.

## 0.8.7 (2026-12-21)

- Refresh the in-game Guide with a wider themed panel, prominent Resume action, grouped game and stream controls, and correctly aligned icons.
- Use the native applet Capture short-press notification to toggle the local Guide during active streaming where supported. Restore normal Capture behavior on pause, focus loss and exit; keep L + Minus and the edge swipe as fallbacks.
- Remove the floating title strip above the Home covers during normal navigation while retaining loading, empty-library and error messages.

## 0.8.6 (2026-12-21)

- Redesign Guide Home with a featured recent game, compact navigation and a bottom grid for groups, catalog, settings and search.
- Keep large Home covers, align the animated focus border and place the game title above the shelf.
- Customize your local profile with six banners, a motto, personal detail visibility and a recent achievement spotlight.
- Read cloud access fields across title response layouts and refresh legacy cached classifications. The service may omit purchases and non-cloud games.
- Open Home settings for Update now or opt in to automatic stable updates on dashboard load. Install this build manually first at /switch/LunarNX/LunarNX.nro. Keep the app open during updates and relaunch to use the new version. The previous executable is retained as LunarNX.nro.bak.

## 0.8.5 (2026-12-21)

- Pin up to seven games to Home and create three named groups (eight games each), with square cover shelves and direct launch/details actions. Preserve owned/catalog filtering separately.
- Persist account-specific pins, groups, local successful-launch history and visual preferences through bounded, recoverable writes. Resolve saved identities against current catalog data.
- Add reduced-motion Home rendering, background dimming, Prism and Tide dynamic artwork, and bounded local PNG/JPEG wallpapers from the SD card.
- Extend the Guide with an unread-message view, friend summaries and achievement detail pages; use actual returned service data only.
- Open the same account/social Guide from the in-stream options without terminating the session, using existing UI input ownership and presentation suspension paths.
- Add an on-demand GitHub release check. No background polling, credential sharing, auto-install or changes to the streaming engine.

## 0.8.1 (2026-12-21)

- Split Owned games (conservative direct-license inference from account entitlement metadata) from the full cloud catalog; label subscription, free, unknown and unavailable access rather than guessing purchase status.
- Retain every service-returned catalog title, including inaccessible ones; prioritize direct licenses during metadata hydration and resolve missing artwork/names for visible pages in cancellable bounded requests.
- Search raw title IDs with normalized punctuation and spacing, so unhydrated catalog titles remain discoverable.
- Persist account-scoped entitlement cache, invalidate legacy access data and clear cached account data on sign-out.
- Restore Home focus enlargement with fixed layout slots and draw-only animation; use actual recent and available titles rather than unowned catalog entries.
- Improve account image URL/field parsing, retry failed focused artwork, load the first 24 rows, request JPEG/PNG with bounded downloads, and independently load the profile picture.
- Fix false gamerpic load success and avoid redundant cached artwork download jobs.
- Remember library sort and cover density; use recoverable atomic saves for Favorites and Play later.
- Correct release ZIP folder names, linearize large catalog iteration/deduplication, and preserve the existing launch and streaming path.

## 0.8.0 (2026-12-20)

- Add Play later as a persistent local collection alongside Favorites, with contextual actions.
- Add a dedicated cloud catalog and game detail pages with metadata when supplied, official Xbox Store QR handoff and direct Play actions where available. No inferred ownership or pricing.
- Improve library categories, page ranges, genre search and controller focus routing.
- Promote successfully connected games into session recents on Home and Guide without resizing the recovered shelf.
- Add an on-demand catalog HTTPS connection check and library cache size in dashboard settings; no startup network changes.
- Preserve the Guide, profile, personalization and streaming pipeline.

## 0.7.4 (2026-12-20)

- Match the accepted Guide dock geometry and palette in conversation views; compact chat bubbles, timestamps, reply area and a Y shortcut to the latest loaded message.
- Rebuild the profile with a gamerpic banner, real account details when provided, recent unlock and score summaries, selectable achievements with descriptions and unlock dates.
- Request optional profile fields only when opening the profile, falling back to the existing profile request if unsupported.
- Add twelve accent colors and selectable preview cards for Aurora (animated), Dusk, Midnight and Accent glow backgrounds, retaining Orbit and game artwork.
- Preserve current Guide, instant game launch, streaming, and recovered Home shelf geometry.

## 0.7.3 (2026-12-20)

- Rebuild the Guide as a fixed two-column charcoal dock with dedicated navigation rail, accent-selected tabs and real gamerpic access.
- Separate primary destinations, recent game artwork and compact Favorites/Search shortcuts; preserve direct A-button launch.
- Add a dedicated profile summary inside the Guide with large gamerpic and Gamerscore, plus functional profile and system actions.
- Add distinct social cards, contextual controller hints, and explicit directional routes for the Guide's quick actions.
- Make chat bubbles adapt to message length and wrap long text.
- Keep the recovered 0.7.2 Home startup, library, authentication and streaming code unchanged.

## 0.7.2 (2026-12-20)

- Recovery build for reported instant exit to Switch home on 0.7.1.
- Hardware comparison: 0.7.0 opens successfully; 0.7.1 exits immediately. Restore the exact 0.7.0 Home shelf and navigation, removing the focus-resize and explicit neighbor-route changes.
- Preserve the 0.7.0 six-column library and local favorites.
- Retain 0.7 conversation overlay, messaging implementation, profile presentation and Settings changes.
- Add release-enabled startup breadcrumbs to switch/LunarNX/lunarnx.log for each major initialization stage.
- Actual hardware startup remains to be verified.

## 0.7.1 (2026-12-20)

- Home shelf transfers the large featured cover to whichever game receives controller focus. Other games return to compact size, keeping the shelf width constant.
- Explicit left/right routes preserve navigation as cover sizes change; A still launches immediately and Plus still opens game options.

## 0.7.0 (2026-12-20)

- Add a translucent conversation panel with avatars, alternating message bubbles, a draft editor and explicit Send action.
- Implement text-only Xbox message requests with conservative 256-byte validation, redacted diagnostics and no automatic resend on failure.
- Refresh the conversation after a successful request and preserve pending drafts on unconfirmed delivery.
- Add device-local favorites with a persistent library filter and game context menu actions.
- Refine the Guide background and profile presentation; improve library density with six compact square covers per row and visible match counts.
- Restyle Settings categories and controls while retaining all existing settings functionality.
- Live presence, message delivery and hardware appearance still require account and Switch testing.

## 0.6.5 (2026-12-20)

- Use NXCloud's documented-in-source minimal PeopleHub decorations and localized service headers; retain the working profile fallback and prefer online friends.
- Add a Messages Guide tab with inbox previews, unread indicators and read-only conversation history for supported one-to-one Xbox conversations.
- Friends with valid account IDs can open conversations; message writing and notifications are deferred to v0.7.
- Refine the Guide with five compact tabs, lighter row treatment, cleaner panel edge and artwork loading on focus beyond the first visible rows.
- Integrate app shortcuts into the library grid rather than a separate options panel.
- Credit NXCloud (denpingus) as a protocol reference. No GPL source has been copied into LunarNX's MIT code.

Live presence and messaging service access need account/device testing. No messages are sent by this version.

## 0.6.0 (2026-12-20)

- Dedicated signed-in profile page accessible from the Home gamerpic and Guide, displaying real Gamertag, Gamerscore, account tier when available, and recent achievements.
- Friend and achievement cards display available Xbox artwork through the bounded poster cache, with status and game-specific detail.
- Friends now falls back to the documented profile people service when PeopleHub rejects the request. Missing presence is explicitly labeled, not invented.
- Guide profile and tabs have explicit controller navigation; Guide and profile use native activity transitions.
- Refine Home shelf spacing and Settings focus and category spacing, while preserving instant game launch and personalization.
- Increase fixture and UI regression coverage in the release workflow.

Live service access and updated rendering require Switch hardware validation; party chat, messaging and unlock notifications are not implemented in this release.

## 0.5.0 (2026-12-20)

### Dashboard redesign

- Rebuild the Guide with a dark inset panel, dedicated People and trophy icons, a recent games section with cached square artwork, and a controller footer.
- Fix overlapping icons and text in library filters; separate header title and controller hints, darken navigation surfaces, and provide more room around the game grid.
- Reshape Settings with a dedicated category rail, separate content surface, darker controls, and improved spacing.
- Make personalization color choices compact and arrange wallpaper shortcuts as cards.
- Request the PeopleHub Friends collection using contract 7, with a signed-in XUID fallback and retry shortcut. Sort favorites and online friends first.
- Preserve instant A-button launch, the actual gamerpic, and title artwork behavior.

Friends and the updated visual layout still require real-account Switch validation.

## 0.4.1 (2026-12-20)

- Prefer genuine square catalog artwork using asset dimensions, with aspect-preserving fallbacks when square art is unavailable.
- Refresh legacy artwork metadata on startup and retain the cached library on network failure.
- Rework the Guide with a dark neutral panel, centered tab icons, restrained accent indicators and structured achievement rows.
- Use the Xbox PeopleHub social decorations request and show HTTP status when social access fails.
- Preserve instant A-button game launch and show unobstructed Home artwork.

## 0.4.0 (2026-12-20)

LunarNX's cloud dashboard update brings a unified Settings screen, a signed-in Xbox profile and expanded controller navigation to Nintendo Switch.

### New features

- Home retrieves the signed-in Xbox gamerpic; the Guide reuses the account image.
- My games & apps includes a dedicated Apps page, compact and larger game covers, recent games, new games, sorting and search.
- Settings brings interface language, streaming resolution, decoder, picture processing, controller mapping, vibration, cloud region, game language, personalization and account controls into one screen.
- Open the Guide with Minus and switch Home, Friends, Achievements and Profile & system tabs with L/R.
- Press A on a game to launch it. Press Plus for game information and background options.
- Choose the animated Orbit background, game artwork or the default background, along with your preferred accent color.
- Friends and unlocked achievements load from Xbox services when the signed-in account can access them.

### Improvements

- Localized updated navigation labels and controller hints.
- Bounded account downloads and cancelled abandoned social requests.
- Release ZIP, standalone NRO and SHA256 checksums are generated after successful build checks.
- In-app About release notes use the same changelog as GitHub Releases.

### Known limitations

- Xbox social and achievement access depends on account and service permissions.
- Live account responses, rendering, and cloud playback require verification on real Switch hardware.

## [0.3.3](https://github.com/thinkzhou/LunarNX/compare/v0.3.2...v0.3.3) (2026-09-07)


### Bug Fixes

* **xbox:** restore Home WAN recovery and latest-frame presentation ([1a9b361](https://github.com/thinkzhou/LunarNX/commit/1a9b361409a77f91e0fd01111999bb5aaa1b85b3))
* **xbox:** restore Home WAN recovery and latest-frame presentation ([6bd2583](https://github.com/thinkzhou/LunarNX/commit/6bd2583f62aafe6c22e0cfc124ce3bc22ff1a609))

## [0.3.2](https://github.com/thinkzhou/LunarNX/compare/v0.3.1...v0.3.2) (2026-09-07)


### Bug Fixes

* avoid GPU lock inversion when stopping streams ([76a8a2f](https://github.com/thinkzhou/LunarNX/commit/76a8a2f5df0d26ecf4a7a357c60dd978bcec2e52))
* prevent deadlock when exiting a stream ([011a0c9](https://github.com/thinkzhou/LunarNX/commit/011a0c9a407d97798445d0268d3d712a72255960))
* **release:** match Sphaira package layout ([dff50b9](https://github.com/thinkzhou/LunarNX/commit/dff50b98da6028ba90d964f727e7ce8864fb2d97))
* **release:** match Sphaira package layout ([5f5e5ec](https://github.com/thinkzhou/LunarNX/commit/5f5e5ec60d0c5e0f54c4ccfdfcb51dbaa23cc875))

## [0.3.1](https://github.com/thinkzhou/LunarNX/compare/v0.3.0...v0.3.1) (2026-09-04)

LunarNX 0.3.1 focuses on faster reconnection, safer stream teardown, and
predictable release packaging. It reuses successful Xbox and PlayStation
network routes, improves cancellation and UI lifecycle handling, and publishes
stable assets for Sphaira installation.

### Features

* **ps:** reuse successful remote routes ([ddba4b1](https://github.com/thinkzhou/LunarNX/commit/ddba4b1b2f9d05f996dda794625da412244a44d1))
* **xbox:** reuse successful ICE paths ([a600fe7](https://github.com/thinkzhou/LunarNX/commit/a600fe75474abf85b0f84b1df183df2406d449a1))
* **xbox:** speed up stream exit and reuse ICE paths ([5a6eb0d](https://github.com/thinkzhou/LunarNX/commit/5a6eb0dd2ad57f2869b8a93fb4fb0095ecd4c9e6))


### Bug Fixes

* **ps:** restore remote connection reliability ([5673b42](https://github.com/thinkzhou/LunarNX/commit/5673b4290be0d3acd5b06415d852caa785ec0690))
* **ps:** restore remote reliability and reuse successful routes ([845e8d5](https://github.com/thinkzhou/LunarNX/commit/845e8d51572c26b47ae465ab30b4280e0ce343cc))
* **release:** make versions and packages future-proof ([9ccaef7](https://github.com/thinkzhou/LunarNX/commit/9ccaef75321e7d4cc79cc01fb41aeccc7581c692))
* **ui:** coordinate async teardown with view lifecycle ([e3268a1](https://github.com/thinkzhou/LunarNX/commit/e3268a13408c26579d841132c80b71d3aee76685))
* **ui:** harden stream exit and connection cancellation ([52d203f](https://github.com/thinkzhou/LunarNX/commit/52d203fe971b9390669b46386b2822e5fce3f71e))
* **ui:** harden stream exit rendering ([9f7a012](https://github.com/thinkzhou/LunarNX/commit/9f7a01280db1fca5a5069da487e45c022bbf071b))
* **ui:** preserve Borealis dialog animations ([7223402](https://github.com/thinkzhou/LunarNX/commit/7223402ba93a3d9104b3e141a5d2767542559a7c))
* **ui:** preserve readable generated release notes ([aa86dee](https://github.com/thinkzhou/LunarNX/commit/aa86dee4e6240b14c0f6b7fc229ed028a5ab00fb))
* **ui:** serialize stream connection cancellation ([69dfd2e](https://github.com/thinkzhou/LunarNX/commit/69dfd2ec039d87d82eb6d17eefed1d4d51bfa7b5))
* **ui:** show 0.3.0 release notes in About ([bac78be](https://github.com/thinkzhou/LunarNX/commit/bac78be29f90f8507c3a9539a1c3012cb1ea898e))
* **xbox:** cancel network waits during stream exit ([7ab4ef1](https://github.com/thinkzhou/LunarNX/commit/7ab4ef1b40ecb2861c038dc96257e91fb9407434))


### Documentation

* add Chinese getting-started guide ([9158bc3](https://github.com/thinkzhou/LunarNX/commit/9158bc37055710420a667ee0e1b3cbbc86a35c35))
* add concise QQ group usage notice ([b5ac46c](https://github.com/thinkzhou/LunarNX/commit/b5ac46cbafca77e7fe8d388018ea69ce1adbaaa6))
* clarify stable ZIP extraction path ([5b60e36](https://github.com/thinkzhou/LunarNX/commit/5b60e363bf4f1081e8a95d9e133d702bbcf721c3))
* note legacy release asset names ([5d59d36](https://github.com/thinkzhou/LunarNX/commit/5d59d36596adbb28f005d15a0f2cfd6042c70304))
* refresh project status and references ([2bc7b16](https://github.com/thinkzhou/LunarNX/commit/2bc7b166a3ef772feb65b75b68d2dda010cb267e))
* refresh project status and references ([3abda3a](https://github.com/thinkzhou/LunarNX/commit/3abda3a35305aaeb271bcc9c859080d623b79dc4))
* **release:** document stable Sphaira install paths ([e669feb](https://github.com/thinkzhou/LunarNX/commit/e669feb0a02c52cc90e897084219b9a3513ea41c))
* **ui:** credit XStreaming and PeaSyo ([f61e7c7](https://github.com/thinkzhou/LunarNX/commit/f61e7c7ed287f97454f1d69b5b0ef149c78dec68))

## [0.3.0](https://github.com/thinkzhou/LunarNX/compare/v0.2.0...v0.3.0) (2026-09-02)

LunarNX 0.3.0 is a major streaming-stability update for Xbox and PlayStation. It improves controller responsiveness, audio/video recovery, PlayStation pairing and startup, rendering correctness, and the overall in-stream experience.

### Xbox streaming

- Added network-aware streaming policies for low-latency local play and more variable cloud connections.
- Improved recovery from burst packet loss, high RTT, RTP gaps, token refresh failures, and long-running video stalls.
- Made controller delivery more reliable under data-channel backpressure, reducing sticky or missing button transitions.
- Stabilized low-latency audio playback and recovery after audio-source resets.

### PlayStation streaming

- Expanded local PS4 and PS5 discovery, pairing, wake-up, and connection handling, including offline-activated consoles and phone-assisted pairing.
- Improved saved-console routing and host probing so previously paired consoles can reconnect more reliably.
- Hardened PSN and local session startup, teardown, first-frame handling, decoder recovery, and packet-loss recovery.
- Improved high-bitrate playback, including 30 Mbps streams, while keeping PlayStation buffering and recovery independent from Xbox policy.
- Restored Remote Play vibration on Switch, including PS5 DualSense haptics and legacy rumble, with clean shutdown when a stream ends.

### Video, audio, and controls

- Fixed the green line at the bottom of 720p video by keeping NV12 storage padding out of visible texture dimensions.
- Fixed false renderer-stall recovery when opening in-stream settings or button mapping, preventing unintended disconnects and crashes while keeping transport and decoder recovery active.
- Separated Xbox and PlayStation video paths so each protocol can apply its own buffering and recovery policy.
- Improved audio/video queue handling, hardware-decoder acceptance checks, and keyframe recovery after corruption or loss.
- Added independent Xbox and PlayStation button-mapping profiles.
- Prevented the in-stream quick menu from leaking input to the remote console and made stream exit progress clearer.

### Interface and distribution

- Redesigned Xbox Cloud Gaming library browsing.
- Rebuilt the in-app About area with controller-friendly Project, Changelog, Community, and Support pages.
- Added direct project and release links, QQ and Discord community access, and optional support QR codes.
- Added clearer update download progress, speed, and ETA reporting.
- Added versioned GitHub releases with NRO and ZIP packages plus SHA-256 checksums.
- Added a Sphaira app-store banner and refreshed the English and Simplified Chinese installation and feature documentation.
- Added clearer diagnostics for connection, media startup, loss recovery, and shutdown failures.

### Notes

- LunarNX remains early-stage homebrew software. PlayStation local pairing and streaming need broader testing across console models, firmware versions, and network environments.
- Launch LunarNX through Homebrew Menu title override/full-memory mode; Applet Mode does not provide enough memory for reliable streaming and hardware decoding.

## 0.2.0 (2026-08-14)

This version is the baseline for automated releases.

# Xphere

![Xphere — your games, wherever you play](res/branding/Xphere-banner.png)

**Your Xbox library. Wherever you play.**

Xphere is an independent, unofficial Xbox Cloud Gaming client for homebrew-capable Nintendo Switch systems, optimized for Switch Lite. Its controller-first dashboard, configurable Guide and low-latency streaming bring cloud gaming into a handheld console experience. No Xbox console is required; access to the game and a supported region are required.

[Download latest release](https://github.com/gavin02031/Xphere/releases/latest) · [Build status](https://github.com/gavin02031/Xphere/actions) · [Changelog](CHANGELOG.md) · [Report an issue](https://github.com/gavin02031/Xphere/issues)

**Xphere v2.4.0 · Series X|S dashboard**

Press **+** on a cover to open its options without leaving the current page. Press **B** or **+** to dismiss the menu. Guide panels slide in from the left. Library covers and shortcut icons animate in place while the controller targets stay fixed.

**Settings → General → Console experience** lets you toggle menu audio and cycle through four volume levels. The dashboard uses original sound effects for navigation, selection, back, the Guide and save confirmations. The menu audio output closes before streaming.

In Game details, move up from the first action and press A on **Mark as owned** under the cover. The check disappears after saving. Use **Full library → Owned games** to see Xbox-confirmed and manually added games together. **Filter by marks** shows your own selections within the current tab. Select **Marked only** again to clear the filter.

Open **Settings → Account → Manage owned games** to switch individual marks off or back on before leaving. Marks are stored locally per gamertag. Removing one leaves Xbox-confirmed licenses intact. A mark cannot grant cloud access or add games missing from the catalog.

Press ZR once from Home to open the Owned games shelf. Use L and R to page through it. Your gamertag keeps its own accent and background selection, starting with the existing device theme. Customize your Home → Set as background includes nine previews. Disable motion in Accessibility to pause animated backgrounds and transitions.

The selected game expands in place on Home. Press Minus for the Guide. Use L and R across the top tabs, then A to enter a section. Below recent games, five shortcuts open unread messages, groups, the cloud catalog, search and settings. The bell shows unread conversations only.

Full library has six filters above the covers. Press ZL or ZR to switch filters, Y to search and B to clear search or return Home. In Settings, choose a category on the left and move right to its tiles. Accessibility includes motion, wallpaper dimming, cover size and console experience options. The update screen tracks Xphere application updates only.

On Home, press ZL or ZR to cycle through Home, Owned games, Recently played, Favorites, Play later, New additions and Surprise me. Use L and R to page through nine covers at a time. B returns to the pinned Home row. A opens the game hub. X on a focused game starts the cloud launch flow, and X away from the row refreshes. A gold star marks favorites and a clock marks games saved for later.

Open the Guide with Minus. Y opens the collection picker. X on a recent game starts streaming and A shows details. In the dashboard Guide, an achievement can take you to its game when the catalog has one unambiguous match. From a game hub, select the magnifying glass for More like this. Xphere uses genre and publisher metadata and excludes the original game. Surprise me shuffles games with known cloud access. Xbox still checks access at launch.

## Optional OpenXBL sync

Sign in to Xbox, then go to **Settings → OpenXBL → Enter API key**. Use a personal key from [OpenXBL](https://xbl.io/dashboard) linked to the same Xbox account. This optional third-party service receives requests for profile, friends, title history, achievements and game stats. Streaming and messages stay on the native connection. Play history cannot establish a purchase.

The key and snapshots are stored unencrypted in the app data folder under `openxbl/`. Keep SD backups private. Disconnect to clear this integration’s key and cache, and revoke exposed keys on the dashboard. Never include a key in a bug report.

On access, Xphere reuses friends for 15 minutes, recent achievements for an hour, history and game details for six hours, and profile data for a day. Game details load as you open each hub, with a 32 MiB game cache. **Sync now** refreshes the main lists and marks older game snapshots for refresh on next use. If a refresh fails, saved data may be stale.

## Interactive game hubs

Select a game to open its hub in a wide popup over the dashboard or library. Press A on Play to stream, move right for collection actions, or press B to return. Press Up from Play to browse achievements. Move right to read the game description or explore add-ons. Highlight an item for artwork and progress, then press A for details. The hub uses Xbox-reported playtime and game-specific Gamerscore. It can calculate progress from a complete set of achievements. Secret goals stay hidden until unlocked. The add-on gallery previews up to 24 items from the US Xbox Store when available. It does not sell or install content.

After updating, refresh the library while signed in. Settings → System → Library status shows whether Xbox inventory responded. Owned games checks direct game licenses in account inventory alongside explicit ownership and account-specific bring-your-own-game evidence from Xbox. Bundles, unsupported inventory formats and permissions may limit coverage. A game can appear here even if Xbox blocks cloud play. This list covers titles returned by cloud services and may omit purchases. Subscription access, catalog membership and recent play alone do not count as ownership.

Press A or B to skip the startup animation. In **Settings → Console experience**, independently switch startup, menu audio and game art on focus on or off. These choices are saved on this device. Pause on a Home game to preview its art. Move off the row to see your wallpaper again.

**Settings → Power options** offers sleep, app restart and exit. If the system declines sleep, use the physical POWER button. Restart uses the homebrew loader and requires a compatible launch path. During streaming, open the Guide with Capture and disconnect to return Home.

## Highlights

- Native, controller-first dashboard with game cover art, library categories, search, favorites and play later.
- Xbox account, friends, messages, profile and achievements where service data is available.
- Personalized home backgrounds, accent colors and a compact Guide that opens during play.
- 720p streaming profile with adaptive bitrate, bounded video queues and recovery after network changes.
- In-app software updates, with a restart flow and migration from LunarNX.
- Original Xphere branding and an [intro concept video](res/branding/Xphere-startup.mp4). The app renders its own lightweight animation in real time.

## Install

1. Back up any existing LunarNX installation. Existing users can use Software updates in the app; the legacy release asset is retained for compatibility.
2. Extract `Xphere.zip` to the SD root or copy `Xphere.nro` to `sdmc:/switch/Xphere/Xphere.nro`.
3. Open hbmenu in full-memory mode using title override on a homebrew-capable Switch. Launch Xphere. On first launch it stages supported LunarNX account and preference files into `sdmc:/switch/Xphere/data` and preserves the old files. Rebuild any forwarder in Sphaira after confirming everything works.

**Ownership and compatibility:** Real hardware regression testing remains required. Ownership is based on confirmed cloud-access evidence, not a complete Microsoft Store receipt history. An unconfirmed library does not mean you own no games.

The app restores a cached catalog when available. Press **X** on Home to refresh it and fetch square tile artwork. Older catalog entries and titles without a square tile use cropped posters. Never share your sign-in code, token files or SD card data folder.

## Dashboard

Home uses a controller-first, console-style dashboard with original Xphere branding. Move up from the games to reach My games, Cloud catalog, Guide, Search and Settings. The Guide includes up to three recent games. Its lower shortcuts open Game groups, Cloud catalog, Settings and Search.

In My games, choose a category on the left with **A** and press **Right** to enter the grid. Move left from the first column to return to categories.

| Control | Action |
| --- | --- |
| D-pad or left stick, A | Select a game or open a dashboard tile |
| Minus | Open the Guide from Home or the library |
| Plus on a game in Home or the library | Open game options, including wallpaper and pins |
| Y | Search the cloud catalog |
| ZL / ZR | Change Home collections or library categories |
| B | Clear search, go back, or return to the account screen |
| Capture button, L + Minus, or swipe left from the right edge during play | Open the local Guide for resume, performance, settings, controls and disconnect |
| B while the Guide is open | Close the Guide |
| L + R + Plus during play | Send the Xbox Guide button |
| Minus + Plus twice within three seconds | Disconnect |

In a game the face buttons map by position. Switch B corresponds to Xbox A. Change the mapping in Xbox settings. Switch triggers are digital.

## Personalize Home

Open **Personalize Home** from the second wide tile on Home or the controller icon at the bottom of the Guide. Select an accent color with **A**. To change the wallpaper, highlight a game on Home or in the library and press **Minus**. Use **Restore default background** to bring back the contour wallpaper. Xphere saves both choices on the SD card.

Launching a game shows its artwork full screen. Xphere uses a cached cover while it looks for widescreen art from Microsoft. If widescreen art is unavailable, it falls back to the cover. The artwork clears when the first frame renders or after ten seconds in the stream view. Press **B** to cancel during connection.

## Wi-Fi and picture quality

Start with 720p and hardware decoding. The 720p receiver requests 6 Mbps initially and adjusts between 3 and 10 Mbps. It uses packet loss after repairs, local queue pressure, latency changes and decoder recovery events. A clean connection allows the target to rise again. The server determines the delivered rate. Persistent interference, poor signal and network outages can still interrupt playback.

The library loads up to 20 games per page. Home uses nine covers and reuses those textures for the wide tiles. Higher resolution profiles remain available in stream settings. For a weak connection, leave upscaling and other optional filters off.

## Build

Use the pinned Docker image and the legacy libpeer checkout. From a clean checkout run

```sh
./scripts/setup_dependencies.sh
docker run --rm --platform linux/amd64 -v "$PWD:/work" -w /work \
  devkitpro/devkita64:20251117 bash scripts/build_switch_in_container.sh
python3 tests/switch_nro_bss_test.py
```

The output is `build/switch/LunarNX.nro`. The Switch target excludes PlayStation sessions and the Chiaki libraries. This repository retains upstream modules and research tools. Older documentation and changelogs describe features of upstream LunarNX.

## Hardware verification

Early hardware feedback: the project owner reported smooth Fortnite gameplay on Switch Lite with the v0.9 streaming improvements. This is a qualitative report, not a measured latency benchmark or certification of v0.9.9.

On a Switch Lite, check first sign-in, cached startup, menu focus, game launch and disconnect. During a 720p session, compare the performance overlay on a stable network and a congested one. Check for visible freezes, input delay and recovery after signal improves. Host simulations cannot establish real Xbox service behavior.

## Credits and license

Xphere is based on LunarNX by thinkzhou and builds on [chiaki-ng](https://github.com/chiaki-ng/chiaki-ng), [libpeer](https://github.com/sepfy/libpeer), [Borealis](https://github.com/XITRIX/borealis), [FFmpeg](https://github.com/FFmpeg/FFmpeg), [libnx](https://github.com/switchbrew/libnx), [deko3d](https://github.com/devkitPro/deko3d), [Moonlight-Switch](https://github.com/XITRIX/Moonlight-Switch), and other projects listed in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Xbox and PlayStation protocol behavior and client workflows were also studied with [XStreaming](https://github.com/Geocld/XStreaming) and [PeaSyo](https://github.com/Geocld/PeaSyo); they are reference projects rather than bundled LunarNX runtime dependencies.

Original LunarNX code outside the PlayStation module is available under the MIT License. PlayStation support links against chiaki-ng under AGPL-3.0. A combined binary containing the PlayStation path must be distributed under AGPL-3.0 terms with the complete corresponding source code and applicable dependency modifications available. See [LICENSE](LICENSE), [LICENSES/AGPL-3.0.txt](LICENSES/AGPL-3.0.txt), and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Xphere is a fork of LunarNX and is not affiliated with, authorized by, or endorsed by Microsoft, Xbox, Sony Interactive Entertainment, PlayStation, Nintendo, or the maintainers of the referenced projects. All product names and trademarks belong to their respective owners.

### Cloud playtime

Settings → Account → Cloud playtime opens a QR handoff to the official Xbox cloud gaming page. Complete purchase on your phone with the same Microsoft account, then select Refresh cloud access. Xphere does not process payments or display an unverified hour balance. Settings → System → Library status shows catalog and confirmed-owned counts plus the latest refresh status. Personalize Home → Home preferences has a pins-only shelf mode; use a pinned game’s options to move it to the front.

# Changelog

All notable changes are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

### Added

- **View Modes & Tile Density:** new Settings → Appearance → View Mode (`[ui] view = compact|normal|large|list`)
  supporting 8-column compact, 6-column normal, 4-column large, and 1-column horizontal list views.
- **Hidden Games & In-UI Category Creation:** hide/unhide individual games from Details (`<data>/hidden.ini`) with a
  Settings → Library toggle (`[library] show_hidden`), and create custom categories directly on the Wii via
  `+ New Category` in Details.
- **Random Game & PIN-Protected Game Deletion:** press `+`/`R` (or click `+ Random`) in the JumpBar to focus a random
  game from the active view; delete file-based games (including split `.wbf1`..`.wbf9` parts and GC `disc2.iso`) from
  Details behind Parental PIN and confirmation.
- **Banner Enhancements:** seamless `opening.bnr` extraction from split `.wbfs`/`.wbf1`..`.wbf9` Wii games, plus BRLYT
  `wnd1` window content quad and `txt1` UTF-16BE text pane parsing and rendering.

### Changed

- **Rebrand to Rivo:** renamed the launcher, Homebrew Channel bundle (`apps/rivo/`), data directory (`rivo/`),
  save metadata (`rivo-save.ini`), and repository to **Rivo**, with a new Wii-inspired logo and `128×48` HBC icon.
  Legacy `newlauncher/` data directories and `apps/newlauncher/` are migrated automatically on startup.
- **Scrolling & HOME Menu:** added exponential smooth scrolling (`SmoothValue`), grid/settings scrollbars,
  pointer edge-scrolling and L/R page scrolling in Settings (`28 px` rows), and a redesigned 3+2 HOME menu with
  dimmed backdrop, live clock, clickable Close button, and Wii-style controller battery pills.
- **Automated Save Backups:** added SHA-256 deduplication (`backupUnitIfChanged` + `latest.sha256`), automatic
  background backups of recently played games on startup and before game launch (`[saves] auto_backup = 1`),
  one-click "Back up all saves" in Settings, and pointer-clickable backup rows in the Saves overlay.
- **Modularization & Docs:** extracted app-level filesystem/config/migration/frame helpers into `src/app/app_fs.cpp`
  and updated `docs/user-guide.md` and `docs/STATUS.md` to current `rivo/` paths and status.

### Fixed

- **Remote Control `KEY` stability:** suppress IR pointer input during injected `REMOTE KEY` frames so simulated
  Dolphin IR jitter no longer resets tile focus during `--remote-check`.
- **SysInfo cIOS detection:** ensure `applyIsfsPermissionPatch()` runs before `scanCios()` in `buildSysInfo()` so d2x
  cIOS slots 248–251 report `d2x` metadata reliably.

## [0.2.1] - 2026-12-08

### Fixed

- WAD parser (`wad.cpp`): treat any ticket `common_key_index` (`0x1F1`) other than `1` (Korean) as standard Common Key
  `0`, matching real Wii IOS ES behavior so fakesigned VC injects/randomizer WADs (which brute-force `0x1F1`) inspect
  and install cleanly.
- SysNAND WAD installer (`wad_sysnand.cpp`): skip PPC-side `ES_Decrypt` pre-verification when stock IOS 58 restricts
  `ES_Decrypt(ES_KEY_COMMON)`, letting IOS itself decrypt and verify content SHA-1 hashes during `ES_AddContent*`.

## [0.2.0] - 2026-12-08

### Added

- **WAD Manager (EmuNAND & SysNAND):** in-app WAD Manager scene (Settings → WAD Manager, parental-PIN gated) supporting
  channel/DLC installation and uninstallation on both EmuNAND (`shared1/content.map`, `title.tmd`, `.tik`, `uid.sys`)
  and SysNAND (`ES_AddTicket`/`ES_AddTitle*` with AHBPROT ES Trucha patch and pre-install SHA-1 verification).
- **Brick Protection:** hard-blocks System Menu, boot2, BC/MIOS, standard IOS (< 200), stub IOS, active IOS, system and
  hidden channels, and enforces a 2 MiB SysNAND free-space safety margin. Non-stub cIOS slots (200–255) on SysNAND
  require explicit extra confirmation (`FORCE_CIOS` / confirmation dialog).
- **Full ISFS NAND Backup:** EmuNAND-compatible recursive backup of `nand:/` to `sd:/nand-backups/<timestamp>/` (or a
  custom SD/USB folder) via WAD Manager (`2`) or remote control (`NAND_BACKUP`).
- **Remote WAD & NAND Control:** new Settings toggle (`[network] remote = off|on`, port 4300), streaming `WAD_PUT`
  uploads up to 64 MiB with CRC-32 verification, `WAD_FILES`, `WAD_INSPECT`, `WAD_TITLES`, `WAD_INSTALL`,
  `WAD_UNINSTALL`, `WAD_STATUS`, and `NAND_BACKUP` commands in `tools/wii_remote.py`.

## [0.1.3] - 2026-12-08

### Fixed

- Return stub (`stub.c`): only run USBv5 host shutdown (`/dev/usb/ven`, `/dev/usb/hid`) when IOS 58 is active
  (emulators), skipping it under d2x cIOS when returning from Wii games, and bound descriptor cleanup to 250 ms with
  early exit on timeout so returning via HOME → Wii Menu no longer hangs on a black screen.

## [0.1.2] - 2026-12-08

### Changed

- Added extra screen-edge breathing room around the top console filter pills, top cover row, bottom HOME/Settings
  orbs, and settings/options headers so buttons sit cleanly free of borders and TV overscan.

### Fixed

- Return stub (`stub.c`): drain pending IPC replies on entry and run USB host shutdown and descriptor cleanup
  best-effort (`ipc_try`) so d2x cIOS timeouts do not abort returning from Wii games.

## [0.1.1] - 2026-12-08

### Changed

- Redesigned buttons, circular HOME/Settings orbs, top/bottom bars, dialogs, and panels in a glossy Wii System Menu
  style with subtle vertical gradients, glass highlights, soft drop shadows, cyan focus halos, subtle horizontal
  background pinstripes, and crisp icons on all HOME menu tiles.

### Fixed

- Game booter: flush D-cache and invalidate I-cache after `PatchFix480p` and post-apploader patches (`patch_sdcard`,
  `patch_kirby`, `patch_re4`, `Patch_MKWii_vulnerability`, Wiimmfi), fixing black-screen hangs when launching Wii games
  with the 480p fix enabled.
- Game boot: deinitialize the network stack before `IOS_ReloadIOS` and 32-byte align the copied `FragList` for d2x DMA.
- Return from Wii games: pass 1 input vector to d2x `/dev/es` `ioctlv 0xA0` (`mode = 0`) when disabling BlockIOSReload,
  and use `/dev/stm/immediate` hot reset as the return-stub failure fallback on real Wii hardware instead of hanging.

## [0.1.0] - 2026-11-30

First stable version. See [docs/STATUS.md](docs/STATUS.md) for the completed milestones.

### Added

- Development releases: every merge into `main` publishes a pre-release `dev-X.Y.N` with the Wii ZIP for the SD card,
  the DOL for wiiload, `update.ini` for the launcher's self-update and `SHA256SUMS`. The number follows the project
  version (`X.Y.Z` in `CMakeLists.txt`), so the merge that sets 0.1.0 is `dev-0.1.0` and the next one `dev-0.1.1`.
  The self-update offers the stable releases (`vX.Y.Z`), not these pre-releases.

### Changed

- `tools/build_channel.py` needs the channel's banner U8 archive (`--banner`, with `meta/icon.bin`, `meta/banner.bin`
  and `meta/sound.bin`). `00000000.app` is now the IMET header with the real file sizes followed by that archive; a
  bare header is never staged.

### Fixed

- The FTP and wiiload servers stop before a game, the Wii Menu or the power-off takes over the console.
- wiiload: a DOL is checked against the launch limit before anything is shut down, so a DOL that is too large no
  longer leaves the launcher half torn down. ZIP installs wait until the background workers have stopped.
- wiiload: a sender that stalls no longer runs into a fixed 30-second limit while it is still sending; the timeout
  restarts with every received block. While a payload waits for confirmation, further transfers are turned away
  instead of being buffered, and the received bytes are freed once they are decoded.
- Installing a ZIP over wiiload keeps the files of an existing app that the archive does not contain (settings, saves),
  and a folder left behind by an interrupted install is merged back on the next one.
- FTP uploads go to a temporary file first and replace the target only once the transfer is complete; a broken,
  stalled or cancelled upload leaves the old file untouched. `REST` offsets beyond 2 GiB are rejected instead of
  wrapping around.
- The Wi-Fi reconnect for a "limited" connection waits while an FTP, wiiload or remote session is active, so it no
  longer cuts those connections.
- The remote control was handled twice per frame.
- Error messages of the save manager and the crash screen are shown in the selected language.

### Security

- wiiload respects the parental lock: with the lock on, a received program only runs after the PIN is entered.
- FTP: failed logins count across connections, so the lockout can no longer be avoided by reconnecting. The login PIN
  comes from the random source instead of the uptime, and the passive data connection only accepts the client that
  opened the session. Opening the FTP transfer is PIN-protected when the parental lock is on.

### Removed

- An old handoff document that contained a local network address.

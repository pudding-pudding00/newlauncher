# Changelog

All notable changes are documented here. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/).

## [Unreleased]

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

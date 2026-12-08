# M35: WAD Manager & Remote WAD Control Implementation Plan

Spec: [2026-12-08-m35-wad-manager-design.md](../specs/2026-12-08-m35-wad-manager-design.md)

## Tasks

1. **Core SHA-1 & TMD hash parsing (`src/core/sha1.{hpp,cpp}`, `src/core/wii_title.{hpp,cpp}`)**
   - Add RFC 3174 streaming `Sha1` in `src/core/`.
   - Extend `TmdContent` with `sha1` (20 bytes) and `TmdInfo` with `requiredIos`.
   - Unit tests: `tests/host/core/sha1_test.cpp`, updated `tests/host/core/wii_title_test.cpp`.

2. **Core WAD parser, verifier & safety policy (`src/core/wad.{hpp,cpp}`, `src/core/wad_safety.{hpp,cpp}`)**
   - Implement WAD header/layout/ticket/TMD parser, `inspectWad`, and streaming `verifyWadContents` using `Aes128` + `Sha1` + injected `TitleKeyDecrypt`.
   - Implement `evaluateWadInstall` and `evaluateWadUninstall` enforcing the locked brick-protection rules (Channels/DLC allowed, cIOS 200–255 `WarnCios` on SysNAND, System Menu/IOS<200/stub/boot2/BC/MIOS/System+Hidden channels hard-blocked).
   - Unit tests: `tests/host/core/wad_test.cpp`, `tests/host/core/wad_safety_test.cpp`.

3. **Core EmuNAND WAD installer & scanner (`src/core/wad_emunand.{hpp,cpp}`)**
   - Implement `scanWadFiles`, `installWadToEmuNand` (normal contents, `shared1/content.map`, `title.tmd`, `.tik`, `data/`, `uid.sys`, atomic staging + cleanup on error), and `uninstallTitleFromEmuNand`.
   - Unit tests: `tests/host/core/wad_emunand_test.cpp`.

4. **Platform IOS ES patch, SysNAND installer & `WadWorker` (`src/platform/ios_patch.*`, `src/platform/wad_sysnand.*`, `src/platform/wad_worker.*`)**
   - Add `applyEsTruchaPatch()` in `ios_patch.cpp`.
   - Implement `sysNandFreeBytes()`, `installWadToSysNand()` (pre-verifies SHA-1 before ES calls, streams aligned 32 KiB chunks to `ES_AddContentData`, cancels cleanly on error), and `uninstallTitleFromSysNand()`.
   - Implement `WadWorker` LWP thread with progress reporting and completion polling.

5. **Remote protocol, streaming `WAD_PUT`, Config & `tools/wii_remote.py`**
   - Extend `core/remote_proto.{hpp,cpp}` with `WAD_FILES`, `WAD_INSPECT`, `WAD_TITLES`, `WAD_PUT`, `WAD_INSTALL`, `WAD_UNINSTALL`, `WAD_STATUS`, and `remoteWadPutAllowed`.
   - Extend `platform/remote_server.{hpp,cpp}` to stream `WAD_PUT` directly to disk (up to 64 MiB, 32 KiB buffer, streaming CRC-32, atomic rename).
   - Add `[network] remote` in `core/config.{hpp,cpp}` and `SettingRow::Remote` + `SettingRow::WadManager` in `core/settings_model.{hpp,cpp}`.
   - Extend `tools/wii_remote.py` with `wad-*` subcommands + unit tests in `tools/tests/test_wii_remote.py`.

6. **WAD Manager UI (`src/ui/wad_scene.{hpp,cpp}`, `src/ui/strings.*`, `src/app/main.cpp`)**
   - Add DE/EN UI strings and `AppCommand` entries.
   - Implement `WadScene` (target toggle EmuNAND/SysNAND, mode toggle Install/Installed, list with safety badges, progress bar, B/A navigation).
   - Wire `WadScene`, `WadWorker`, confirmation dialogs (BootMii + cIOS warning), parental lock, live Remote toggle, and Remote `WAD_*` command handlers in `src/app/main.cpp`.
   - Unit tests: `tests/host/ui/wad_scene_test.cpp` + updated `settings_scene_test.cpp` / `config_test.cpp`.

7. **Verification, Dolphin Smoke & Hardware Acceptance**
   - Run all host tests (`ctest --preset host`) and Python tests (`python -m unittest discover -s tools/tests`).
   - Build Wii DOL with TLS (`python tools/build_wii.py`) and without TLS (`python tools/build_wii.py --no-tls`) with 0 warnings; run `python tools/check_licenses.py build/wii`.
   - Run Dolphin smoke test verifying `NL_WAD_INSTALL` on EmuNAND.
   - Add `docs/acceptance/m35-wii.md` and update `docs/STATUS.md`.

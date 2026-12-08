# M35: WAD Manager (EmuNAND & SysNAND) & Remote WAD Control Design

Status: Spec (2026-12-08)

## 1. Purpose & Goals

Extend **newlauncher** with a safe, verifiable **WAD Manager** supporting both **EmuNAND** and **SysNAND** targets, accessible both through an **in-app UI scene** and over the **TCP Remote Server** (port `4300`, `tools/wii_remote.py`).

### Scope Decisions (Locked)

- **Targets:** Both **EmuNAND** (SD/USB FAT folder configured in `[emunand] path`) and **SysNAND** (real Wii/vWii NAND via IOS `ES_*`).
- **SysNAND Safety Policy:**
  - Allowed (standard): Downloaded Channels (`00010001`), Game Channels (`00010004`), DLC / Add-on Content (`00010005`).
  - Allowed with explicit extra warning & confirmation: non-stub **cIOS slots 200–255** (`00000001-000000C8`..`000000FF`, excluding the currently running IOS and stub versions `>= 0xFF00`).
  - **Hard-blocked (never install or uninstall):** boot2 (`00000001-00000001`), System Menu (`00000001-00000002`), standard IOS `< 200` (`00000001-00000003`..`000000C7`), BC/MIOS (`00000001-00000100`/`0101`), stub IOS (`version >= 0xFF00`), System Channels (`00010002`), Hidden Channels (`00010008`), non-installable WAD types (`Bk`/`ib`), and uninstalling the currently running IOS or `UNLA` (newlauncher itself).
- **No Common Key in Source Code:** All title-key decryption uses IOS `ES_Decrypt` on hardware and an injected callback in host unit tests (`AGENTS.md` Hard Rule).
- **Remote Control:**
  - TCP Remote Server (port `4300`) extended with streaming WAD upload (`WAD_PUT`) and WAD management commands (`WAD_FILES`, `WAD_INSPECT`, `WAD_TITLES`, `WAD_INSTALL`, `WAD_UNINSTALL`, `WAD_STATUS`).
  - Configurable in Settings (`[network] remote = off|on`, default `off`; still enabled by `--remote` CLI flag or `[debug] remote = 1`).
  - No Web-UI in M35.
- **Parental Controls:** Opening WAD Manager or toggling Remote Control requires the parental PIN when parental lock is enabled.

## 2. Core Layer (`src/core/`, zero `<ogc/...>`, 100% host-testable)

### 2.1 SHA-1 (`src/core/sha1.{hpp,cpp}`)
- Streaming RFC 3174 SHA-1 (`Sha1::update`, `Sha1::final`, one-shot `sha1(...)`) producing `std::array<u8, 20>`.
- Needed to verify every decrypted WAD content against its 20-byte TMD SHA-1 hash before committing to EmuNAND or installing to SysNAND.

### 2.2 WAD Parser & Streaming Reader (`src/core/wad.{hpp,cpp}`)
- `WadHeader` & `WadLayout`: validates `headerSize == 0x20`, `type == 0x49730000` (`"Is\0\0"`), 64-byte section alignment, overflow-safe section bounds against total file size.
- `WadTicketInfo`: extracts `titleId` (`0x1DC`), `encryptedTitleKey` (`0x1BF`, 16 bytes), `commonKeyIndex` (`0x1F1`: `0` Common, `1` Korean; rejects unsupported indices).
- `TmdContent` extended with `std::array<u8, 20> sha1{}` (at record offset `+0x10`) and `TmdInfo` extended with `u64 requiredIos` (`0x184`).
- `inspectWad(FileSystem&, path, BannerLang)`: reads header, ticket, TMD (verifying `ticket.titleId == tmd.titleId`, `contents.size() > 0`, content data fits within `dataSize`), computes total content bytes and aligned data offsets, returns `WadSummary`.
- `verifyWadContents(FileSystem&, path, layout, decryptTitleKey, progressCb)`: streams each content in 32 KiB chunks, decrypts AES-128-CBC (IV = `[index_hi, index_lo, 0..0]`), checks SHA-1 over exact `content.size` bytes, and (for `00010001` channels) extracts optional IMET channel display name from Content 0.

### 2.3 Safety Policy (`src/core/wad_safety.{hpp,cpp}`)
- `enum class WadTarget : u8 { EmuNand, SysNand };`
- `enum class WadSafetyVerdict : u8 { Allow, WarnCios, Block };`
- `enum class WadBlockReason : u8 { None, UnsupportedType, SystemMenu, Boot2, BcOrMios, StandardIos, StubIos, ActiveIos, SystemChannel, HiddenChannel, SelfChannel, CiosOnEmuNand, CorruptTmd, InsufficientSpace };`
- `struct WadSafetyContext { WadTarget target; u32 runningIos = 58; bool isVwii = false; u64 freeNandBytes = 0; bool checkFreeSpace = false; };`
- `evaluateWadInstall(const WadSummary&, const WadSafetyContext&) -> WadSafetyDecision`:
  - `Block` on any hard-blocked category, stub IOS (`version >= 0xFF00` or `totalContentBytes < 4096` for IOS), active IOS, `cIOS` on EmuNAND (`CiosOnEmuNand`), or insufficient SysNAND free space (`freeNandBytes < totalContentBytes + 2 MiB`).
  - `WarnCios` on SysNAND cIOS slots `200..255` (non-stub, non-active) — requires explicit extra confirmation (`confirmCios = true` in UI and `--force-cios` in remote CLI).
  - `Allow` on `00010001`, `00010004`, `00010005`.
- `evaluateWadUninstall(u64 titleId, const WadSafetyContext&) -> WadSafetyDecision`:
  - Same rules, plus `SelfChannel` (`UNLA`) blocked on SysNAND.

### 2.4 EmuNAND WAD Installer (`src/core/wad_emunand.{hpp,cpp}`)
- `installWadToEmuNand(FileSystem& fs, const EmuNandPath& emu, std::string_view wadPath, const TitleKeyDecrypt& decrypt, const WadSafetyContext& safety, WadProgressFn progress)`:
  1. Inspects WAD and runs `evaluateWadInstall` (target `EmuNand`).
  2. Decrypts Title Key via `decrypt`.
  3. Streams every content in 32 KiB chunks (AES-128-CBC decrypt + SHA-1 verify).
     - Normal contents (`(type & 0x8000) == 0`): written to `<emu>/title/<hi8>/<lo8>/content/<cid8>.app` (via temp file + atomic rename).
     - Shared contents (`(type & 0x8000) != 0`): deduplicated/appended in `<emu>/shared1/content.map` (28-byte records: 8-char hex ID + 20-byte SHA-1) and written to `<emu>/shared1/<shared8>.app`.
  4. Writes `<emu>/title/<hi8>/<lo8>/content/title.tmd`, `<emu>/ticket/<hi8>/<lo8>.tik`, and creates `<emu>/title/<hi8>/<lo8>/data`.
  5. If `<emu>/sys/uid.sys` exists, ensures an entry exists for `titleId` (12-byte big-endian record: `u64 titleId` + `u32 nextUid`).
  6. On any error/hash mismatch, removes staged temp/content files so EmuNAND is not left half-installed.
- `uninstallTitleFromEmuNand(FileSystem& fs, const EmuNandPath& emu, u64 titleId, bool removeSaves)`:
  - Validates `evaluateWadUninstall`, removes `<emu>/ticket/<hi8>/<lo8>.tik`, all files in `<emu>/title/<hi8>/<lo8>/content/`, and (when `removeSaves` is true) files in `<emu>/title/<hi8>/<lo8>/data/`.
- `scanWadFiles(FileSystem& fs, std::span<const std::string> roots)`:
  - Scans `<device>:/wad` (case-insensitive `wad`/`WAD` folder on mounted SD/USB devices) for `.wad` files, sorted alphabetically.

### 2.5 Extended Remote Protocol (`src/core/remote_proto.{hpp,cpp}`)
- Existing commands unchanged (`HELLO`, `LOG`, `SHOT`, `STATE`, `GAMES`, `KEY`, `LAUNCH`, `PUT`, `RESTART`, `EXIT`).
- New commands:
  - `WAD_FILES`: lists discovered `.wad` files (`path\tsize\n` per line).
  - `WAD_INSPECT <path>`: returns WAD metadata (`title_id`, `version`, `type`, `contents`, `bytes`, `name`, `sysnand_verdict`, `emunand_verdict`).
  - `WAD_TITLES <emunand|sysnand>`: lists installed manageable titles (`title_id\tname\n`).
  - `WAD_PUT <size> <crc32_hex> <dest_path>`: streaming upload up to **64 MiB** directly to disk in 32 KiB chunks (only allowed under `<device>:/wad/*.wad` or `<data>/wad/*.wad`, no traversal, verified by streaming CRC-32; atomic rename on completion).
  - `WAD_INSTALL <emunand|sysnand> <path> [FORCE_CIOS]`: starts async WAD install job on `WadWorker`; replies `OK 0 started` (or `ERR` if busy/invalid/blocked).
  - `WAD_UNINSTALL <emunand|sysnand> <title_id_hex> [FORCE_CIOS]`: starts async uninstall job on `WadWorker`.
  - `WAD_STATUS`: returns current `WadWorker` state (`state\tprogress\ttotal\tmessage\n` where state is `idle|running|ok|error`).

## 3. Platform Layer (`src/platform/`)

### 3.1 IOS ES Signature Patches (`src/platform/ios_patch.{hpp,cpp}`)
- Add `applyEsTruchaPatch()` alongside `applyIsfsPermissionPatch()`:
  - Uses `AHBPROT` (`ahbprotDisabled()`) + MEM2 protection unlock (`0x0D8B420A`) to patch the IOS ES hash/signature comparison check in memory (standard Thumb `strncmp` / `memcmp` hash-check pattern used by IOS58) so fakesigned WADs (Forwarders, VC injects) install cleanly under stock IOS 58 without needing a cIOS reload.
  - Under Dolphin returns `Emulated`; without AHBPROT returns `NoAhbprot` (if running under cIOS 249+, SysNAND ES calls still work natively).

### 3.2 SysNAND WAD Operations (`src/platform/wad_sysnand.{hpp,cpp}`)
- `sysNandFreeBytes()`: queries `ISFS_GetStats` (32-byte aligned) to return free NAND bytes.
- `installWadToSysNand(FileSystem& fs, std::string_view wadPath, const WadSafetyContext& safety, bool confirmCios, WadProgressFn progress)`:
  1. Inspects WAD and checks `evaluateWadInstall` (blocks if `Block`, or `WarnCios && !confirmCios`).
  2. Pre-verifies all WAD content SHA-1 hashes using `verifyWadContents` + `ES_Decrypt` **before** writing anything to SysNAND.
  3. Ensures ES Trucha patch is applied if `ahbprotDisabled()`.
  4. Reads certs, ticket, TMD into 32-byte aligned buffers; calls `ES_AddTicket`, `ES_AddTitleStart`.
  5. Streams each content's raw encrypted bytes (padded to 64 bytes as stored in the WAD) in 32 KiB aligned chunks via `ES_AddContentStart` / `ES_AddContentData` / `ES_AddContentFinish`.
  6. Calls `ES_AddTitleFinish()` (or `ES_AddTitleCancel()` on any failure).
- `uninstallTitleFromSysNand(u64 titleId, const WadSafetyContext& safety, bool confirmCios)`:
  - Validates `evaluateWadUninstall`, deletes content (`ES_DeleteTitleContent`), title (`ES_DeleteTitle`), and ticket views (`ES_GetNumTicketViews` / `ES_GetTicketViews` / `ES_DeleteTicket`).

### 3.3 Background WAD Worker (`src/platform/wad_worker.{hpp,cpp}`)
- Single LWP thread (64 KiB stack, priority below UI thread), one job at a time (modeled after `SaveWorker`).
- Supports `startInstall(...)`, `startUninstall(...)`, `status()` (mutex-protected progress snapshot), `poll()` (completion result), and `join()`.

### 3.4 Streaming `WAD_PUT` in `RemoteServer` (`src/platform/remote_server.{hpp,cpp}`)
- Because WADs can be 20–50 MiB (larger than Wii MEM1/MEM2 single-buffer safety margins), `WAD_PUT` streams directly to `<dest>.tmp` in 32 KiB chunks on the `RemoteServer` thread (only when allowed by `remoteWadPutAllowed`), computing CRC-32 on the fly, verifying size + CRC, and atomically renaming to `<dest>` (or deleting `.tmp` on mismatch/disconnect).
- Regular `PUT` stays unchanged (16 MiB in-memory limit for `boot.dol`/config files).

## 4. UI & Settings (`src/ui/`, `src/core/config.{hpp,cpp}`, `src/core/settings_model.{hpp,cpp}`)

### 4.1 Settings
- New `[network] remote = off|on` config option (`Config::remoteEnabled = false`, exposed as `SettingRow::Remote` in Settings, gated by parental lock when enabling).
  - Effective remote enabled = `hasRemoteFlag(argc, argv) || config.debugRemote || config.remoteEnabled`.
- New `SettingRow::WadManager` action row in Settings (gated by parental lock), opening `WadScene`.

### 4.2 WAD Manager Scene (`src/ui/wad_scene.{hpp,cpp}`)
- Fullscreen or overlay scene with **DE & EN** strings (`src/ui/strings.hpp`):
  - **Header:** Title ("WAD Manager"), Target selector (`EmuNAND` / `SysNAND`, toggled with `1` or Left/Right on target pill, showing EmuNAND status or SysNAND free MB), and Mode tabs (`Install (.wad)` / `Installed Titles`).
  - **List:** Scrollable list of `.wad` files from `sd:/wad` & `usb:/wad` (in Install mode) or installed channels/cIOS on the selected target (in Uninstall mode), showing filename/title, Title ID, size, and safety badge (`OK`, `cIOS`, `Blocked`).
  - **Action & Safety Confirmation:**
    - Pressing `A` inspects/selects the WAD and opens a confirmation `ChoiceDialog` showing Title ID, version, target (`EmuNAND` or `SysNAND`), and for SysNAND: explicit BootMii backup reminder (and extra cIOS warning for slots 200–255).
    - Blocked WADs show a clear localized reason dialog and cannot be installed/uninstalled.
  - **Progress Bar:** While `WadWorker` runs, shows live progress bar + current step/percentage; inputs are locked until completion.
  - **Post-install:** Automatically triggers library rescan when a channel is installed/uninstalled so newly installed channels appear in the library immediately.

## 5. PC CLI Tool (`tools/wii_remote.py`)
- New subcommands:
  - `wad-files` — list `.wad` files on Wii SD/USB
  - `wad-inspect <wii-path>` — inspect a `.wad` on the Wii
  - `wad-titles <emunand|sysnand>` — list manageable titles on target
  - `wad-upload <local.wad> [remote-path]` — stream `.wad` to `sd:/wad/<filename>` (with CRC-32 verification and progress output)
  - `wad-install <emunand|sysnand> <local-or-wii-path> [--force-cios]` — if argument is an existing local file, streams it to `sd:/wad/<name>` first, then runs `WAD_INSTALL` and polls `WAD_STATUS` until completion
  - `wad-uninstall <emunand|sysnand> <title-id-hex> [--force-cios]` — runs `WAD_UNINSTALL` and polls `WAD_STATUS` until completion
  - `wad-status` — query current WAD job status

## 6. Verification & Acceptance
- **Host Unit Tests (`tests/host/`):**
  - `sha1_test.cpp` (RFC 3174 vectors, streaming chunks)
  - `wad_test.cpp` (valid WAD builder fixture, parsing, bounds/alignment errors, ticket/TMD mismatch, AES-128-CBC content decryption + SHA-1 verification, corruption detection)
  - `wad_safety_test.cpp` (all title types, boot2, System Menu, standard IOS, stub IOS, active IOS, cIOS 200–255 warning, vWii, free-space check, EmuNAND vs SysNAND, uninstall rules)
  - `wad_emunand_test.cpp` (full EmuNAND install including normal contents, shared1 `content.map` deduplication & allocation, `uid.sys` append, rollback on bad SHA-1, uninstall)
  - `remote_proto_test.cpp` (all new `WAD_*` commands and `remoteWadPutAllowed` path jail)
  - `wad_scene_test.cpp` (scene navigation, target switching, tab switching, busy lock, DE/EN strings)
  - `config_test.cpp` / `settings_model_test.cpp` (`[network] remote`, `SettingRow::WadManager`, `SettingRow::Remote`)
- **Python Tool Tests (`tools/tests/`):**
  - `test_wii_remote.py` covering `wad-files`, `wad-inspect`, `wad-upload`, `wad-install`, `wad-uninstall`, `wad-status` against a local mock TCP server.
- **Wii Builds:** Both `python tools/build_wii.py` (TLS) and `python tools/build_wii.py --no-tls` with **0 warnings**, plus `python tools/check_licenses.py build/wii`.
- **Dolphin Smoke Test:** Synthetic WAD installed to EmuNAND via `[debug]` hook or `--remote` in Dolphin (`-u ../wii_tools/dolphin-user`), verifying `NL_WAD_INSTALL ok`.
- **Hardware Acceptance Checklist:** `docs/acceptance/m35-wii.md`.

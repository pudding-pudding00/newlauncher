# M36: UX Comfort, Banner Enhancements & Technical Polish

## 1. Scope

This milestone delivers two groups of improvements across `src/core/`, `src/ui/`, `src/app/`, `tools/`, and `docs/`:

### A. UX & Library Comfort
1. **In-UI Category Management & Hidden Games**
   - Create and delete custom categories directly in the launcher (using `KeyboardScene` for new category names).
   - Hide and unhide individual games via `<data>/hidden.ini` (plain key-per-line list, matching `favorites.ini`), with a Settings toggle `[library] show_hidden = 0|1` so hidden titles can be revealed and unhidden.
   - Hidden games are excluded from console grids, Favorites, Recent, and Search when `show_hidden = 0`. When `show_hidden = 1`, hidden games are shown with a subtle `[Hidden]` / `[Versteckt]` indicator in the tile/info bar and can be unhidden in `DetailsScene`.
2. **Random Game & PIN-Protected Game Deletion**
   - **Random Game:** A "Random" action in `JumpBar` picks a uniformly random game from the currently active (filtered) grid using a deterministic/seedable PRNG helper in `core/` (`pickRandomIndex`), focusing that game and closing the jump bar.
   - **PIN-Protected Game Deletion:** File-based games (Wii `.wbfs`/`.iso` including split `.wbf1`..`.wbf9` parts, GameCube `.iso`, and retro ROMs — never optical discs or SysNAND channels) can be deleted from `DetailsScene` behind the parental PIN (when parental lock is active) and an explicit confirmation dialog. After deletion, the library is rescanned/refreshed.
3. **View Modes / Tile Density**
   - New setting `[ui] view = compact|normal|large|list` (`GridDensity`: `Compact` = 8 columns, `Normal` = 6 columns, `Large` = 4 columns, `List` = 1-column horizontal list rows with cover thumbnail + title + info line).
   - Configurable in Settings → Appearance, persisted in `config.ini`, applied immediately to `MainScene` while preserving focused game.
4. **Banner Enhancements**
   - **Split `.wbf1` WBFS Banner Extraction:** `openWiiDiscFile()` in `src/core/wii_partition.cpp` discovers sibling `.wbf1`..`.wbf9` split parts and transparently maps file offsets across them instead of returning `ErrorCode::Unsupported`.
   - **BRLYT `wnd1` & `txt1` Support:**
     - `wnd1` (Window Pane) parses content vertex colors, material index, and UV set (matching `pic1` rendering semantics) so window backgrounds render as quads instead of being skipped.
     - `txt1` (Text Pane) parses UTF-16BE text string, font size, alignment, and top/bottom text colors into `LytPane::text`, and `BannerView` renders visible `txt1` panes using the built-in font renderer.

### B. Technical Quality & Documentation
5. **Fix Flaky Dolphin Smoke `--remote-check` & SysInfo cIOS Detection**
   - Suppress hardware/simulated IR pointer input during injected `REMOTE KEY` frames (`remoteKeyFrames > 0 || remoteKeyRelease > 0`) in `src/app/main.cpp` so Dolphin IR jitter cannot reset tile focus during remote key commands.
   - Ensure `applyIsfsPermissionPatch()` is invoked before `scanCios()` in `buildSysInfo()` so cIOS slots 248–251 read their `.app` metadata and report `d2x` instead of `other`.
6. **Modularize `src/app/main.cpp`**
   - Extract cohesive, self-contained helper modules under `src/app/` (e.g. `app_fs.hpp/.cpp` for data directory / legacy migration / INI I/O helpers, and `app_format.hpp/.cpp` for clock / device / UI text helpers) and wire them cleanly in `CMakeLists.txt` without changing runtime behavior.
7. **Documentation & Release Readiness**
   - Update `docs/user-guide.md` from legacy `newlauncher/` paths to `rivo/` and document the new features/settings.
   - Update `docs/STATUS.md` with the current version (`v0.10.1` / M36) and updated technical notes.
   - Update `CHANGELOG.md` with all new user-facing changes.

## 2. Persistence & Config Format

- `config.ini`:
  - `[ui] view = compact|normal|large|list` (default: `normal`)
  - `[library] show_hidden = 0|1` (default: `0`)
- `<data>/hidden.ini`:
  - One game key per line (trimmed, empty lines and `;`/`#` comments ignored), matching `favorites.ini`.
- `<data>/categories.ini`:
  - Existing format preserved; `Categories::create(name)` appends `[<name>]` if absent, `Categories::remove(name)` removes the section.

## 3. Verification

- Host unit tests (`cmake --preset host && cmake --build --preset host && ctest --preset host`) covering:
  - `HiddenGames` load/save/toggle/filter
  - `Categories::create` & `Categories::remove`
  - `GridDensity` config parse/serialize, `gridMetrics` for all 4 modes, `MainScene` list/density rendering & hidden filtering
  - `pickRandomIndex` & `JumpBar` random action
  - Split `.wbf1` WBFS reading in `wii_partition`
  - BRLYT `wnd1` and `txt1` parsing and quad/text generation in `brlyt` & `banner_scene`
  - Game file deletion helper (including split `.wbf1`..`.wbf9` parts, refusing discs/channels)
- Python tool tests (`python3 -m unittest discover -s tools/tests`).
- CI Wii builds (both TLS and `--no-tls`) with 0 warnings.
- Hardware acceptance checklist: `docs/acceptance/m36-wii.md`.

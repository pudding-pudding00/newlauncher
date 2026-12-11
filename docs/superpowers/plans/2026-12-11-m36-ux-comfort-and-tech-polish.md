# M36 Implementation Plan

1. **Core: Hidden Games & Category Create/Remove**
   - Add `src/core/hidden_games.hpp/.cpp` (`HiddenGames` class) with host tests.
   - Extend `src/core/categories.hpp/.cpp` with `create()` and `remove()` + host tests.
   - Add `Config::showHidden` (`[library] show_hidden`) and `Config::gridDensity` (`[ui] view`) in `src/core/config.hpp/.cpp` and `SettingRow::ShowHidden` / `SettingRow::GridView` in `src/core/settings_model.hpp/.cpp` + host tests.
2. **Core: Random Picker & Game File Deletion**
   - Add `src/core/game_manage.hpp/.cpp` with `pickRandomIndex()`, `canDeleteGame()`, and `deleteGameFiles()` (handling `.wbfs` + `.wbf1`..`.wbf9`, `.iso`, ROMs; refusing discs/channels) + host tests.
3. **Core: Split `.wbf1` WBFS & BRLYT `wnd1`/`txt1`**
   - Update `src/core/wii_partition.cpp` to support multi-part `.wbfs` + `.wbf1`..`.wbf9` reading + host tests.
   - Update `src/core/brlyt.hpp/.cpp`, `src/core/banner_scene.hpp/.cpp`, and `src/ui/banner_view.cpp` for `wnd1` and `txt1` + host tests.
4. **UI: Density/List View, Hidden Games, Category Creation, Random Game, Delete Game**
   - Update `src/ui/strings.hpp` (DE + EN strings).
   - Update `src/ui/layout.hpp/.cpp` (`gridMetrics` for `GridDensity` including `List` mode).
   - Update `src/ui/jump_bar.hpp/.cpp` (Random button).
   - Update `src/ui/main_scene.hpp/.cpp` (hidden filtering, density/list rendering, random pick).
   - Update `src/ui/details_scene.hpp/.cpp` (hide/unhide toggle, create category action, delete game action).
   - Update `src/ui/settings_scene.cpp` (ShowHidden, GridView rows).
   - Add host UI tests for all new UI behaviors.
5. **App & Platform Fixes + Modularization**
   - Extract `src/app/app_fs.hpp/.cpp` from `src/app/main.cpp` (DataDir, readText/writeText, legacy dir migration, split-file helpers) and wire into `CMakeLists.txt`.
   - Fix IR pointer suppression during `REMOTE KEY` in `src/app/main.cpp`.
   - Ensure `ensureIosPatch()` runs before `scanCios()` in `buildSysInfo()` in `src/app/main.cpp`.
   - Wire all new UI requests (hide/unhide, create category, random game, delete game with PIN + confirmation, view density, show hidden) in `src/app/main.cpp`.
6. **Docs, Acceptance Checklist & Verification**
   - Update `docs/user-guide.md`, `docs/STATUS.md`, `CHANGELOG.md`.
   - Add `docs/acceptance/m36-wii.md`.
   - Run host tests, Python tests, push branch, open PR, watch CI (`gh run watch`), fix any Wii build warnings/errors, and merge once green.

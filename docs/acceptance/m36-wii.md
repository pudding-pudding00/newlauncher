# M36 Hardware Acceptance Checklist (Real Wii)

Prerequisites: Rivo deployed to `sd:/apps/rivo/` (ask user before copying to SD card), library with Wii/GC/retro games.

## 1. View Density & List View
- [ ] **V1:** Settings → Appearance → View Mode cycles `Compact` (8 cols) → `Normal` (6 cols) → `Large` (4 cols) → `List` (1-col horizontal rows) and applies immediately while keeping the focused game.
- [ ] **V2:** Restarting Rivo preserves `[ui] view` from `config.ini`.

## 2. Hidden Games & In-UI Category Creation
- [ ] **H1:** Open a game's Details → press Down → `Hide` → game disappears from grid and `<data>/hidden.ini` is written.
- [ ] **H2:** Settings → Library → `Show Hidden Games = On` → hidden game reappears with `Hidden` badge; open Details → `Unhide` restores it.
- [ ] **C1:** In Details → Categories row → cycle to `+ New Category` → enter a name on the on-screen keyboard → category is created in `<data>/categories.ini`, game is assigned, and category appears in JumpBar filter.

## 3. Random Game & PIN-Protected Game Delete
- [ ] **R1:** Press `2` (or GC `X`) to open JumpBar → press `+` (or GC `R`, or click `+ Random`) → focuses a random game from the active filtered view and displays its title toast.
- [ ] **D1:** On a disposable test ROM (with Parental Controls enabled), open Details → Down → Right → `Delete` → PIN prompt appears → confirmation dialog appears → confirming removes the file (and any `.wbf1` siblings) and refreshes the library.
- [ ] **D2:** Optical discs and SysNAND channels do **not** show the `Delete` button.

## 4. Banner Enhancements
- [ ] **B1:** A split `.wbfs` + `.wbf1` Wii game extracts and plays its `opening.bnr` banner in Details.
- [ ] **B2:** A channel banner containing `wnd1` / `txt1` panes renders window backgrounds and text cleanly.

## 5. SysInfo cIOS & Remote Key Stability
- [ ] **S1:** Open Settings → System Info directly after boot → d2x cIOS slots (e.g. 249) show `d2x` (base + version) instead of `other`.
- [ ] **S2:** `tools/wii_remote.py --host <wii-ip> key right` reliably moves tile focus even while the Wii Remote pointer is aimed at the screen.

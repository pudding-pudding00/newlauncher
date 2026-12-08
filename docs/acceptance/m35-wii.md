# M35 Hardware Acceptance Checklist (`[WII-HW]`)

## Preconditions
- **Create a fresh BootMii NAND backup before testing any SysNAND write!**
- Real Wii / vWii connected to LAN; SD card (FAT32) with at least one safe homebrew forwarder/channel `.wad` in `sd:/wad/`.
- Configured `[emunand] path` on SD or USB for EmuNAND checks.
- Launch newlauncher via HBC with `<ahb_access/>` (`AHBPROT` disabled).

## Checks

### In-App WAD Manager UI
- [ ] **Parental Gate:** With parental lock enabled, opening Settings → WAD Manager prompts for PIN first.
- [ ] **EmuNAND Install:** Select `Target: EmuNAND` → `Install (.wad)`, pick a valid channel `.wad`, confirm dialog; verify progress bar reaches 100%, `NL_WAD_INSTALL ok target=emunand` is logged, and the channel appears in the library immediately.
- [ ] **EmuNAND Uninstall:** Switch to `Installed Titles`, select the newly installed channel, confirm uninstall; verify `NL_WAD_UNINSTALL ok target=emunand` and the channel is removed.
- [ ] **Brick-Protection Block:** Attempt to select a System Menu / standard IOS (< 200) / stub IOS `.wad`; verify the `WAD Blocked (Brick Protection)` dialog appears and installation cannot proceed.
- [ ] **SysNAND Channel Install & Uninstall:** Switch to `Target: SysNAND` (red badge, shows free MB), verify BootMii warning in confirmation dialog, install a safe test channel WAD, verify `NL_WAD_ESPATCH applied|already` and `NL_WAD_INSTALL ok target=sysnand`, then uninstall it cleanly.
- [ ] **cIOS Warning (200–255):** Select a non-stub cIOS WAD (slots 200–255) on SysNAND; verify extra cIOS warning appears and default focus is `Cancel`.

### Remote WAD Control (`tools/wii_remote.py`)
- [ ] **Settings Toggle:** Enable Settings → `Remote Control (Port 4300)` without `--remote` flag; verify `NL_REMOTE start` and `python tools/wii_remote.py --host <wii-ip> hello` responds.
- [ ] **Remote List & Inspect:** Verify `wad-files`, `wad-inspect <path>`, and `wad-titles emunand` / `wad-titles sysnand` return expected metadata.
- [ ] **Streaming Upload & Remote EmuNAND Install:** Run `python tools/wii_remote.py --host <wii-ip> wad-install emunand <local.wad>` with a large WAD (> 16 MiB); verify streaming CRC-32 upload (`NL_REMOTE wad_put ... ok`) and successful EmuNAND install.
- [ ] **Remote cIOS Gate:** Verify `WAD_INSTALL sysnand <cios.wad>` is rejected without `--force-cios` (`ERR 0 cIOS slot requires FORCE_CIOS`).
- [ ] **NAND Backup (UI & Remote):** Press `2` in WAD Manager (or run `python tools/wii_remote.py --host <wii-ip> nand-backup`) and verify `NL_NAND_BACKUP ok` and `backup_manifest.txt`, `sys/cert.sys`, `ticket/`, and `title/` are created on SD.
- [ ] **Disable Remote:** Turn `Remote Control` back to `Off`; verify `NL_REMOTE stop` and port `4300` refuses new connections.

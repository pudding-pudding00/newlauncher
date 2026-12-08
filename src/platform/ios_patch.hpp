#pragma once
// ISFS-Rechte-Patch im Speicher des laufenden IOS (M26). Nur mit AHBPROT aus (<ahb_access/> in der meta.xml):
// danach darf der Launcher unter /title/<hi>/<lo>/data schreiben. Der Patch lebt bis zum nächsten IOS-Neuladen.

namespace nl::platform {

enum class IosPatchResult { Applied, Already, NotFound, NoAhbprot, Emulated };

// Dolphin -> Emulated (no patch needed); AHBPROT on -> NoAhbprot; pattern missing -> NotFound.
IosPatchResult applyIsfsPermissionPatch();

// Patches IOS ES signature hash-check and ticket version check in MEM2 (requires AHBPROT off)
// so fakesigned WADs install cleanly on SysNAND under stock IOS 58 (M35).
IosPatchResult applyEsTruchaPatch();

// Für den Marker NL_IOSPATCH: "applied", "already", "notfound", "noahbprot", "emulated".
const char* iosPatchName(IosPatchResult r);

// true für Applied, Already und Emulated: dann darf isfs_fs schreiben.
inline bool nandWritable(IosPatchResult r) {
    return r == IosPatchResult::Applied || r == IosPatchResult::Already || r == IosPatchResult::Emulated;
}

}  // namespace nl::platform

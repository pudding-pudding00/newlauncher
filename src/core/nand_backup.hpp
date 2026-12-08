#pragma once
// Full ISFS NAND filesystem backup (EmuNAND-compatible folder dump) (M35).
// Pure core logic, host-testable against MemFileSystem; read-only on nand:/.

#include <functional>
#include <string>
#include <string_view>

#include "core/fs.hpp"
#include "core/result.hpp"
#include "core/types.hpp"
#include "core/wad.hpp"
#include "core/wad_emunand.hpp"

namespace nl {

struct NandBackupStats {
    u32 dirsCreated = 0;
    u32 filesCopied = 0;
    u32 filesSkipped = 0;
    u64 bytesCopied = 0;
    std::string destDir;
};

// Validates a NAND backup destination path: must be on sd:/usb[2-9]: with a subfolder (no "..", no "\", never nand:).
bool isNandBackupDestAllowed(std::string_view dest);

// Recursively copies nand:/ (skipping /tmp) into `destDir` using streaming 32 KiB chunks.
// Unreadable/locked NAND files are skipped and counted in `filesSkipped` rather than aborting the whole backup.
// Writes `<destDir>/backup_manifest.txt` upon completion.
Result<NandBackupStats> backupNandToFolder(FileSystem& fs, std::string_view destDir,
                                           const WadSinkFactory& sinkFactory = {},
                                           const WadProgressFn& progress = {});

}  // namespace nl

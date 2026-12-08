#pragma once
// EmuNAND WAD installer, uninstaller, and .wad file scanner (M35). Platform-independent, host-testable.
// Handles normal contents, shared1/content.map deduplication/allocation, title.tmd, ticket, data dir, and uid.sys.

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/emunand.hpp"
#include "core/fs.hpp"
#include "core/result.hpp"
#include "core/types.hpp"
#include "core/wad.hpp"
#include "core/wad_safety.hpp"

namespace nl {

struct WadFileEntry {
    std::string path;  // e.g. "sd:/wad/game.wad"
    std::string name;  // basename "game.wad"
    u64 size = 0;
};

// Streaming output sink so Wii installs can write large contents in 32 KiB chunks without buffering whole .app files.
class WadFileSink {
public:
    virtual ~WadFileSink() = default;
    virtual Result<void> writeChunk(std::span<const u8> data) = 0;
    virtual Result<void> finish() = 0;
    virtual void abort() = 0;
};

using WadSinkFactory = std::function<Result<std::unique_ptr<WadFileSink>>(std::string_view finalPath)>;

// Default sink factory backed by FileSystem::writeAtomic (ideal for host tests and small files).
WadSinkFactory makeMemoryWadSinkFactory(FileSystem& fs);

// Scans `<root>/wad` (case-insensitive match for "wad" directory) across mounted roots for `.wad` files, sorted by path.
std::vector<WadFileEntry> scanWadFiles(FileSystem& fs, std::span<const std::string> deviceRoots);

// Installs a WAD to an EmuNAND folder on SD/USB. Validates safety policy, decrypts all contents with SHA-1 verification,
// writes normal + shared1 contents, title.tmd, ticket, data directory, and updates sys/uid.sys if present.
Result<WadSummary> installWadToEmuNand(FileSystem& fs, const EmuNandPath& emu, std::string_view wadPath,
                                       const TitleKeyDecrypt& decrypt, const WadSafetyContext& safety,
                                       const WadSinkFactory& sinkFactory = {}, BannerLang lang = BannerLang::English,
                                       const WadProgressFn& progress = {});

// Uninstalls a title from an EmuNAND folder after verifying safety rules.
Result<void> uninstallTitleFromEmuNand(FileSystem& fs, const EmuNandPath& emu, u64 titleId,
                                       const WadSafetyContext& safety, bool removeSaves = false);

// Lists manageable titles (channels, game channels, DLC) installed in an EmuNAND folder.
std::vector<EmuTitle> listEmuNandManageableTitles(FileSystem& fs, const EmuNandPath& emu, BannerLang lang);

}  // namespace nl

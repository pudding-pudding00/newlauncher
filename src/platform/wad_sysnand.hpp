#pragma once
// SysNAND WAD installer/uninstaller, ES title-key decryption, and streaming stdio EmuNAND sink (M35).

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "core/fs.hpp"
#include "core/result.hpp"
#include "core/types.hpp"
#include "core/wad.hpp"
#include "core/wad_emunand.hpp"
#include "core/wad_safety.hpp"

namespace nl::platform {

struct ManageableTitle {
    u64 titleId = 0;
    std::string name;
    WadTitleCategory category = WadTitleCategory::Unknown;
    u32 iosSlot = 0;
};

// Decrypts a Wii ticket's title key via IOS ES_Decrypt (Common / Korean key inside IOS; no key in source).
std::optional<AesBlock> esDecryptWadTitleKey(const WiiTicketKey& k);

// Streaming stdio sink for EmuNAND installs (writes to <path>.tmp in 32 KiB chunks, then atomically renames).
WadSinkFactory makeStdioWadSinkFactory();

// Queries free bytes on real SysNAND via ISFS_GetStats.
std::optional<u64> sysNandFreeBytes();

// Lists manageable SysNAND titles (channels, game channels, DLC, and non-stub cIOS slots 200-255).
std::vector<ManageableTitle> listSysNandManageableTitles(BannerLang lang);

// Pre-verifies SHA-1 of every WAD content, enforces safety policy, applies ES Trucha patch if needed,
// and installs the WAD onto real SysNAND via ES_AddTicket / ES_AddTitleStart / ES_AddContent*.
Result<WadSummary> installWadToSysNand(FileSystem& fs, std::string_view wadPath, const WadSafetyContext& safety,
                                       bool confirmCios, BannerLang lang = BannerLang::English,
                                       const WadProgressFn& progress = {});

// Enforces safety policy and removes a title + its ticket views from real SysNAND via ES_Delete*.
Result<void> uninstallTitleFromSysNand(u64 titleId, const WadSafetyContext& safety, bool confirmCios);

}  // namespace nl::platform

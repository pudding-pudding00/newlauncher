#pragma once
// Brick-protection policy for WAD installation and uninstallation on EmuNAND and SysNAND (M35).
// Pure core logic, 100% host-testable.

#include "core/types.hpp"
#include "core/wad.hpp"

namespace nl {

inline constexpr u64 kSysNandSafetyMarginBytes = 2ull * 1024u * 1024u;  // never fill SysNAND below 2 MiB free

enum class WadTarget : u8 { EmuNand, SysNand };

enum class WadTitleCategory : u8 {
    Unknown,
    DownloadedChannel,  // 00010001 (WiiWare, VC, Forwarders, Homebrew Channels)
    SystemChannel,      // 00010002 (Mii, Photo, Shop, Weather, News)
    GameChannel,        // 00010004 (e.g. Mario Kart Channel)
    Dlc,                // 00010005 (Add-on content)
    HiddenChannel,      // 00010008 (EULA, Region Select)
    Boot2,              // 00000001-00000001
    SystemMenu,         // 00000001-00000002
    StandardIos,        // 00000001-00000003..000000C7 (IOS 3..199)
    CustomIos,          // 00000001-000000C8..000000FF (cIOS 200..255)
    BcOrMios,           // 00000001-00000100 / 00000101
};

enum class WadSafetyVerdict : u8 { Allow, WarnCios, Block };

enum class WadBlockReason : u8 {
    None,
    UnsupportedType,
    Boot2,
    SystemMenu,
    BcOrMios,
    StandardIos,
    StubIos,
    ActiveIos,
    SystemChannel,
    HiddenChannel,
    SelfChannel,
    CiosOnEmuNand,
    CorruptTmd,
    InsufficientSpace,
};

struct WadSafetyContext {
    WadTarget target = WadTarget::EmuNand;
    u32 runningIos = 58;
    bool isVwii = false;
    u64 freeNandBytes = 0;
    bool checkFreeSpace = false;
};

struct WadSafetyDecision {
    WadSafetyVerdict verdict = WadSafetyVerdict::Block;
    WadBlockReason reason = WadBlockReason::UnsupportedType;
    WadTitleCategory category = WadTitleCategory::Unknown;
    u32 iosSlot = 0;  // non-zero for StandardIos / CustomIos
};

WadTitleCategory classifyTitleId(u64 titleId, u32* iosSlotOut = nullptr);
bool isManageableTitleId(u64 titleId, WadTarget target);

WadSafetyDecision evaluateWadInstall(const WadSummary& wad, const WadSafetyContext& ctx);
WadSafetyDecision evaluateWadUninstall(u64 titleId, const WadSafetyContext& ctx);

// Stable ASCII identifiers for logs and remote protocol responses.
const char* wadTargetName(WadTarget t);
const char* wadVerdictName(WadSafetyVerdict v);
const char* wadBlockReasonName(WadBlockReason r);
const char* wadCategoryName(WadTitleCategory c);

}  // namespace nl

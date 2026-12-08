#include "core/wad_safety.hpp"

#include "core/wii_title.hpp"

namespace nl {

namespace {

constexpr u32 kSystemTitleHigh = 0x00000001u;
constexpr u32 kSystemChannelHigh = 0x00010002u;
constexpr u32 kGameChannelHigh = 0x00010004u;
constexpr u32 kDlcHigh = 0x00010005u;
constexpr u32 kHiddenChannelHigh = 0x00010008u;

constexpr u32 kBoot2Low = 0x00000001u;
constexpr u32 kSystemMenuLow = 0x00000002u;
constexpr u32 kBcLow = 0x00000100u;
constexpr u32 kMiosLow = 0x00000101u;

constexpr u16 kStubIosMinVersion = 0xFF00u;
constexpr u64 kMinNonStubIosBytes = 4096ull;

WadSafetyDecision block(WadBlockReason reason, WadTitleCategory cat, u32 slot = 0) {
    return WadSafetyDecision{WadSafetyVerdict::Block, reason, cat, slot};
}

}  // namespace

WadTitleCategory classifyTitleId(u64 titleId, u32* iosSlotOut) {
    if (iosSlotOut != nullptr) *iosSlotOut = 0;
    const u32 hi = static_cast<u32>(titleId >> 32);
    const u32 lo = static_cast<u32>(titleId & 0xFFFFFFFFu);

    if (hi == kChannelTitleType) return WadTitleCategory::DownloadedChannel;
    if (hi == kSystemChannelHigh) return WadTitleCategory::SystemChannel;
    if (hi == kGameChannelHigh) return WadTitleCategory::GameChannel;
    if (hi == kDlcHigh) return WadTitleCategory::Dlc;
    if (hi == kHiddenChannelHigh) return WadTitleCategory::HiddenChannel;
    if (hi == kSystemTitleHigh) {
        if (lo == kBoot2Low) return WadTitleCategory::Boot2;
        if (lo == kSystemMenuLow) return WadTitleCategory::SystemMenu;
        if (lo == kBcLow || lo == kMiosLow) return WadTitleCategory::BcOrMios;
        if (lo >= 3u && lo <= 199u) {
            if (iosSlotOut != nullptr) *iosSlotOut = lo;
            return WadTitleCategory::StandardIos;
        }
        if (lo >= 200u && lo <= 255u) {
            if (iosSlotOut != nullptr) *iosSlotOut = lo;
            return WadTitleCategory::CustomIos;
        }
    }
    return WadTitleCategory::Unknown;
}

bool isManageableTitleId(u64 titleId, WadTarget target) {
    const WadTitleCategory cat = classifyTitleId(titleId);
    if (cat == WadTitleCategory::DownloadedChannel || cat == WadTitleCategory::GameChannel ||
        cat == WadTitleCategory::Dlc) {
        return !isSelfChannelTitle(titleId);
    }
    if (target == WadTarget::SysNand && cat == WadTitleCategory::CustomIos) return true;
    return false;
}

WadSafetyDecision evaluateWadInstall(const WadSummary& wad, const WadSafetyContext& ctx) {
    if (wad.contents.empty() || wad.totalContentBytes == 0)
        return block(WadBlockReason::CorruptTmd, WadTitleCategory::Unknown);

    u32 iosSlot = 0;
    const WadTitleCategory cat = classifyTitleId(wad.tmd.titleId, &iosSlot);

    switch (cat) {
        case WadTitleCategory::Boot2:
            return block(WadBlockReason::Boot2, cat);
        case WadTitleCategory::SystemMenu:
            return block(WadBlockReason::SystemMenu, cat);
        case WadTitleCategory::BcOrMios:
            return block(WadBlockReason::BcOrMios, cat);
        case WadTitleCategory::StandardIos:
            return block(WadBlockReason::StandardIos, cat, iosSlot);
        case WadTitleCategory::SystemChannel:
            return block(WadBlockReason::SystemChannel, cat);
        case WadTitleCategory::HiddenChannel:
            return block(WadBlockReason::HiddenChannel, cat);
        case WadTitleCategory::Unknown:
            return block(WadBlockReason::UnsupportedType, cat);
        case WadTitleCategory::CustomIos: {
            if (ctx.target == WadTarget::EmuNand) return block(WadBlockReason::CiosOnEmuNand, cat, iosSlot);
            if (iosSlot == ctx.runningIos) return block(WadBlockReason::ActiveIos, cat, iosSlot);
            if (wad.tmd.titleVersion >= kStubIosMinVersion || wad.totalContentBytes < kMinNonStubIosBytes)
                return block(WadBlockReason::StubIos, cat, iosSlot);
            if (ctx.checkFreeSpace &&
                (ctx.freeNandBytes < kSysNandSafetyMarginBytes ||
                 wad.totalContentBytes > ctx.freeNandBytes - kSysNandSafetyMarginBytes)) {
                return block(WadBlockReason::InsufficientSpace, cat, iosSlot);
            }
            return WadSafetyDecision{WadSafetyVerdict::WarnCios, WadBlockReason::None, cat, iosSlot};
        }
        case WadTitleCategory::DownloadedChannel:
        case WadTitleCategory::GameChannel:
        case WadTitleCategory::Dlc: {
            if (ctx.target == WadTarget::SysNand && ctx.checkFreeSpace &&
                (ctx.freeNandBytes < kSysNandSafetyMarginBytes ||
                 wad.totalContentBytes > ctx.freeNandBytes - kSysNandSafetyMarginBytes)) {
                return block(WadBlockReason::InsufficientSpace, cat);
            }
            return WadSafetyDecision{WadSafetyVerdict::Allow, WadBlockReason::None, cat, 0};
        }
    }
    return block(WadBlockReason::UnsupportedType, cat);
}

WadSafetyDecision evaluateWadUninstall(u64 titleId, const WadSafetyContext& ctx) {
    u32 iosSlot = 0;
    const WadTitleCategory cat = classifyTitleId(titleId, &iosSlot);

    if (isSelfChannelTitle(titleId) && ctx.target == WadTarget::SysNand)
        return block(WadBlockReason::SelfChannel, cat);

    switch (cat) {
        case WadTitleCategory::Boot2:
            return block(WadBlockReason::Boot2, cat);
        case WadTitleCategory::SystemMenu:
            return block(WadBlockReason::SystemMenu, cat);
        case WadTitleCategory::BcOrMios:
            return block(WadBlockReason::BcOrMios, cat);
        case WadTitleCategory::StandardIos:
            return block(WadBlockReason::StandardIos, cat, iosSlot);
        case WadTitleCategory::SystemChannel:
            return block(WadBlockReason::SystemChannel, cat);
        case WadTitleCategory::HiddenChannel:
            return block(WadBlockReason::HiddenChannel, cat);
        case WadTitleCategory::Unknown:
            return block(WadBlockReason::UnsupportedType, cat);
        case WadTitleCategory::CustomIos:
            if (ctx.target == WadTarget::EmuNand) return block(WadBlockReason::CiosOnEmuNand, cat, iosSlot);
            if (iosSlot == ctx.runningIos) return block(WadBlockReason::ActiveIos, cat, iosSlot);
            return WadSafetyDecision{WadSafetyVerdict::WarnCios, WadBlockReason::None, cat, iosSlot};
        case WadTitleCategory::DownloadedChannel:
        case WadTitleCategory::GameChannel:
        case WadTitleCategory::Dlc:
            return WadSafetyDecision{WadSafetyVerdict::Allow, WadBlockReason::None, cat, 0};
    }
    return block(WadBlockReason::UnsupportedType, cat);
}

const char* wadTargetName(WadTarget t) { return t == WadTarget::SysNand ? "sysnand" : "emunand"; }

const char* wadVerdictName(WadSafetyVerdict v) {
    switch (v) {
        case WadSafetyVerdict::Allow: return "allow";
        case WadSafetyVerdict::WarnCios: return "warn_cios";
        case WadSafetyVerdict::Block: return "block";
    }
    return "block";
}

const char* wadBlockReasonName(WadBlockReason r) {
    switch (r) {
        case WadBlockReason::None: return "none";
        case WadBlockReason::UnsupportedType: return "unsupported_type";
        case WadBlockReason::Boot2: return "boot2";
        case WadBlockReason::SystemMenu: return "system_menu";
        case WadBlockReason::BcOrMios: return "bc_or_mios";
        case WadBlockReason::StandardIos: return "standard_ios";
        case WadBlockReason::StubIos: return "stub_ios";
        case WadBlockReason::ActiveIos: return "active_ios";
        case WadBlockReason::SystemChannel: return "system_channel";
        case WadBlockReason::HiddenChannel: return "hidden_channel";
        case WadBlockReason::SelfChannel: return "self_channel";
        case WadBlockReason::CiosOnEmuNand: return "cios_on_emunand";
        case WadBlockReason::CorruptTmd: return "corrupt_tmd";
        case WadBlockReason::InsufficientSpace: return "insufficient_space";
    }
    return "unsupported_type";
}

const char* wadCategoryName(WadTitleCategory c) {
    switch (c) {
        case WadTitleCategory::DownloadedChannel: return "channel";
        case WadTitleCategory::SystemChannel: return "system_channel";
        case WadTitleCategory::GameChannel: return "game_channel";
        case WadTitleCategory::Dlc: return "dlc";
        case WadTitleCategory::HiddenChannel: return "hidden_channel";
        case WadTitleCategory::Boot2: return "boot2";
        case WadTitleCategory::SystemMenu: return "system_menu";
        case WadTitleCategory::StandardIos: return "ios";
        case WadTitleCategory::CustomIos: return "cios";
        case WadTitleCategory::BcOrMios: return "bc_mios";
        case WadTitleCategory::Unknown: return "unknown";
    }
    return "unknown";
}

}  // namespace nl

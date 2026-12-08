#include "core/wad_safety.hpp"

#include <doctest/doctest.h>

using namespace nl;

namespace {
WadSummary makeSummary(u64 titleId, u16 version = 1, u64 contentBytes = 64 * 1024) {
    WadSummary s;
    s.tmd.titleId = titleId;
    s.tmd.titleVersion = version;
    WadContentEntry e;
    e.tmd.id = 0;
    e.tmd.size = contentBytes;
    s.contents.push_back(e);
    s.totalContentBytes = contentBytes;
    return s;
}
}  // namespace

TEST_CASE("wad_safety: channels, game channels, and DLC allowed on both EmuNAND and SysNAND") {
    const WadSafetyContext emu{WadTarget::EmuNand, 58, false, 0, false};
    const WadSafetyContext sys{WadTarget::SysNand, 58, false, 50ull * 1024 * 1024, true};

    for (u64 tid : {0x0001000148414243ull, 0x00010004524D4350ull, 0x00010005735A4145ull}) {
        const auto w = makeSummary(tid);
        CHECK(evaluateWadInstall(w, emu).verdict == WadSafetyVerdict::Allow);
        CHECK(evaluateWadInstall(w, sys).verdict == WadSafetyVerdict::Allow);
        CHECK(evaluateWadUninstall(tid, emu).verdict == WadSafetyVerdict::Allow);
        CHECK(evaluateWadUninstall(tid, sys).verdict == WadSafetyVerdict::Allow);
    }
}

TEST_CASE("wad_safety: hard blocks System Menu, boot2, BC/MIOS, standard IOS, system/hidden channels") {
    const WadSafetyContext sys{WadTarget::SysNand, 58, false, 100ull * 1024 * 1024, true};

    CHECK(evaluateWadInstall(makeSummary(0x0000000100000001ull), sys).reason == WadBlockReason::Boot2);
    CHECK(evaluateWadInstall(makeSummary(0x0000000100000002ull), sys).reason == WadBlockReason::SystemMenu);
    CHECK(evaluateWadInstall(makeSummary(0x0000000100000100ull), sys).reason == WadBlockReason::BcOrMios);
    CHECK(evaluateWadInstall(makeSummary(0x0000000100000101ull), sys).reason == WadBlockReason::BcOrMios);
    CHECK(evaluateWadInstall(makeSummary(0x000000010000003Aull), sys).reason == WadBlockReason::StandardIos);  // IOS58
    CHECK(evaluateWadInstall(makeSummary(0x0000000100000050ull), sys).reason == WadBlockReason::StandardIos);  // IOS80
    CHECK(evaluateWadInstall(makeSummary(0x0001000248414341ull), sys).reason == WadBlockReason::SystemChannel);
    CHECK(evaluateWadInstall(makeSummary(0x0001000848414B45ull), sys).reason == WadBlockReason::HiddenChannel);
}

TEST_CASE("wad_safety: cIOS slots 200-255 warn on SysNAND, block stubs/active IOS/EmuNAND") {
    const WadSafetyContext sys{WadTarget::SysNand, 58, false, 50ull * 1024 * 1024, true};
    const WadSafetyContext emu{WadTarget::EmuNand, 58, false, 0, false};

    const auto cios249 = makeSummary(0x00000001000000F9ull, 65535 - 1000, 1800 * 1024);
    const auto d = evaluateWadInstall(cios249, sys);
    CHECK(d.verdict == WadSafetyVerdict::WarnCios);
    CHECK(d.iosSlot == 249);

    // Blocked on EmuNAND.
    CHECK(evaluateWadInstall(cios249, emu).reason == WadBlockReason::CiosOnEmuNand);

    // Blocked if it is the active running IOS.
    const WadSafetyContext running249{WadTarget::SysNand, 249, false, 50ull * 1024 * 1024, true};
    CHECK(evaluateWadInstall(cios249, running249).reason == WadBlockReason::ActiveIos);
    CHECK(evaluateWadUninstall(0x00000001000000F9ull, running249).reason == WadBlockReason::ActiveIos);

    // Stub IOS version >= 0xFF00 or tiny payload blocked.
    CHECK(evaluateWadInstall(makeSummary(0x00000001000000F9ull, 0xFF00, 100 * 1024), sys).reason ==
          WadBlockReason::StubIos);
    CHECK(evaluateWadInstall(makeSummary(0x00000001000000F9ull, 21010, 1024), sys).reason == WadBlockReason::StubIos);
}

TEST_CASE("wad_safety: free space margin and self-channel uninstall protection") {
    const WadSafetyContext tight{WadTarget::SysNand, 58, false, kSysNandSafetyMarginBytes + 500, true};
    CHECK(evaluateWadInstall(makeSummary(0x0001000148414243ull, 1, 1024), tight).reason ==
          WadBlockReason::InsufficientSpace);

    const WadSafetyContext sys{WadTarget::SysNand, 58, false, 50ull * 1024 * 1024, true};
    CHECK(evaluateWadUninstall(kSelfChannelTitleId, sys).reason == WadBlockReason::SelfChannel);
}

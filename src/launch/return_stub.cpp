#include "launch/return_stub.hpp"

#include "core/fat_chain.hpp"
#include "core/launch_args.hpp"
#include "platform/log.hpp"
#include "core/return_stub.hpp"
#include "launch/return_stub/stub_check.h"
#include "platform/storage.hpp"
#include "platform/wii_disc.hpp"
#include "return_stub_bin.h"

#include <gccore.h>
#include <sys/stat.h>

#include <cstring>
#include <string>
#include <vector>

namespace nl::launch {

namespace {

inline u8* at(u32 addr) { return reinterpret_cast<u8*>(addr); }

const char* errorName(ReturnStubError e) {
    switch (e) {
        case ReturnStubError::NoExtents: return "no_extents";
        case ReturnStubError::NotContiguous: return "not_contiguous";
        case ReturnStubError::SectorMismatch: return "sector_mismatch";
        case ReturnStubError::DolSize: return "dol_size";
        case ReturnStubError::ArgvTooLarge: return "argv";
        case ReturnStubError::TooManyExtents: return "too_many_extents";
    }
    return "?";
}

}  // namespace

bool installReturnStub(std::string_view selfDol, std::span<const std::string> extraArgs) {
    static_assert(NLRS_STUB_ADDR + NLRS_STUB_MAX == NLRS_PARAMS_ADDR);
    if (selfDol.substr(0, 4) != "sd:/") {
        log::line("NL_RETURN_STUB skip self=%.*s", static_cast<int>(selfDol.size()), selfDol.data());
        return false;
    }
    const platform::Device* sd = platform::deviceTable().byName("sd");
    if (sd == nullptr || !sd->mounted) {
        log::line("NL_RETURN_STUB skip no_sd");
        return false;
    }
    const std::string path(selfDol);
    struct stat st {};
    if (stat(path.c_str(), &st) != 0 || st.st_size <= 0) {
        log::line("NL_RETURN_STUB skip stat");
        return false;
    }
    platform::RawDevice dev(false);
    auto vol = findFatVolumeAt(dev, static_cast<u32>(sd->slot.lba));
    if (!vol.isOk()) {
        log::line("NL_RETURN_STUB skip fat=%u", static_cast<unsigned>(vol.error()));
        return false;
    }
    auto ext = fileExtents(dev, vol.value(), static_cast<u32>(st.st_ino), static_cast<u64>(st.st_size));
    if (!ext.isOk()) {
        log::line("NL_RETURN_STUB skip chain=%u", static_cast<unsigned>(ext.error()));
        return false;
    }
    std::vector<std::string> args{path};
    args.insert(args.end(), extraArgs.begin(), extraArgs.end());
    auto argv = packArgvBlock(args, kReturnArgvAddr);
    if (!argv.isOk()) {
        log::line("NL_RETURN_STUB skip argv");
        return false;
    }
    auto params = buildReturnParams(static_cast<u32>(st.st_size), ext.value(), argv.value());
    if (!params.isOk()) {
        log::line("NL_RETURN_STUB skip %s", errorName(params.error()));
        return false;
    }
    if (return_stub_bin_size > NLRS_STUB_MAX) {
        log::line("NL_RETURN_STUB skip stub_size");
        return false;
    }

    std::memset(at(NLRS_STUB_ADDR), 0, 0x1800);  // Stub, Parameterblock, Fortschrittscode
    std::memcpy(at(NLRS_STUB_ADDR), return_stub_bin, return_stub_bin_size);
    std::memcpy(at(NLRS_PARAMS_ADDR), params.value().data(), params.value().size());
    DCFlushRange(at(NLRS_STUB_ADDR), 0x1800);
    ICInvalidateRange(at(NLRS_STUB_ADDR), return_stub_bin_size);
    log::line("NL_RETURN_STUB installed extents=%u size=%u", static_cast<unsigned>(ext.value().size()),
              static_cast<unsigned>(st.st_size));
    return true;
}

bool returnStubInstalled() {
    if (return_stub_bin_size > NLRS_STUB_MAX) return false;
    DCInvalidateRange(at(NLRS_STUB_ADDR), 0x1800);
    return std::memcmp(at(NLRS_STUB_ADDR), return_stub_bin, return_stub_bin_size) == 0 &&
           nlrs_params_ok(at(NLRS_PARAMS_ADDR)) == 1;
}

u32 takeReturnStubStage() {
    auto* stage = reinterpret_cast<volatile u32*>(NLRS_STAGE_ADDR | 0x40000000u);
    const u32 v = *stage;
    *stage = 0;
    return v;
}

void clearReturnStubParams() {
    std::memset(at(NLRS_PARAMS_ADDR), 0, NLRS_HEAD_BYTES);  // Magic weg → nlrs_params_ok() == 0
    DCFlushRange(at(NLRS_PARAMS_ADDR), 32);
    log::line("NL_RETURN_STUB cleared");
}

void recoverIosAfterGame() {
    constexpr s32 kLauncherIos = 58;
    const s32 before = IOS_GetVersion();
    s32 unblock = -1;
    const s32 es = IOS_Open("/dev/es", 0);
    if (es >= 0) {
        // d2x ES ioctlv 0xA0: mode=0 disables BlockIOSReload using 1 input vector (mode=2 uses 2 vectors).
        static ioctlv vec[2] ATTRIBUTE_ALIGN(32);
        static u32 mode ATTRIBUTE_ALIGN(32);
        static u32 ios ATTRIBUTE_ALIGN(32);
        mode = 0;
        ios = static_cast<u32>(before);
        vec[0].data = &mode;
        vec[0].len = sizeof(u32);
        vec[1].data = &ios;
        vec[1].len = sizeof(u32);
        unblock = IOS_Ioctlv(es, 0xA0, 1, 0, vec);
        if (unblock < 0) unblock = IOS_Ioctlv(es, 0xA0, 2, 0, vec);
        IOS_Close(es);
    } else {
        unblock = es;
    }
    if (before != kLauncherIos) IOS_ReloadIOS(kLauncherIos);
    log::line("NL_FROM_GAME ios=%d->%d unblock=%d", static_cast<int>(before), static_cast<int>(IOS_GetVersion()),
              static_cast<int>(unblock));
}

}  // namespace nl::launch

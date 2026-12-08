// Standalone UNLA / Priiloader forwarder DOL for rivo (M30).
// Mounts SD/USB, validates sd:/apps/rivo/boot.dol (or usb:/...), loads it into kDolBufferAddr,
// packs __system_argv with --from-forwarder, unmounts FAT, and jumps to the embedded app_booter.

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <fat.h>
#include <gccore.h>
#include <ogc/machine/processor.h>
#include <ogc/system.h>
#include <ogc/usb.h>
#include <ogc/usbstorage.h>
#include <sdcard/wiisd_io.h>
#include <unistd.h>

#include "app_booter_bin.h"
#include "core/dol.hpp"
#include "core/forwarder_plan.hpp"
#include "core/launch_args.hpp"
#include "core/launch_layout.hpp"

namespace {

inline void* at(nl::u32 addr) { return reinterpret_cast<void*>(addr); }

bool tryLoadDol(const std::string& path, nl::u32& outSize) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    if (std::fseek(f, 0, SEEK_END) != 0) {
        std::fclose(f);
        return false;
    }
    const long sz = std::ftell(f);
    if (sz <= 0 || static_cast<nl::u64>(sz) > nl::kMaxDolBytes) {
        std::fclose(f);
        return false;
    }
    std::rewind(f);
    auto* dst = static_cast<nl::u8*>(at(nl::kDolBufferAddr));
    const std::size_t got = std::fread(dst, 1, static_cast<std::size_t>(sz), f);
    std::fclose(f);
    if (got != static_cast<std::size_t>(sz)) return false;
    auto chk = nl::checkDolImage(std::span<const nl::u8>(dst, got), nl::kMaxDolBytes);
    if (!chk.isOk()) return false;
    outSize = static_cast<nl::u32>(got);
    return true;
}

}  // namespace

int main() {
    // Lower ArenaHi2 below kDolBufferAddr so libfat / malloc never touches the chainload buffer.
    if (reinterpret_cast<nl::u32>(SYS_GetArena2Hi()) > nl::kDolBufferAddr) {
        SYS_SetArena2Hi(at(nl::kDolBufferAddr));
    }

    bool sdMounted = false;
    bool usbMounted = false;
    bool usbTouched = false;

    auto cleanupStorage = [&]() {
        if (usbMounted) {
            fatUnmount("usb");
            usbMounted = false;
        }
        if (usbTouched) {
            // Release USB storage and IOS host drivers (/dev/usb/ven, hid) before chainloading without an IOS reload,
            // otherwise the launched boot.dol cannot open USB storage (same as platform/storage.cpp M20).
            __io_usbstorage.shutdown();
            USB_Deinitialize();
            usbTouched = false;
        }
        if (sdMounted) {
            fatUnmount("sd");
            __io_wiisd.shutdown();
            sdMounted = false;
        }
    };

    std::string chosenPath;
    nl::u32 dolSize = 0;
    const auto candidates = nl::forwarderCandidates();

    // Try SD first so SD-booted setups never touch USB in IOS at all.
    sdMounted = fatMountSimple("sd", &__io_wiisd);
    if (sdMounted) {
        for (const auto& p : candidates) {
            if (p.starts_with("sd:") && tryLoadDol(p, dolSize)) {
                chosenPath = p;
                break;
            }
        }
    }

    // Fallback: retry SD (if not mounted yet) and mount USB only when SD had no valid boot.dol.
    for (int attempt = 0; attempt < 5 && chosenPath.empty(); ++attempt) {
        if (!sdMounted) sdMounted = fatMountSimple("sd", &__io_wiisd);
        if (!usbMounted) {
            usbTouched = true;
            usbMounted = fatMountSimple("usb", &__io_usbstorage);
        }
        for (const auto& p : candidates) {
            if (p.starts_with("sd:") && !sdMounted) continue;
            if (p.starts_with("usb:") && !usbMounted) continue;
            if (tryLoadDol(p, dolSize)) {
                chosenPath = p;
                break;
            }
        }
        if (chosenPath.empty()) usleep(250 * 1000);
    }

    if (chosenPath.empty()) {
        cleanupStorage();
        SYS_Report("NL_FWD missing\n");
        VIDEO_Init();
        GXRModeObj* rmode = VIDEO_GetPreferredMode(nullptr);
        void* xfb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));
        console_init(xfb, 20, 20, rmode->fbWidth, rmode->xfbHeight, rmode->fbWidth * VI_DISPLAY_PIX_SZ);
        VIDEO_Configure(rmode);
        VIDEO_SetNextFramebuffer(xfb);
        VIDEO_SetBlack(FALSE);
        VIDEO_Flush();
        VIDEO_WaitVSync();
        std::printf("\n\n  rivo forwarder (UNLA)\n\n");
        std::printf("  boot.dol not found / nicht gefunden:\n");
        std::printf("    sd:/apps/rivo/boot.dol\n");
        std::printf("    usb:/apps/rivo/boot.dol\n");
        sleep(5);
        return 0;
    }

    const bool fromSd = chosenPath.starts_with("sd:");
    SYS_Report("NL_FWD boot=%s\n", fromSd ? "sd" : "usb");

    const auto args = nl::forwarderArgv(chosenPath);
    auto argvBlk = nl::packArgvBlock(args, nl::kArgsAddr);
    if (!argvBlk.isOk()) {
        cleanupStorage();
        SYS_Report("NL_FWD argv_fail\n");
        return 1;
    }

    cleanupStorage();

    auto* head = static_cast<nl::u32*>(at(nl::kArgsAddr - 0x10));
    head[0] = nl::kDolBufferAddr;
    head[1] = dolSize;
    head[2] = nl::kArgsAddr;
    head[3] = static_cast<nl::u32>(argvBlk.value().size());
    std::memcpy(at(nl::kArgsAddr), argvBlk.value().data(), argvBlk.value().size());
    std::memcpy(at(nl::kBooterAddr), app_booter_bin, app_booter_bin_size);

    DCFlushRange(at(nl::kDolBufferAddr), dolSize);
    DCFlushRange(at(nl::kBooterAddr), nl::kReservedEnd - nl::kBooterAddr);
    ICInvalidateRange(at(nl::kBooterAddr), app_booter_bin_size);

    SYS_ResetSystem(SYS_SHUTDOWN, 0, 0);
    nl::u32 level = 0;
    _CPU_ISR_Disable(level);
    static_cast<void>(level);
    reinterpret_cast<void (*)()>(nl::kBooterAddr)();
    for (;;) {
    }
}

#include "platform/ios_patch.hpp"

#include <gccore.h>
#include <ogc/machine/processor.h>

#include <cstring>

#include "platform/system.hpp"

namespace nl::platform {
namespace {

constexpr u32 kMem2ProtReg = 0x0D8B420A;  // Hollywood: MEM2-Schutz für den PPC; 0 = IOS-Speicher beschreibbar

// IOS liegt oben im MEM2. Gesucht wird über die gecachte Abbildung; vorher invalidieren, danach zurückschreiben.
constexpr u32 kSearchStart = 0x93A00000;
constexpr u32 kSearchEnd = 0x94000000;

// Rechteprüfung im FS-Modul (Thumb-Code): aus dem bedingten Sprung wird ein unbedingter.
constexpr u8 kFsPermOld[] = {0x42, 0x8B, 0xD0, 0x01, 0x25, 0x66};
constexpr u8 kFsPermNew[] = {0x42, 0x8B, 0xE0, 0x01, 0x25, 0x66};
// ISFS_SetAttr owner/group permission checks (Thumb: beq +4 -> b +4 before movs r0, #0x66 / -102).
constexpr u8 kFsSetAttrPt1Old[] = {0x42, 0xAB, 0xD0, 0x02, 0x20, 0x66};
constexpr u8 kFsSetAttrPt1New[] = {0x42, 0xAB, 0xE0, 0x02, 0x20, 0x66};
constexpr u8 kFsSetAttrPt2Old[] = {0x2D, 0x00, 0xD0, 0x02, 0x20, 0x66};
constexpr u8 kFsSetAttrPt2New[] = {0x2D, 0x00, 0xE0, 0x02, 0x20, 0x66};

// IOS ES signature hash-check (Thumb: movs r0, #7 -> movs r0, #0) and AddTicket version check (bcs -> b).
constexpr u8 kEsHashNewOld[] = {0x20, 0x07, 0x4B, 0x0B};
constexpr u8 kEsHashNewPat[] = {0x20, 0x00, 0x4B, 0x0B};
constexpr u8 kEsHashOldOld[] = {0x20, 0x07, 0x23, 0xA2};
constexpr u8 kEsHashOldPat[] = {0x20, 0x00, 0x23, 0xA2};
constexpr u8 kEsAddTikOld[] = {0xD2, 0x01, 0x4E, 0x56};
constexpr u8 kEsAddTikPat[] = {0xE0, 0x01, 0x4E, 0x56};

bool runningInDolphin() {
    const s32 fd = IOS_Open("/dev/dolphin", IPC_OPEN_NONE);
    if (fd < 0) return false;
    IOS_Close(fd);
    return true;
}

u8* find(u8* begin, u8* end, const u8* pat, std::size_t n) {
    for (u8* p = begin; p + n <= end; ++p)
        if (std::memcmp(p, pat, n) == 0) return p;
    return nullptr;
}

}  // namespace

IosPatchResult applyIsfsPermissionPatch() {
    static bool done = false;  // Patch hält bis zum IOS-Neuladen; zweiter Aufruf meldet Already
    if (runningInDolphin()) return IosPatchResult::Emulated;
    if (!ahbprotDisabled()) return IosPatchResult::NoAhbprot;
    if (done) return IosPatchResult::Already;

    write16(kMem2ProtReg, 0);
    u8* const begin = reinterpret_cast<u8*>(kSearchStart);
    u8* const end = reinterpret_cast<u8*>(kSearchEnd);
    DCInvalidateRange(begin, kSearchEnd - kSearchStart);

    auto patchAll = [&](const u8* oldPat, const u8* newPat, std::size_t n) -> bool {
        bool patched = false;
        for (u8* p = begin; (p = find(p, end, oldPat, n)) != nullptr; p += n) {
            std::memcpy(p, newPat, n);
            DCFlushRange(p, n);
            patched = true;
        }
        return patched;
    };

    const bool permPatched = patchAll(kFsPermOld, kFsPermNew, sizeof kFsPermOld);
    const bool setAttrPatched = patchAll(kFsSetAttrPt1Old, kFsSetAttrPt1New, sizeof kFsSetAttrPt1Old) |
                                patchAll(kFsSetAttrPt2Old, kFsSetAttrPt2New, sizeof kFsSetAttrPt2Old);

    IosPatchResult result = (permPatched || setAttrPatched) ? IosPatchResult::Applied : IosPatchResult::NotFound;
    if (result == IosPatchResult::NotFound && find(begin, end, kFsPermNew, sizeof kFsPermNew) != nullptr)
        result = IosPatchResult::Already;
    done = result != IosPatchResult::NotFound;
    return result;
}

IosPatchResult applyEsTruchaPatch() {
    static bool done = false;
    if (runningInDolphin()) return IosPatchResult::Emulated;
    if (!ahbprotDisabled()) return IosPatchResult::NoAhbprot;
    if (done) return IosPatchResult::Already;

    write16(kMem2ProtReg, 0);
    u8* const begin = reinterpret_cast<u8*>(kSearchStart);
    u8* const end = reinterpret_cast<u8*>(kSearchEnd);
    DCInvalidateRange(begin, kSearchEnd - kSearchStart);

    auto patchAll = [&](const u8* oldPat, const u8* newPat, std::size_t n) -> bool {
        bool patched = false;
        for (u8* p = begin; (p = find(p, end, oldPat, n)) != nullptr; p += n) {
            std::memcpy(p, newPat, n);
            DCFlushRange(p, n);
            patched = true;
        }
        return patched;
    };

    const bool hashPatched = patchAll(kEsHashNewOld, kEsHashNewPat, sizeof kEsHashNewOld) ||
                             patchAll(kEsHashOldOld, kEsHashOldPat, sizeof kEsHashOldOld);
    (void)patchAll(kEsAddTikOld, kEsAddTikPat, sizeof kEsAddTikOld);

    IosPatchResult result = hashPatched ? IosPatchResult::Applied : IosPatchResult::NotFound;
    if (result == IosPatchResult::NotFound &&
        (find(begin, end, kEsHashNewPat, sizeof kEsHashNewPat) != nullptr ||
         find(begin, end, kEsHashOldPat, sizeof kEsHashOldPat) != nullptr)) {
        result = IosPatchResult::Already;
    }
    done = result != IosPatchResult::NotFound;
    return result;
}

const char* iosPatchName(IosPatchResult r) {
    switch (r) {
        case IosPatchResult::Applied: return "applied";
        case IosPatchResult::Already: return "already";
        case IosPatchResult::NotFound: return "notfound";
        case IosPatchResult::NoAhbprot: return "noahbprot";
        case IosPatchResult::Emulated: return "emulated";
    }
    return "?";
}

}  // namespace nl::platform

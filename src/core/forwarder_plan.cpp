#include "core/forwarder_plan.hpp"

#include <algorithm>
#include <cstring>

#include "core/dol.hpp"
#include "core/launch_layout.hpp"

namespace nl {
namespace {

constexpr std::size_t kMaxPriiloaderDolBytes = 8 * 1024 * 1024;

// Match a marker split into two literals so this translation unit (which is also linked into forwarder.dol)
// never embeds the full contiguous marker string in its own .rodata and falsely matches itself across builds.
bool containsAscii2(std::span<const u8> haystack, std::string_view a, std::string_view b) {
    const std::size_t total = a.size() + b.size();
    if (total == 0 || haystack.size() < total) return false;
    const auto* const begin = haystack.data();
    const auto* const end = begin + haystack.size();
    const auto* const aBegin = reinterpret_cast<const u8*>(a.data());
    const auto* const aEnd = aBegin + a.size();
    for (const u8* p = begin; (p = std::search(p, end, aBegin, aEnd)) != end; ++p) {
        if (static_cast<std::size_t>(end - p) < total) return false;
        if (std::memcmp(p + a.size(), b.data(), b.size()) == 0) return true;
    }
    return false;
}

bool isRivoDol(std::span<const u8> data) {
    return containsAscii2(data, "NL_", "READY") && containsAscii2(data, "NL_", "SCENE");
}

bool isRivoForwarder(std::span<const u8> data) {
    return containsAscii2(data, "NL_", "FWD") && containsAscii2(data, "rivo ", "forwarder");
}

bool isRivoManagedDol(std::span<const u8> data) { return isRivoDol(data) || isRivoForwarder(data); }

}  // namespace

std::vector<std::string> forwarderCandidates() {
    return {"sd:/apps/rivo/boot.dol", "usb:/apps/rivo/boot.dol"};
}

std::vector<std::string> forwarderArgv(std::string_view dolPath) {
    return {std::string(dolPath), std::string(kForwarderFlag)};
}

bool hasForwarderFlag(int argc, const char* const* argv) {
    if (argv == nullptr) return false;
    for (int i = 0; i < argc; ++i) {
        if (argv[i] != nullptr && std::string_view(argv[i]) == kForwarderFlag) {
            return true;
        }
    }
    return false;
}

PriiloaderMigrationKind checkPriiloaderMigration(FileSystem& nandFs, std::span<const u8> forwarderDol) {
    if (forwarderDol.empty()) return PriiloaderMigrationKind::None;
    const auto existing = nandFs.readAll(kPriiloaderMainBin, kMaxPriiloaderDolBytes);
    if (!existing.isOk()) return PriiloaderMigrationKind::None;
    const std::vector<u8>& cur = existing.value();
    if (cur.size() == forwarderDol.size() && std::memcmp(cur.data(), forwarderDol.data(), cur.size()) == 0)
        return PriiloaderMigrationKind::None;
    if (isRivoForwarder(cur)) return PriiloaderMigrationKind::OutdatedForwarder;
    if (isRivoDol(cur)) return PriiloaderMigrationKind::StaleRivoDol;
    return PriiloaderMigrationKind::None;
}

bool needsPriiloaderMigration(FileSystem& nandFs, std::span<const u8> forwarderDol) {
    return checkPriiloaderMigration(nandFs, forwarderDol) != PriiloaderMigrationKind::None;
}

std::vector<u8> loadExternalForwarderDol(FileSystem& fs, std::string_view path) {
    auto raw = fs.readAll(path, kMaxDolBytes);
    if (!raw.isOk()) return {};
    const std::span<const u8> bytes(raw.value());
    if (!checkDolImage(bytes, kMaxDolBytes).isOk()) return {};
    if (!isRivoForwarder(bytes)) return {};
    return std::move(raw.value());
}

PriiloaderMigrateOutcome migratePriiloaderToForwarder(FileSystem& nandFs, std::span<const u8> forwarderDol,
                                                      std::string* errOut) {
    if (forwarderDol.empty()) return PriiloaderMigrateOutcome::NotApplicable;
    const auto existing = nandFs.readAll(kPriiloaderMainBin, kMaxPriiloaderDolBytes);
    if (!existing.isOk()) return PriiloaderMigrateOutcome::NotApplicable;
    const std::vector<u8>& cur = existing.value();
    if (cur.size() == forwarderDol.size() && std::memcmp(cur.data(), forwarderDol.data(), cur.size()) == 0)
        return PriiloaderMigrateOutcome::AlreadyForwarder;
    // Only replace if main.bin is unmistakably a Rivo boot.dol or an older Rivo forwarder (never touch other apps).
    if (!isRivoManagedDol(cur)) return PriiloaderMigrateOutcome::OtherApp;
    const auto w = nandFs.writeAtomic(kPriiloaderMainBin, forwarderDol);
    if (!w.isOk()) {
        if (errOut != nullptr) *errOut = w.error().context;
        return PriiloaderMigrateOutcome::Failed;
    }
    return PriiloaderMigrateOutcome::Migrated;
}

const char* priiloaderMigrateName(PriiloaderMigrateOutcome o) {
    switch (o) {
        case PriiloaderMigrateOutcome::NotApplicable: return "not_applicable";
        case PriiloaderMigrateOutcome::AlreadyForwarder: return "already_forwarder";
        case PriiloaderMigrateOutcome::OtherApp: return "other_app";
        case PriiloaderMigrateOutcome::Migrated: return "migrated";
        case PriiloaderMigrateOutcome::Failed: return "failed";
    }
    return "unknown";
}

}  // namespace nl

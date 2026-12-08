#include "core/forwarder_plan.hpp"

#include <algorithm>
#include <cstring>

namespace nl {
namespace {

constexpr std::size_t kMaxPriiloaderDolBytes = 8 * 1024 * 1024;

bool containsAscii(std::span<const u8> haystack, std::string_view needle) {
    if (needle.empty() || haystack.size() < needle.size()) return false;
    const auto* begin = haystack.data();
    const auto* end = begin + haystack.size();
    const auto* nBegin = reinterpret_cast<const u8*>(needle.data());
    const auto* nEnd = nBegin + needle.size();
    return std::search(begin, end, nBegin, nEnd) != end;
}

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

bool needsPriiloaderMigration(FileSystem& nandFs, std::span<const u8> forwarderDol) {
    if (forwarderDol.empty()) return false;
    const auto existing = nandFs.readAll(kPriiloaderMainBin, kMaxPriiloaderDolBytes);
    if (!existing.isOk()) return false;
    const std::vector<u8>& cur = existing.value();
    if (cur.size() == forwarderDol.size() && std::memcmp(cur.data(), forwarderDol.data(), cur.size()) == 0)
        return false;
    return containsAscii(cur, "NL_READY") && containsAscii(cur, "NL_SCENE");
}

PriiloaderMigrateOutcome migratePriiloaderToForwarder(FileSystem& nandFs, std::span<const u8> forwarderDol) {
    if (forwarderDol.empty()) return PriiloaderMigrateOutcome::NotApplicable;
    const auto existing = nandFs.readAll(kPriiloaderMainBin, kMaxPriiloaderDolBytes);
    if (!existing.isOk()) return PriiloaderMigrateOutcome::NotApplicable;
    const std::vector<u8>& cur = existing.value();
    if (cur.size() == forwarderDol.size() && std::memcmp(cur.data(), forwarderDol.data(), cur.size()) == 0)
        return PriiloaderMigrateOutcome::AlreadyForwarder;
    // Only replace if main.bin is unmistakably a Rivo boot.dol (never touch other apps installed in Priiloader).
    if (!containsAscii(cur, "NL_READY") || !containsAscii(cur, "NL_SCENE"))
        return PriiloaderMigrateOutcome::OtherApp;
    const auto w = nandFs.writeAtomic(kPriiloaderMainBin, forwarderDol);
    return w.isOk() ? PriiloaderMigrateOutcome::Migrated : PriiloaderMigrateOutcome::Failed;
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

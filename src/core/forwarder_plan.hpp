#pragma once
// Forwarder DOL candidate paths, argv helpers, and Priiloader "Pune" magic constants (M30).

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/fs.hpp"
#include "core/types.hpp"

namespace nl {

inline constexpr std::string_view kForwarderFlag = "--from-forwarder";
inline constexpr u32 kPriiloaderMagicAddr = 0x8132FFFB;
inline constexpr u32 kPriiloaderSystemMenuMagic = 0x50756E65u;  // "Pune"

inline constexpr std::string_view kPriiloaderMainBin = "nand:/title/00000001/00000002/data/main.bin";
inline constexpr std::string_view kInstalledForwarderDol = "sd:/apps/rivo/forwarder.dol";

enum class PriiloaderMigrateOutcome : u8 { NotApplicable, AlreadyForwarder, OtherApp, Migrated, Failed };
enum class PriiloaderMigrationKind : u8 { None, StaleRivoDol, OutdatedForwarder };

std::vector<std::string> forwarderCandidates();
std::vector<std::string> forwarderArgv(std::string_view dolPath);
bool hasForwarderFlag(int argc, const char* const* argv);

// Classifies whether Priiloader's main.bin on NAND is a stale direct copy of Rivo's boot.dol (prompt the user)
// or an older Rivo forwarder DOL (can be silently upgraded in place).
PriiloaderMigrationKind checkPriiloaderMigration(FileSystem& nandFs, std::span<const u8> forwarderDol);

// Returns true when Priiloader's main.bin on NAND needs migration or upgrade to forwarderDol.
bool needsPriiloaderMigration(FileSystem& nandFs, std::span<const u8> forwarderDol);

// Loads a newly extracted Rivo forwarder DOL (e.g. sd:/apps/rivo/forwarder.dol after self-update) if it exists,
// passes DOL validation, and carries Rivo forwarder markers; otherwise returns empty so callers fall back to
// their embedded forwarder_dol blob.
std::vector<u8> loadExternalForwarderDol(FileSystem& fs, std::string_view path = kInstalledForwarderDol);

// If Priiloader's installed file on NAND is a direct copy of Rivo's boot.dol or an older Rivo forwarder,
// replace it with forwarderDol so future self-updates automatically take effect across reboots.
PriiloaderMigrateOutcome migratePriiloaderToForwarder(FileSystem& nandFs, std::span<const u8> forwarderDol,
                                                      std::string* errOut = nullptr);
const char* priiloaderMigrateName(PriiloaderMigrateOutcome o);

}  // namespace nl

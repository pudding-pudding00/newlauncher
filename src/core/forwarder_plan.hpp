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

enum class PriiloaderMigrateOutcome : u8 { NotApplicable, AlreadyForwarder, OtherApp, Migrated, Failed };

std::vector<std::string> forwarderCandidates();
std::vector<std::string> forwarderArgv(std::string_view dolPath);
bool hasForwarderFlag(int argc, const char* const* argv);

// Returns true when Priiloader's main.bin on NAND is a stale direct copy of Rivo's boot.dol (not yet the forwarder).
bool needsPriiloaderMigration(FileSystem& nandFs, std::span<const u8> forwarderDol);

// If Priiloader's installed file on NAND is a direct copy of Rivo's boot.dol, replace it with the embedded
// forwarder DOL so future self-updates automatically take effect across reboots.
PriiloaderMigrateOutcome migratePriiloaderToForwarder(FileSystem& nandFs, std::span<const u8> forwarderDol,
                                                      std::string* errOut = nullptr);
const char* priiloaderMigrateName(PriiloaderMigrateOutcome o);

}  // namespace nl

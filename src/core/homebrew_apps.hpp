#pragma once
// Built-in Homebrew Apps scanner and launcher planner.
// Scans <root>/apps/*/{boot.dol,boot.elf} + meta.xml, skips Rivo itself, and prepares
// LaunchPlan / ELF-to-DOL conversion for chainloading with the return stub.

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/fs.hpp"
#include "core/launch_plan.hpp"
#include "core/result.hpp"

namespace nl {

struct HomebrewMeta {
    std::string name;
    std::string coder;
    std::string version;
    std::string shortDescription;
    std::string longDescription;
    std::vector<std::string> arguments;
};

struct HomebrewApp {
    std::string dirName;           // folder name under apps/, e.g. "CleanRip"
    std::string device;            // root prefix without slash, e.g. "sd:" or "usb:"
    std::string dolPath;           // full path to boot.dol or boot.elf
    bool isElf = false;            // true when dolPath ends with boot.elf
    std::string name;              // display name (meta.xml <name>, fallback dirName)
    std::string coder;             // meta.xml <coder>
    std::string version;           // meta.xml <version>
    std::string shortDescription;  // meta.xml <short_description>
    std::string longDescription;   // meta.xml <long_description>
    std::vector<std::string> arguments;
};

struct HomebrewLaunch {
    LaunchPlan plan;
    std::vector<u8> convertedDol;  // non-empty for boot.elf (converted to DOL in memory)
};

// Extracts HBC meta.xml fields without exceptions or external XML libraries.
HomebrewMeta parseHomebrewMetaXml(std::string_view xml);

// Scans <root>/apps/* across roots in order (e.g. {"sd:", "usb:"}), deduplicating by folder name
// (earlier root wins), skipping Rivo/newlauncher and selfDolPath, sorted case-insensitively by name.
std::vector<HomebrewApp> scanHomebrewApps(FileSystem& fs, std::span<const std::string_view> roots,
                                          std::string_view selfDolPath = {});

// Validates the target boot.dol / boot.elf and builds the LaunchPlan (+ converted DOL for ELF).
Result<HomebrewLaunch> planHomebrewLaunch(FileSystem& fs, const HomebrewApp& app);

// Recursively removes <device>/apps/<dirName> after safety validation (refuses self folders and traversal).
Result<void> uninstallHomebrewApp(FileSystem& fs, const HomebrewApp& app);

}  // namespace nl

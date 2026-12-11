#pragma once
// App-level filesystem, config loading, legacy migration, and frame/clock helpers extracted from main.cpp.

#include <cstddef>
#include <string>

#include "core/config.hpp"
#include "core/emulators.hpp"
#include "core/fs.hpp"
#include "core/ini.hpp"
#include "core/theme.hpp"
#include "core/types.hpp"
#include "gfx/draw_list.hpp"
#include "gfx/renderer.hpp"
#include "platform/wii_input.hpp"
#include "ui/input.hpp"
#include "ui/scene.hpp"

namespace nl::app {

inline constexpr float kFrameMs = 1000.0f / 60.0f;
inline constexpr std::size_t kMaxIniBytes = 256 * 1024;
inline constexpr std::size_t kMaxStatsBytes = 2 * 1024 * 1024;
inline constexpr std::size_t kMaxIndexBytes = 16 * 1024 * 1024;
inline constexpr std::size_t kMaxMetaBytes = 8 * 1024 * 1024;

struct DataDir {
    std::string dir;        // e.g. "usb:/rivo"; empty if no device is usable
    bool readable = false;  // dir is set
    bool writable = false;  // otherwise launcher runs read-only
    std::string path(const char* name) const { return dir + "/" + name; }
};

void fillClock(ui::UiContext& ctx);
u32 msSince(u64 startTicks);

std::string readText(FileSystem& fs, const char* path, std::size_t maxBytes = kMaxIniBytes,
                     bool* unreadable = nullptr);
IniDoc readIni(FileSystem& fs, const char* path);
bool writeText(FileSystem& fs, const char* path, const std::string& text);

Config loadConfig(FileSystem& fs, const DataDir& dataDir, bool hasTls, std::string& text, bool& firstRun);
EmulatorTable loadEmulators(FileSystem& fs, const DataDir& dataDir);

void migrateLegacyDirs(FileSystem& fs);
DataDir chooseData(FileSystem& fs, const char* argv0);

struct Frame {
    gfx::Renderer& renderer;
    platform::WiiInput& input;
    ui::InputMapper& mapper;
    ui::UiContext& ctx;
    ThemeState& theme;
    gfx::DrawList& dl;
    const Config& config;

    ui::InputFrame begin(const ui::RawInput& raw);
    void present();
};

}  // namespace nl::app

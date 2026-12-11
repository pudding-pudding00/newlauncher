#include "app/app_fs.hpp"

#include <cstdio>
#include <ctime>
#include <span>
#include <unistd.h>
#include <vector>

#include <ogc/lwp_watchdog.h>

#include "core/data_dir.hpp"
#include "platform/log.hpp"
#include "platform/storage.hpp"

namespace nl::app {

namespace {
constexpr int kDataUsbTries = 6;
constexpr u32 kDataUsbRetryUs = 500 * 1000;
}  // namespace

void fillClock(ui::UiContext& ctx) {
    const std::time_t now = std::time(nullptr);
    const std::tm* t = std::localtime(&now);
    if (t == nullptr) return;
    ctx.minuteOfDay = t->tm_hour * 60 + t->tm_min;
    ctx.day = t->tm_mday;
    ctx.month = t->tm_mon + 1;
    ctx.year = t->tm_year + 1900;
    ctx.weekday = (t->tm_wday + 6) % 7;  // tm: 0 = Sunday -> 0 = Monday
}

u32 msSince(u64 startTicks) { return static_cast<u32>(ticks_to_millisecs(diff_ticks(startTicks, gettime()))); }

std::string readText(FileSystem& fs, const char* path, std::size_t maxBytes, bool* unreadable) {
    auto data = readAllWithFallback(fs, path, maxBytes);
    if (unreadable != nullptr) *unreadable = !data.isOk() && data.error().code != ErrorCode::NotFound;
    if (!data.isOk()) return {};
    const auto& bytes = data.value();
    return std::string(reinterpret_cast<const char*>(bytes.data()), bytes.size());
}

IniDoc readIni(FileSystem& fs, const char* path) {
    auto data = readAllWithFallback(fs, path, kMaxIniBytes);
    if (!data.isOk()) return IniDoc{};
    const auto& bytes = data.value();
    return IniDoc::parse(std::string_view(reinterpret_cast<const char*>(bytes.data()), bytes.size()));
}

bool writeText(FileSystem& fs, const char* path, const std::string& text) {
    const auto* p = reinterpret_cast<const u8*>(text.data());
    return fs.writeAtomic(path, std::span<const u8>(p, text.size())).isOk();
}

Config loadConfig(FileSystem& fs, const DataDir& dataDir, bool hasTls, std::string& text, bool& firstRun) {
    firstRun = false;
    text = defaultConfigText(hasTls);
    if (!dataDir.readable) {
        log::line("NL_CONFIG default (kein Datenordner)");
        return configFromIni(IniDoc::parse(text), hasTls);
    }
    const std::string configPath = dataDir.path("config.ini");
    auto data = readAllWithFallback(fs, configPath, kMaxIniBytes);
    if (data.isOk()) {
        const auto& b = data.value();
        log::line("NL_CONFIG ok");
        text.assign(reinterpret_cast<const char*>(b.data()), b.size());
        Config config = configFromIni(IniDoc::parse(text), hasTls);
        for (const std::string& key : config.libraryRules.bad) log::line("NL_CFG_BAD %s", key.c_str());
        for (const std::string& key : config.badKeys) log::line("NL_CFG_BAD %s", key.c_str());
        return config;
    }
    firstRun = dataDir.writable;
    log::line(firstRun ? "NL_CONFIG missing" : "NL_CONFIG default");
    return configFromIni(IniDoc::parse(text), hasTls);
}

EmulatorTable loadEmulators(FileSystem& fs, const DataDir& dataDir) {
    if (dataDir.readable) {
        const std::string emulatorsPath = dataDir.path("emulators.ini");
        auto data = readAllWithFallback(fs, emulatorsPath, kMaxIniBytes);
        if (data.isOk()) {
            const auto& b = data.value();
            log::line("NL_EMULATORS ok");
            return EmulatorTable::fromIni(
                IniDoc::parse(std::string_view(reinterpret_cast<const char*>(b.data()), b.size())));
        }
        if (data.error().code == ErrorCode::NotFound && dataDir.writable) {
            writeText(fs, emulatorsPath.c_str(), defaultEmulatorsText());
        }
    }
    log::line("NL_EMULATORS default");
    return EmulatorTable::fromIni(IniDoc::parse(defaultEmulatorsText()));
}

void migrateLegacyDirs(FileSystem& fs) {
    auto& table = platform::deviceTable();
    for (const platform::Device& d : table.devices()) {
        if (!d.mounted || !d.writable) continue;
        const std::string oldData = d.slot.name + ":/newlauncher";
        const std::string newData = d.slot.name + ":/rivo";
        if (fs.list(oldData).isOk() && !fs.list(newData).isOk()) {
            if (std::rename(oldData.c_str(), newData.c_str()) == 0)
                log::line("NL_MIGRATE %s -> %s", oldData.c_str(), newData.c_str());
        }
        const std::string oldApp = d.slot.name + ":/apps/newlauncher";
        const std::string newBoot = d.slot.name + ":/apps/rivo/boot.dol";
        u8 probe = 0;
        if (fs.list(oldApp).isOk() && fs.read(newBoot, 0, std::span<u8>(&probe, 0)).isOk()) {
            if (auto entries = fs.list(oldApp); entries.isOk()) {
                for (const DirEntry& e : entries.value()) {
                    if (!e.isDir) static_cast<void>(fs.removeFile(oldApp + "/" + e.name));
                }
            }
            if (rmdir(oldApp.c_str()) == 0) log::line("NL_MIGRATE removed %s", oldApp.c_str());
        }
    }
}

DataDir chooseData(FileSystem& fs, const char* argv0) {
    auto& table = platform::deviceTable();
    auto collect = [&] {
        migrateLegacyDirs(fs);
        std::vector<DataCandidate> out;
        for (const platform::Device& d : table.devices()) {
            if (!d.mounted) continue;
            const bool hasDir = fs.list(d.slot.name + ":/rivo").isOk();
            out.push_back(DataCandidate{d.slot.name, d.writable, hasDir});
        }
        return out;
    };
    std::vector<DataCandidate> candidates = collect();
    for (int attempt = 0; attempt < kDataUsbTries && wantUsbForData(argv0, candidates); ++attempt) {
        if (attempt > 0) usleep(kDataUsbRetryUs);
        if (table.mountUsb()) candidates = collect();
    }
    const DataDirChoice choice = chooseDataDir(argv0, candidates);
    DataDir out{choice.path, !choice.path.empty(), !choice.path.empty() && !choice.readOnly};
    if (choice.create && !fs.makeDirs(choice.path).isOk()) out = DataDir{};
    log::line("NL_DATA %s%s", out.readable ? out.dir.c_str() : "-", out.writable ? "" : " readonly");
    return out;
}

ui::InputFrame Frame::begin(const ui::RawInput& raw) {
    fillClock(ctx);
    theme.setTarget(isDarkAt(ctx.themeMode, ctx.minuteOfDay, config.darkFromMin, config.darkToMin), true);
    theme.update(kFrameMs);
    ctx.theme = &theme.current();
    return mapper.update(raw, kFrameMs);
}

void Frame::present() {
    renderer.beginFrame(ctx.theme->bg);
    renderer.submit(dl);
    renderer.endFrame();
}

}  // namespace nl::app

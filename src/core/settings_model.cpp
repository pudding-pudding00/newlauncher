#include "core/settings_model.hpp"

#include <algorithm>
#include <array>
#include <string_view>

namespace nl {

namespace {

constexpr int kDay = 24 * 60;
constexpr std::array<std::string_view, 6> kRegions = {"auto", "EN", "DE", "FR", "US", "JA"};

template <typename E>
E cycle(E v, int count, int dir) {
    const int i = (static_cast<int>(v) + (dir < 0 ? count - 1 : 1)) % count;
    return static_cast<E>(i);
}

int stepClock(int minute, int dir) { return ((minute + dir * 30) % kDay + kDay) % kDay; }

}  // namespace

void stepThemePack(Config& c, std::span<const std::string> packs, int dir) {
    const int n = static_cast<int>(packs.size()) + 1;  // 0 = Standard
    int i = 0;
    for (std::size_t k = 0; k < packs.size(); ++k)
        if (packs[k] == c.themePack) i = static_cast<int>(k) + 1;
    if (i == 0 && !c.themePack.empty()) i = dir < 0 ? 1 : n - 1;  // unbekannt: wie Standard weiterzählen
    const int next = (i + (dir < 0 ? n - 1 : 1)) % n;
    c.themePack = next == 0 ? std::string() : packs[static_cast<std::size_t>(next - 1)];
}

bool isAction(SettingRow r) {
    return r == SettingRow::Rescan || r == SettingRow::FetchCovers || r == SettingRow::ClearCovers || r == SettingRow::VcMap ||
           r == SettingRow::Emulators || r == SettingRow::HomebrewApps || r == SettingRow::WiiGames || r == SettingRow::GcGames ||
           r == SettingRow::BackupAllSaves || r == SettingRow::Cloud ||
           r == SettingRow::Parental || r == SettingRow::Transfer || r == SettingRow::WadManager ||
           r == SettingRow::Setup || r == SettingRow::SysInfo || r == SettingRow::About ||
           r == SettingRow::SelfUpdate || r == SettingRow::Restart;
}

void stepSetting(Config& c, SettingRow r, int dir) {
    dir = dir < 0 ? -1 : 1;
    switch (r) {
        case SettingRow::Language: c.language = cycle(c.language, 3, dir); break;
        case SettingRow::Theme: c.themeMode = cycle(c.themeMode, 3, dir); break;
        case SettingRow::DarkFrom: c.darkFromMin = stepClock(c.darkFromMin, dir); break;
        case SettingRow::DarkTo: c.darkToMin = stepClock(c.darkToMin, dir); break;
        case SettingRow::Music: c.music = !c.music; break;
        case SettingRow::Volume: c.musicVolume = std::clamp(c.musicVolume + dir * 10, 0, 100); break;
        case SettingRow::Sounds: c.sounds = !c.sounds; break;
        case SettingRow::Banners: c.banners = !c.banners; break;
        case SettingRow::GridView: c.gridDensity = cycle(c.gridDensity, 4, dir); break;
        case SettingRow::ShowHidden: c.showHidden = !c.showHidden; break;
        case SettingRow::CoverAuto: c.coverAuto = !c.coverAuto; break;
        case SettingRow::AutoSaveBackup: c.autoSaveBackup = !c.autoSaveBackup; break;
        case SettingRow::CoverStorage:
            c.coverStorage = c.coverStorage == CoverStorage::Sd ? CoverStorage::Device : CoverStorage::Sd;
            break;
        case SettingRow::Sort: c.sortOrder = cycle(c.sortOrder, 4, dir); break;
        case SettingRow::Wiiload: c.wiiloadMode = cycle(c.wiiloadMode, 3, dir); break;
        case SettingRow::Remote: c.remoteEnabled = !c.remoteEnabled; break;
        case SettingRow::Library:
        {
            // Umlauf Auto → USB → SD; eine eigene Liste aus config.ini steht vor Auto.
            const SourceChoice cur = sourceChoice(c.libraryRules.sources);
            const int i = cur == SourceChoice::Custom ? -1 : static_cast<int>(cur);
            const int next = cur == SourceChoice::Custom && dir < 0 ? 2 : (i + dir + 3) % 3;
            if (next == 0) c.libraryRules.sources = SourceSpec{};
            else c.libraryRules.sources = SourceSpec{false, {next == 1 ? "usb" : "sd"}};
            c.library = next == 2 ? Config::LibraryDevice::Sd : Config::LibraryDevice::Usb;  // Alt-Schlüssel folgt
            break;
        }
        case SettingRow::CoverRegion: {
            const auto it = std::find(kRegions.begin(), kRegions.end(), std::string_view(c.coverRegion));
            const int n = static_cast<int>(kRegions.size());
            const int i = it == kRegions.end() ? 0 : static_cast<int>(it - kRegions.begin());
            c.coverRegion = std::string(kRegions[static_cast<std::size_t>((i + dir + n) % n)]);
            break;
        }
        case SettingRow::ThemePack:  // braucht die Paketliste: stepThemePack
        case SettingRow::Rescan:
        case SettingRow::FetchCovers:
        case SettingRow::ClearCovers:
        case SettingRow::VcMap:
        case SettingRow::Emulators:
        case SettingRow::HomebrewApps:
        case SettingRow::WiiGames:
        case SettingRow::GcGames:
        case SettingRow::BackupAllSaves:
        case SettingRow::Cloud:
        case SettingRow::Parental:
        case SettingRow::Transfer:
        case SettingRow::WadManager:
        case SettingRow::Setup:
        case SettingRow::SysInfo:
        case SettingRow::About:
        case SettingRow::SelfUpdate:
        case SettingRow::Restart:
        case SettingRow::Count: break;
    }
}

bool settingEnabled(const Config& c, SettingRow r) {
    switch (r) {
        case SettingRow::DarkFrom:
        case SettingRow::DarkTo: return c.themeMode == ThemeMode::Auto;
        case SettingRow::Volume: return c.music;
        default: return true;
    }
}

std::span<const SettingRow> categoryRows(SettingCategory c) {
    static constexpr SettingRow kAppearance[] = {
        SettingRow::Language, SettingRow::Theme,  SettingRow::DarkFrom, SettingRow::DarkTo, SettingRow::ThemePack,
        SettingRow::GridView, SettingRow::Music,  SettingRow::Volume,   SettingRow::Sounds, SettingRow::Banners,
    };
    static constexpr SettingRow kLibrary[] = {
        SettingRow::Library, SettingRow::Sort, SettingRow::ShowHidden, SettingRow::CoverRegion, SettingRow::CoverAuto,
        SettingRow::CoverStorage, SettingRow::Rescan, SettingRow::FetchCovers, SettingRow::ClearCovers,
    };
    static constexpr SettingRow kGames[] = {
        SettingRow::WiiGames, SettingRow::GcGames, SettingRow::VcMap, SettingRow::Emulators, SettingRow::HomebrewApps,
    };
    static constexpr SettingRow kSaves[] = {
        SettingRow::AutoSaveBackup, SettingRow::BackupAllSaves, SettingRow::Cloud,
    };
    static constexpr SettingRow kNetwork[] = {
        SettingRow::Wiiload, SettingRow::Remote, SettingRow::Transfer, SettingRow::WadManager,
    };
    static constexpr SettingRow kSystem[] = {
        SettingRow::Parental, SettingRow::Setup,      SettingRow::SysInfo,
        SettingRow::About,    SettingRow::SelfUpdate, SettingRow::Restart,
    };
    switch (c) {
        case SettingCategory::Appearance: return kAppearance;
        case SettingCategory::Library: return kLibrary;
        case SettingCategory::Games: return kGames;
        case SettingCategory::Saves: return kSaves;
        case SettingCategory::Network: return kNetwork;
        case SettingCategory::System: return kSystem;
        case SettingCategory::Count: break;
    }
    return {};
}

SettingCategory categoryOf(SettingRow r) {
    for (int i = 0; i < static_cast<int>(SettingCategory::Count); ++i) {
        const auto cat = static_cast<SettingCategory>(i);
        for (SettingRow item : categoryRows(cat))
            if (item == r) return cat;
    }
    return SettingCategory::Appearance;
}

}  // namespace nl

#include "ui/settings_scene.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

#include "gfx/text.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {
using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kCardMaxW = 540.0f, kPad = 20.0f, kPadY = 12.0f, kTitleH = 34.0f, kRowH = 28.0f, kHelpH = 22.0f;
constexpr float kScrollbarW = 10.0f;
constexpr float kEdgeZoneIn = 34.0f, kEdgeOvershootX = 48.0f, kEdgeOvershootY = 44.0f;
constexpr float kEdgeSlowMs = 180.0f, kEdgeFastMs = 95.0f;

const Str kLabels[SettingsScene::kCount] = {
    Str::Language, Str::Appearance, Str::DarkFrom,      Str::DarkTo, Str::ThemePack,  Str::Music,       Str::Volume,
    Str::Sounds,   Str::Banners, Str::LibraryDevice, Str::SortOrder, Str::CoverRegion, Str::CoverAuto, Str::CoverStorage, Str::Rescan, Str::FetchCovers, Str::ClearCovers, Str::VcMapTitle,
    Str::Emulators, Str::HomebrewAppsSetting, Str::WiiGames, Str::GcGames, Str::AutoSaveBackup, Str::BackupAllSaves, Str::Cloud, Str::Parental, Str::WiiloadSetting, Str::RemoteSetting, Str::TransferSetting, Str::WadManagerSetting, Str::Setup, Str::SysInfo, Str::About, Str::SelfUpdate, Str::RestartSelf,
};

bool contains(Rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

bool sameSettings(const Config& a, const Config& b) {
    return a.language == b.language && a.library == b.library && a.libraryRules.sources == b.libraryRules.sources &&
           a.usbTimeoutSec == b.usbTimeoutSec &&
           a.themeMode == b.themeMode && a.themePack == b.themePack && a.darkFromMin == b.darkFromMin && a.darkToMin == b.darkToMin &&
           a.music == b.music && a.musicVolume == b.musicVolume && a.sounds == b.sounds &&
           a.banners == b.banners &&
           a.coverRegion == b.coverRegion && a.coverAuto == b.coverAuto && a.autoSaveBackup == b.autoSaveBackup &&
           a.sortOrder == b.sortOrder &&
           a.wiiloadMode == b.wiiloadMode && a.remoteEnabled == b.remoteEnabled;
}

AppCommand actionCommand(SettingRow r) {
    switch (r) {
        case SettingRow::Rescan: return AppCommand::Rescan;
        case SettingRow::FetchCovers: return AppCommand::FetchCovers;
        case SettingRow::ClearCovers: return AppCommand::ClearCovers;
        case SettingRow::VcMap: return AppCommand::OpenVcMap;
        case SettingRow::Emulators: return AppCommand::OpenEmulators;
        case SettingRow::HomebrewApps: return AppCommand::OpenHomebrew;
        case SettingRow::WiiGames:
        case SettingRow::GcGames: return AppCommand::OpenOptions;
        case SettingRow::BackupAllSaves: return AppCommand::BackupAllSaves;
        case SettingRow::Cloud: return AppCommand::OpenCloud;
        case SettingRow::Parental: return AppCommand::OpenParental;
        case SettingRow::Transfer: return AppCommand::OpenTransfer;
        case SettingRow::WadManager: return AppCommand::OpenWadManager;
        case SettingRow::Setup: return AppCommand::OpenSetup;
        case SettingRow::SysInfo: return AppCommand::OpenSysInfo;
        case SettingRow::About: return AppCommand::OpenAbout;
        case SettingRow::SelfUpdate: return AppCommand::SelfUpdate;
        case SettingRow::Restart: return AppCommand::RestartSelf;
        default: return AppCommand::None;
    }
}

std::string valueText(const Config& c, SettingRow r) {
    switch (r) {
        case SettingRow::Language:
            return tr(c.language == Config::Language::De   ? Str::LangDe
                      : c.language == Config::Language::En ? Str::LangEn
                                                           : Str::LangAuto);
        case SettingRow::Theme:
            return tr(c.themeMode == ThemeMode::Dark   ? Str::ThemeDark
                      : c.themeMode == ThemeMode::Auto ? Str::ThemeAuto
                                                       : Str::ThemeLight);
        case SettingRow::DarkFrom: return formatClock(c.darkFromMin);
        case SettingRow::DarkTo: return formatClock(c.darkToMin);
        case SettingRow::Music: return tr(c.music ? Str::On : Str::Off);
        case SettingRow::Volume: {
            char buf[16];
            std::snprintf(buf, sizeof buf, "%d %%", c.musicVolume);
            return buf;
        }
        case SettingRow::Sounds: return tr(c.sounds ? Str::On : Str::Off);
        case SettingRow::Banners: return tr(c.banners ? Str::On : Str::Off);
        case SettingRow::CoverAuto: return tr(c.coverAuto ? Str::On : Str::Off);
        case SettingRow::AutoSaveBackup: return tr(c.autoSaveBackup ? Str::On : Str::Off);
        case SettingRow::CoverStorage:
            return tr(c.coverStorage == CoverStorage::Device ? Str::CoverStorageDevice : Str::CoverStorageSd);
        case SettingRow::Library:
            switch (sourceChoice(c.libraryRules.sources)) {
                case SourceChoice::Auto: return std::string(tr(Str::LangAuto));
                case SourceChoice::Usb: return std::string(tr(Str::DeviceUsb));
                case SourceChoice::Sd: return std::string(tr(Str::DeviceSd));
                case SourceChoice::Custom: break;
            }
            return sourcesToText(c.libraryRules.sources);
        case SettingRow::Sort: {
            constexpr Str kNames[] = {Str::SortTitle, Str::SortYear, Str::SortRecent, Str::SortMost};
            return tr(kNames[static_cast<int>(c.sortOrder) & 3]);
        }
        case SettingRow::CoverRegion: return c.coverRegion == "auto" ? std::string(tr(Str::LangAuto)) : c.coverRegion;
        case SettingRow::Wiiload:
            return tr(c.wiiloadMode == WiiloadMode::Confirm ? Str::WiiloadConfirm
                      : c.wiiloadMode == WiiloadMode::Auto  ? Str::WiiloadAuto
                                                            : Str::WiiloadOff);
        case SettingRow::Remote: return tr(c.remoteEnabled ? Str::On : Str::Off);
        default: return {};
    }
}
}  // namespace

std::string SettingsScene::valueTextFor(SettingRow row) const {
    if (row == SettingRow::ClearCovers) return holding_ ? std::string(tr(Str::ClearCoversHold)) : std::string();
    if (live_ == nullptr) return {};
    if (row == SettingRow::ThemePack) return live_->themePack.empty() ? std::string(tr(Str::ThemePackDefault)) : live_->themePack;
    return valueText(*live_, row);
}

void SettingsScene::onEnter() {
    focus_ = 0;
    scroll_ = 0;
    scrollAnim_.snap(0.0f);
    edgeScrollMs_ = 0.0f;
    keysSincePointerMove_ = false;
    pendingAction_ = AppCommand::None;
    holding_ = false;
    holdMs_ = 0.0f;
    if (live_ != nullptr) saved_ = *live_;
}

bool SettingsScene::dirty() const { return live_ != nullptr && !sameSettings(*live_, saved_); }

Rect SettingsScene::cardRect(const UiContext& ctx) const {
    const float w = ctx.width - 64.0f < kCardMaxW ? ctx.width - 64.0f : kCardMaxW;
    const int rows = kCount < kVisibleRows ? kCount : kVisibleRows;
    const float h = kPadY + kTitleH + static_cast<float>(rows) * kRowH + kHelpH + kPadY;
    return Rect{(ctx.width - w) / 2, (ctx.height - h) / 2, w, h};
}

Rect SettingsScene::rowRect(const UiContext& ctx, int row) const {
    const Rect c = cardRect(ctx);
    const float sb = kCount > kVisibleRows ? kScrollbarW : 0.0f;
    return Rect{c.x + kPad, c.y + kPadY + kTitleH + static_cast<float>(row - scroll_) * kRowH, c.w - 2 * kPad - sb,
                kRowH};
}

int SettingsScene::hitTest(const UiContext& ctx, float x, float y) const {
    for (int i = scroll_; i < kCount && i < scroll_ + kVisibleRows; ++i)
        if (contains(rowRect(ctx, i), x, y)) return i;
    return -1;
}

void SettingsScene::update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) {
    FocusSound sound(out, focus_);
    if (pendingAction_ != AppCommand::None) {  // SaveSettings lief im letzten Frame, der Klang auch
        sound.silence();
        out.command = pendingAction_;
        out.console = pendingConsole_;
        out.pop = true;
        pendingAction_ = AppCommand::None;
        return;
    }
    if (live_ == nullptr) {
        if (in.pressed(Action::Back) || in.pressed(Action::Home)) out.pop = true;
        return;
    }

    const int hit = in.pointerValid ? hitTest(ctx, in.pointerX, in.pointerY) : -1;
    if (in.pointerValid && in.pointerMoved) {
        if (hit >= 0) focus_ = hit;
        keysSincePointerMove_ = false;
    }
    // Lenient pointer edge-scrolling: works near the top/bottom of the list and slightly outside the card.
    if (in.pointerValid && kCount > kVisibleRows) {
        const Rect c = cardRect(ctx);
        const float listTop = c.y + kPadY + kTitleH;
        const float listBot = listTop + static_cast<float>(kVisibleRows) * kRowH;
        const bool inX = in.pointerX >= c.x - kEdgeOvershootX && in.pointerX <= c.x + c.w + kEdgeOvershootX;
        int edgeDir = 0;
        float strength = 0.0f;
        if (inX && in.pointerY >= c.y - kEdgeOvershootY && in.pointerY < listTop + kEdgeZoneIn && scroll_ > 0) {
            edgeDir = -1;
            strength = std::clamp((listTop + kEdgeZoneIn - in.pointerY) / (kEdgeZoneIn + kTitleH), 0.0f, 1.0f);
        } else if (inX && in.pointerY > listBot - kEdgeZoneIn && in.pointerY <= c.y + c.h + kEdgeOvershootY &&
                   scroll_ + kVisibleRows < kCount) {
            edgeDir = 1;
            strength = std::clamp((in.pointerY - (listBot - kEdgeZoneIn)) / (kEdgeZoneIn + kHelpH), 0.0f, 1.0f);
        }
        if (edgeDir != 0) {
            const float stepMs = kEdgeSlowMs - (kEdgeSlowMs - kEdgeFastMs) * strength;
            edgeScrollMs_ += dtMs;
            while (edgeScrollMs_ >= stepMs) {
                edgeScrollMs_ -= stepMs;
                const int nextScroll = std::clamp(scroll_ + edgeDir, 0, kCount - kVisibleRows);
                if (nextScroll == scroll_) break;
                scroll_ = nextScroll;
                if (focus_ < scroll_) focus_ = scroll_;
                if (focus_ >= scroll_ + kVisibleRows) focus_ = scroll_ + kVisibleRows - 1;
            }
        } else {
            edgeScrollMs_ = 0.0f;
        }
    } else {
        edgeScrollMs_ = 0.0f;
    }
    if (in.pressed(Action::Up) && focus_ > 0) --focus_;
    if (in.pressed(Action::Down) && focus_ + 1 < kCount) ++focus_;
    if (in.pressed(Action::PrevConsole) && focus_ > 0) focus_ = std::max(0, focus_ - kVisibleRows / 2);
    if (in.pressed(Action::NextConsole) && focus_ + 1 < kCount)
        focus_ = std::min(kCount - 1, focus_ + kVisibleRows / 2);
    if (in.pressed(Action::Up) || in.pressed(Action::Down) || in.pressed(Action::PrevConsole) ||
        in.pressed(Action::NextConsole))
        keysSincePointerMove_ = true;
    if (focus_ < scroll_) scroll_ = focus_;
    if (focus_ >= scroll_ + kVisibleRows) scroll_ = focus_ - kVisibleRows + 1;
    scrollAnim_.to(static_cast<float>(scroll_) * kRowH);
    scrollAnim_.update(dtMs);
    // M24: Loslassen und Fokuswechsel brechen das Halten ab.
    if (focus_ != static_cast<int>(SettingRow::ClearCovers) || !in.confirmHeld) holding_ = false;
    if (!holding_) holdMs_ = 0.0f;
    const bool pointerOff = in.pointerValid && hit < 0 && !keysSincePointerMove_;

    if (in.pressed(Action::Back) || in.pressed(Action::Home)) {
        out.pop = true;
        holding_ = false;
        holdMs_ = 0.0f;
        if (dirty()) {
            out.command = AppCommand::SaveSettings;
            saved_ = *live_;
        }
        return;
    }

    const SettingRow row = static_cast<SettingRow>(focus_);
    if (isAction(row)) {
        bool fire = in.pressed(Action::Confirm) && !pointerOff;
        if (row == SettingRow::ClearCovers) {  // M24: nur nach 1 s Halten; Start nur mit frischem Druck
            if (fire && in.confirmHeld) {
                holding_ = true;
                holdMs_ = 0.0f;
                out.sound = UiSound::Move;
                return;
            }
            if (holding_) holdMs_ += dtMs;
            fire = holding_ && holdMs_ >= kHoldConfirmMs;
            if (fire) {
                holding_ = false;
                holdMs_ = 0.0f;
            }
        }
        if (fire) {
            out.console = row == SettingRow::GcGames ? Console::Gc : Console::Wii;
            pendingConsole_ = out.console;
            if (dirty()) {
                out.command = AppCommand::SaveSettings;
                saved_ = *live_;
                pendingAction_ = actionCommand(row);
            } else {
                out.command = actionCommand(row);
                out.pop = true;
            }
            out.sound = UiSound::Confirm;
        }
        return;
    }

    int dir = 0;
    if (in.pressed(Action::Right) || (in.pressed(Action::Confirm) && !pointerOff)) dir = 1;
    else if (in.pressed(Action::Left)) dir = -1;
    if (dir != 0 && settingEnabled(*live_, row)) {
        if (row == SettingRow::ThemePack) stepThemePack(*live_, themePacks_, dir);
        else stepSetting(*live_, row, dir);
        out.command = AppCommand::SettingsChanged;
    }
}

void SettingsScene::draw(const UiContext& ctx, gfx::DrawList& dl) {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    const Rect card = cardRect(ctx);
    gfx::fillRect(dl, s, Rect{0, 0, ctx.width, ctx.height}, t.overlayDim);
    gfx::wiiPanel(dl, s, card, 18.0f, t.bg, t.barBorder);

    const gfx::FontFace& head = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& label = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const gfx::FontFace& value = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const gfx::FontFace& small = ctx.fonts->face(FontSize::Small, FontWeight::Regular);
    gfx::drawTextEllipsis(dl, head, card.x + kPad, card.y + kPadY + head.ascent, card.w - 2 * kPad - 56.0f,
                          tr(Str::Settings), t.text);
    char posBuf[24];
    std::snprintf(posBuf, sizeof posBuf, "%d / %d", focus_ + 1, kCount);
    const float posW = gfx::measureText(small, posBuf);
    gfx::drawText(dl, small, card.x + card.w - kPad - posW, card.y + kPadY + head.ascent, posBuf, t.textMuted);

    const float listTop = card.y + kPadY + kTitleH;
    const float listH = static_cast<float>(kCount < kVisibleRows ? kCount : kVisibleRows) * kRowH;
    const float sb = kCount > kVisibleRows ? kScrollbarW : 0.0f;
    const float rowW = card.w - 2 * kPad - sb;
    const float scrollPx = scrollAnim_.value();

    dl.setClip(Rect{card.x + kPad - 6.0f, listTop, rowW + 12.0f, listH});
    for (int i = 0; i < kCount; ++i) {
        const float y = listTop + static_cast<float>(i) * kRowH - scrollPx;
        if (y + kRowH < listTop || y > listTop + listH) continue;
        const Rect r{card.x + kPad, y, rowW, kRowH};
        const SettingRow row = static_cast<SettingRow>(i);
        const bool enabled = live_ == nullptr || settingEnabled(*live_, row);
        if (i == focus_)
            gfx::wiiButton(dl, s, Rect{r.x - 4, r.y + 1, r.w + 8, r.h - 2}, (r.h - 2) * 0.5f, t.tileFocus, t.barBorder,
                           true, t.accent);
        const float base = r.y + r.h / 2 + (label.ascent - label.descent) / 2;
        const Color fg = enabled ? t.text : t.textMuted;

        std::string v = valueTextFor(row);
        const float vw = v.empty() ? 0.0f : gfx::measureText(value, v);
        float labelMax = r.w - 16 - vw - (vw > 0 ? 12 : 0);
        if (row == SettingRow::Library && restartHintShown()) {
            const std::string_view hint = tr(Str::TakesEffectAfterRestart);
            const float hw = gfx::measureText(small, hint);
            gfx::drawText(dl, small, r.x + r.w - 8 - vw - 10 - hw, base, hint, t.textMuted);
            labelMax -= hw + 10;
        }
        gfx::drawTextEllipsis(dl, label, r.x + 8, base, labelMax > 0 ? labelMax : 0, tr(kLabels[i]),
                              isAction(row) ? t.accent : fg);
        if (!v.empty()) gfx::drawText(dl, value, r.x + r.w - 8 - vw, base, v, fg);
        if (row == SettingRow::ClearCovers && holding_) {  // M24: Fortschritt beim Halten
            const float p = std::min(holdProgress(), 1.0f);
            gfx::fillRect(dl, s, Rect{r.x, r.y + r.h - 3, r.w * p, 2}, t.accent);
        }
    }
    dl.clearClip();

    if (kCount > kVisibleRows) {
        const float trackX = card.x + card.w - kPad - 4.0f;
        const float trackTop = listTop + 4.0f;
        const float trackH = listH - 8.0f;
        const float maxScrollPx = static_cast<float>(kCount - kVisibleRows) * kRowH;
        const float thumbH = std::max(24.0f, trackH * (static_cast<float>(kVisibleRows) / static_cast<float>(kCount)));
        const float frac = maxScrollPx > 0.0f ? std::clamp(scrollPx / maxScrollPx, 0.0f, 1.0f) : 0.0f;
        const float thumbY = trackTop + frac * (trackH - thumbH);
        Color trackCol = t.barBorder;
        trackCol.a = static_cast<u8>(trackCol.a / 2);
        gfx::roundRect(dl, s, Rect{trackX, trackTop, 4.0f, trackH}, 2.0f, trackCol);
        gfx::roundRect(dl, s, Rect{trackX, thumbY, 4.0f, thumbH}, 2.0f, t.accent);
    }

    const float helpBase = card.y + card.h - kPadY - small.descent;
    gfx::drawTextEllipsis(dl, small, card.x + kPad, helpBase, card.w - 2 * kPad, tr(Str::SettingsHelp), t.textMuted);
}

}  // namespace nl::ui

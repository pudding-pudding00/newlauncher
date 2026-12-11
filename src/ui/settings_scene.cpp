#include "ui/settings_scene.hpp"

#include <algorithm>
#include <cstdio>
#include <span>
#include <string>

#include "gfx/text.hpp"
#include "ui/icons.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {
using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kHubCardW = 568.0f, kCatCardW = 548.0f;
constexpr float kPad = 20.0f, kPadY = 14.0f, kTitleH = 38.0f, kRowH = 30.0f, kHelpH = 22.0f;
constexpr float kTileGapX = 12.0f, kTileGapY = 12.0f, kTileH = 112.0f;
constexpr float kScrollbarW = 10.0f;
constexpr float kEdgeZoneIn = 34.0f, kEdgeOvershootX = 48.0f, kEdgeOvershootY = 44.0f;
constexpr float kEdgeSlowMs = 180.0f, kEdgeFastMs = 95.0f;

const Str kLabels[SettingsScene::kCount] = {
    Str::Language, Str::Appearance, Str::DarkFrom,      Str::DarkTo, Str::ThemePack,  Str::Music,       Str::Volume,
    Str::Sounds,   Str::Banners, Str::GridView, Str::LibraryDevice, Str::SortOrder, Str::ShowHidden, Str::CoverRegion, Str::CoverAuto, Str::CoverStorage, Str::Rescan, Str::FetchCovers, Str::ClearCovers, Str::VcMapTitle,
    Str::Emulators, Str::HomebrewAppsSetting, Str::WiiGames, Str::GcGames, Str::AutoSaveBackup, Str::BackupAllSaves, Str::Cloud, Str::Parental, Str::WiiloadSetting, Str::RemoteSetting, Str::TransferSetting, Str::WadManagerSetting, Str::Setup, Str::SysInfo, Str::About, Str::SelfUpdate, Str::RestartSelf,
};

struct CategoryMeta {
    Str title;
    Str subtitle;
    Color accent;
};

constexpr CategoryMeta kCatMeta[SettingsScene::kCategoryCount] = {
    {Str::SetCatAppearance, Str::SetCatAppearanceSub, Color{36, 168, 236, 255}},
    {Str::SetCatLibrary, Str::SetCatLibrarySub, Color{48, 178, 124, 255}},
    {Str::SetCatGames, Str::SetCatGamesSub, Color{134, 102, 235, 255}},
    {Str::SetCatSaves, Str::SetCatSavesSub, Color{234, 148, 42, 255}},
    {Str::SetCatNetwork, Str::SetCatNetworkSub, Color{34, 178, 198, 255}},
    {Str::SetCatSystem, Str::SetCatSystemSub, Color{216, 86, 98, 255}},
};

bool contains(Rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

bool sameSettings(const Config& a, const Config& b) {
    return a.language == b.language && a.library == b.library && a.libraryRules.sources == b.libraryRules.sources &&
           a.usbTimeoutSec == b.usbTimeoutSec &&
           a.themeMode == b.themeMode && a.themePack == b.themePack && a.darkFromMin == b.darkFromMin && a.darkToMin == b.darkToMin &&
           a.music == b.music && a.musicVolume == b.musicVolume && a.sounds == b.sounds &&
           a.banners == b.banners && a.gridDensity == b.gridDensity &&
           a.coverRegion == b.coverRegion && a.coverAuto == b.coverAuto && a.coverStorage == b.coverStorage &&
           a.autoSaveBackup == b.autoSaveBackup &&
           a.sortOrder == b.sortOrder && a.showHidden == b.showHidden &&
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
        case SettingRow::GridView: {
            constexpr Str kViews[] = {Str::GridViewCompact, Str::GridViewNormal, Str::GridViewLarge, Str::GridViewList};
            return tr(kViews[static_cast<int>(c.gridDensity) & 3]);
        }
        case SettingRow::ShowHidden: return tr(c.showHidden ? Str::On : Str::Off);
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
    activeCategory_.reset();
    tileFocus_ = 0;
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

void SettingsScene::openCategory(SettingCategory c) {
    activeCategory_ = c;
    tileFocus_ = static_cast<int>(c);
    focus_ = 0;
    scroll_ = 0;
    scrollAnim_.snap(0.0f);
    edgeScrollMs_ = 0.0f;
    holding_ = false;
    holdMs_ = 0.0f;
}

void SettingsScene::closeCategory() {
    activeCategory_.reset();
    focus_ = 0;
    scroll_ = 0;
    scrollAnim_.snap(0.0f);
    edgeScrollMs_ = 0.0f;
    holding_ = false;
    holdMs_ = 0.0f;
}

std::optional<SettingRow> SettingsScene::focusedRow() const {
    if (!activeCategory_) return std::nullopt;
    const auto rows = categoryRows(*activeCategory_);
    if (focus_ < 0 || focus_ >= static_cast<int>(rows.size())) return std::nullopt;
    return rows[static_cast<std::size_t>(focus_)];
}

bool SettingsScene::dirty() const { return live_ != nullptr && !sameSettings(*live_, saved_); }

Rect SettingsScene::cardRect(const UiContext& ctx) const {
    if (!activeCategory_) {
        const float w = std::min(ctx.width - 48.0f, kHubCardW);
        const float gridH = static_cast<float>(kTileRows) * kTileH + static_cast<float>(kTileRows - 1) * kTileGapY;
        const float h = kPadY + kTitleH + gridH + 14.0f + kHelpH + kPadY;
        return Rect{(ctx.width - w) / 2, (ctx.height - h) / 2, w, h};
    }
    const auto rows = categoryRows(*activeCategory_);
    const int rowCount = static_cast<int>(rows.size());
    const int vis = std::max(5, std::min(rowCount, kVisibleRows));
    const float w = std::min(ctx.width - 56.0f, kCatCardW);
    const float h = kPadY + kTitleH + static_cast<float>(vis) * kRowH + 10.0f + kHelpH + kPadY;
    return Rect{(ctx.width - w) / 2, (ctx.height - h) / 2, w, h};
}

Rect SettingsScene::backButtonRect(const UiContext& ctx) const {
    const Rect c = cardRect(ctx);
    return Rect{c.x + kPad, c.y + kPadY + 2.0f, 34.0f, 28.0f};
}

Rect SettingsScene::tileRect(const UiContext& ctx, int tileIndex) const {
    const Rect c = cardRect(ctx);
    const float gridW = c.w - 2 * kPad;
    const float tileW = (gridW - static_cast<float>(kTileCols - 1) * kTileGapX) / static_cast<float>(kTileCols);
    const int col = tileIndex % kTileCols;
    const int row = tileIndex / kTileCols;
    const float x = c.x + kPad + static_cast<float>(col) * (tileW + kTileGapX);
    const float y = c.y + kPadY + kTitleH + static_cast<float>(row) * (kTileH + kTileGapY);
    return Rect{x, y, tileW, kTileH};
}

Rect SettingsScene::rowRect(const UiContext& ctx, int rowInCategory) const {
    const Rect c = cardRect(ctx);
    const int rowCount = activeCategory_ ? static_cast<int>(categoryRows(*activeCategory_).size()) : 0;
    const float sb = rowCount > kVisibleRows ? kScrollbarW : 0.0f;
    return Rect{c.x + kPad, c.y + kPadY + kTitleH + static_cast<float>(rowInCategory - scroll_) * kRowH,
                c.w - 2 * kPad - sb, kRowH};
}

int SettingsScene::hitTestTile(const UiContext& ctx, float x, float y) const {
    for (int i = 0; i < kCategoryCount; ++i)
        if (contains(tileRect(ctx, i), x, y)) return i;
    return -1;
}

int SettingsScene::hitTestRow(const UiContext& ctx, float x, float y) const {
    if (!activeCategory_) return -1;
    const int rowCount = static_cast<int>(categoryRows(*activeCategory_).size());
    for (int i = scroll_; i < rowCount && i < scroll_ + kVisibleRows; ++i)
        if (contains(rowRect(ctx, i), x, y)) return i;
    return -1;
}

void SettingsScene::update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) {
    if (pendingAction_ != AppCommand::None) {  // SaveSettings lief im letzten Frame, der Klang auch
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

    auto closeScene = [&]() {
        out.pop = true;
        holding_ = false;
        holdMs_ = 0.0f;
        if (dirty()) {
            out.command = AppCommand::SaveSettings;
            saved_ = *live_;
        }
    };

    // --- Mode 1: Category Tile Hub ---
    if (!activeCategory_) {
        FocusSound sound(out, tileFocus_);
        const int hit = in.pointerValid ? hitTestTile(ctx, in.pointerX, in.pointerY) : -1;
        if (in.pointerValid && in.pointerMoved) {
            if (hit >= 0) tileFocus_ = hit;
            keysSincePointerMove_ = false;
        }
        const int col = tileFocus_ % kTileCols;
        const int row = tileFocus_ / kTileCols;
        if (in.pressed(Action::Left) && col > 0) --tileFocus_;
        if (in.pressed(Action::Right) && col + 1 < kTileCols && tileFocus_ + 1 < kCategoryCount) ++tileFocus_;
        if (in.pressed(Action::Up) && row > 0) tileFocus_ -= kTileCols;
        if (in.pressed(Action::Down) && tileFocus_ + kTileCols < kCategoryCount) tileFocus_ += kTileCols;
        if (in.pressed(Action::Left) || in.pressed(Action::Right) || in.pressed(Action::Up) || in.pressed(Action::Down))
            keysSincePointerMove_ = true;

        if (in.pressed(Action::Back) || in.pressed(Action::Home)) {
            closeScene();
            return;
        }
        const bool pointerOff = in.pointerValid && hit < 0 && !keysSincePointerMove_;
        if (in.pressed(Action::Confirm) && !pointerOff) {
            openCategory(static_cast<SettingCategory>(tileFocus_));
            out.sound = UiSound::Confirm;
        }
        return;
    }

    // --- Mode 2: Category Detail View ---
    FocusSound sound(out, focus_);
    const auto rows = categoryRows(*activeCategory_);
    const int rowCount = static_cast<int>(rows.size());
    const int hit = in.pointerValid ? hitTestRow(ctx, in.pointerX, in.pointerY) : -1;
    const bool hitBack = in.pointerValid && contains(backButtonRect(ctx), in.pointerX, in.pointerY);
    if (in.pointerValid && in.pointerMoved) {
        if (hit >= 0) focus_ = hit;
        keysSincePointerMove_ = false;
    }

    if (in.pointerValid && rowCount > kVisibleRows) {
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
                   scroll_ + kVisibleRows < rowCount) {
            edgeDir = 1;
            strength = std::clamp((in.pointerY - (listBot - kEdgeZoneIn)) / (kEdgeZoneIn + kHelpH), 0.0f, 1.0f);
        }
        if (edgeDir != 0) {
            const float stepMs = kEdgeSlowMs - (kEdgeSlowMs - kEdgeFastMs) * strength;
            edgeScrollMs_ += dtMs;
            while (edgeScrollMs_ >= stepMs) {
                edgeScrollMs_ -= stepMs;
                const int nextScroll = std::clamp(scroll_ + edgeDir, 0, rowCount - kVisibleRows);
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

    if (in.pressed(Action::PrevConsole)) {
        const int prev = (static_cast<int>(*activeCategory_) + kCategoryCount - 1) % kCategoryCount;
        openCategory(static_cast<SettingCategory>(prev));
        keysSincePointerMove_ = true;
        out.sound = UiSound::Move;
        return;
    }
    if (in.pressed(Action::NextConsole)) {
        const int next = (static_cast<int>(*activeCategory_) + 1) % kCategoryCount;
        openCategory(static_cast<SettingCategory>(next));
        keysSincePointerMove_ = true;
        out.sound = UiSound::Move;
        return;
    }
    if (in.pressed(Action::Up) && focus_ > 0) --focus_;
    if (in.pressed(Action::Down) && focus_ + 1 < rowCount) ++focus_;
    if (in.pressed(Action::Up) || in.pressed(Action::Down)) keysSincePointerMove_ = true;
    if (focus_ < scroll_) scroll_ = focus_;
    if (focus_ >= scroll_ + kVisibleRows) scroll_ = focus_ - kVisibleRows + 1;
    scrollAnim_.to(static_cast<float>(scroll_) * kRowH);
    scrollAnim_.update(dtMs);

    const SettingRow row = rows[static_cast<std::size_t>(focus_)];
    // M24: Loslassen und Fokuswechsel brechen das Halten ab.
    if (row != SettingRow::ClearCovers || !in.confirmHeld) holding_ = false;
    if (!holding_) holdMs_ = 0.0f;

    if (in.pressed(Action::Home)) {
        closeScene();
        return;
    }
    if (in.pressed(Action::Back) || (in.pressed(Action::Confirm) && hitBack)) {
        closeCategory();
        out.sound = UiSound::Back;
        return;
    }

    const bool pointerOff = in.pointerValid && hit < 0 && !keysSincePointerMove_;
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

    // --- Mode 1: Category Tile Hub ---
    if (!activeCategory_) {
        gfx::drawTextEllipsis(dl, head, card.x + kPad, card.y + kPadY + head.ascent, card.w - 2 * kPad,
                              tr(Str::Settings), t.text);

        for (int i = 0; i < kCategoryCount; ++i) {
            const Rect r = tileRect(ctx, i);
            const bool focused = i == tileFocus_;
            const CategoryMeta& m = kCatMeta[i];
            const auto cat = static_cast<SettingCategory>(i);
            const int count = static_cast<int>(categoryRows(cat).size());

            gfx::wiiButton(dl, s, r, 14.0f, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);

            // Glossy colored Wii orb with procedural category icon top-left
            const float orbCx = r.x + 26.0f, orbCy = r.y + 24.0f;
            gfx::wiiCircleButton(dl, s, orbCx, orbCy, 15.0f, m.accent, t.barBorder, false, m.accent);
            drawIconSettingsCategory(dl, s, i, orbCx, orbCy, Color{255, 255, 255, 255}, m.accent);

            // Item count pill top-right
            char cntBuf[12];
            std::snprintf(cntBuf, sizeof cntBuf, "%d", count);
            const float cw = gfx::measureText(small, cntBuf);
            const Rect cntPill{r.x + r.w - 12.0f - (cw + 12.0f), orbCy - 9.0f, cw + 12.0f, 18.0f};
            gfx::roundRect(dl, s, cntPill, 9.0f, focused ? t.accentSoft : t.bg);
            gfx::drawText(dl, small, cntPill.x + 6.0f, cntPill.y + cntPill.h / 2.0f + (small.ascent - small.descent) / 2.0f,
                          cntBuf, focused ? t.accentSoftText : t.textMuted);

            // Category title
            const float titleY = r.y + 47.0f + value.ascent;
            gfx::drawTextEllipsis(dl, value, r.x + 12.0f, titleY, r.w - 24.0f, tr(m.title), t.text);

            // Subtitle (up to 2 lines)
            const std::string_view sub = tr(m.subtitle);
            gfx::Line lines[2];
            const int nLines = gfx::wrapText(small, sub, r.w - 24.0f, std::span<gfx::Line>(lines, 2));
            float subY = titleY + value.descent + 5.0f + small.ascent;
            for (int li = 0; li < nLines; ++li) {
                gfx::drawTextEllipsis(dl, small, r.x + 12.0f, subY, r.w - 24.0f,
                                      sub.substr(lines[li].start, lines[li].length), t.text2);
                subY += small.lineHeight;
            }
        }

        const float helpBase = card.y + card.h - kPadY - small.descent;
        gfx::drawTextEllipsis(dl, small, card.x + kPad, helpBase, card.w - 2 * kPad, tr(Str::SettingsHubHelp),
                              t.textMuted);
        return;
    }

    // --- Mode 2: Category Detail View ---
    const int catIdx = static_cast<int>(*activeCategory_);
    const CategoryMeta& m = kCatMeta[catIdx];
    const auto rows = categoryRows(*activeCategory_);
    const int rowCount = static_cast<int>(rows.size());

    // Back pill button with crisp chevron
    const Rect backR = backButtonRect(ctx);
    gfx::wiiButton(dl, s, backR, 14.0f, t.tile, t.barBorder, false, t.accent);
    drawIconBack(dl, s, backR.x + backR.w / 2.0f, backR.y + backR.h / 2.0f, t.text);

    // Category title
    const float titleX = backR.x + backR.w + 12.0f;
    gfx::drawTextEllipsis(dl, head, titleX, card.y + kPadY + head.ascent, card.x + card.w - kPad - titleX - 64.0f,
                          tr(m.title), t.text);

    char posBuf[24];
    std::snprintf(posBuf, sizeof posBuf, "%d / %d", catIdx + 1, kCategoryCount);
    const float posW = gfx::measureText(small, posBuf);
    gfx::drawText(dl, small, card.x + card.w - kPad - posW, card.y + kPadY + head.ascent, posBuf, t.textMuted);

    const float listTop = card.y + kPadY + kTitleH;
    const int vis = std::min(rowCount, kVisibleRows);
    const float listH = static_cast<float>(vis) * kRowH;
    const float sb = rowCount > kVisibleRows ? kScrollbarW : 0.0f;
    const float rowW = card.w - 2 * kPad - sb;
    const float scrollPx = scrollAnim_.value();

    dl.setClip(Rect{card.x + kPad - 6.0f, listTop, rowW + 12.0f, listH});
    for (int i = 0; i < rowCount; ++i) {
        const float y = listTop + static_cast<float>(i) * kRowH - scrollPx;
        if (y + kRowH < listTop || y > listTop + listH) continue;
        const Rect r{card.x + kPad, y, rowW, kRowH};
        const SettingRow row = rows[static_cast<std::size_t>(i)];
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
        gfx::drawTextEllipsis(dl, label, r.x + 8, base, labelMax > 0 ? labelMax : 0,
                              tr(kLabels[static_cast<int>(row)]), isAction(row) ? t.accent : fg);
        if (!v.empty()) gfx::drawText(dl, value, r.x + r.w - 8 - vw, base, v, fg);
        if (row == SettingRow::ClearCovers && holding_) {  // M24: Fortschritt beim Halten
            const float p = std::min(holdProgress(), 1.0f);
            gfx::fillRect(dl, s, Rect{r.x, r.y + r.h - 3, r.w * p, 2}, t.accent);
        }
    }
    dl.clearClip();

    if (rowCount > kVisibleRows) {
        const float trackX = card.x + card.w - kPad - 4.0f;
        const float trackTop = listTop + 4.0f;
        const float trackH = listH - 8.0f;
        const float maxScrollPx = static_cast<float>(rowCount - kVisibleRows) * kRowH;
        const float thumbH = std::max(24.0f, trackH * (static_cast<float>(kVisibleRows) / static_cast<float>(rowCount)));
        const float frac = maxScrollPx > 0.0f ? std::clamp(scrollPx / maxScrollPx, 0.0f, 1.0f) : 0.0f;
        const float thumbY = trackTop + frac * (trackH - thumbH);
        Color trackCol = t.barBorder;
        trackCol.a = static_cast<u8>(trackCol.a / 2);
        gfx::roundRect(dl, s, Rect{trackX, trackTop, 4.0f, trackH}, 2.0f, trackCol);
        gfx::roundRect(dl, s, Rect{trackX, thumbY, 4.0f, thumbH}, 2.0f, t.accent);
    }

    const float helpBase = card.y + card.h - kPadY - small.descent;
    gfx::drawTextEllipsis(dl, small, card.x + kPad, helpBase, card.w - 2 * kPad, tr(Str::SettingsCatHelp), t.textMuted);
}

}  // namespace nl::ui

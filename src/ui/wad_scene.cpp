#include "ui/wad_scene.hpp"

#include <algorithm>
#include <cstdio>

#include "gfx/text.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {

using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kCardW = 560.0f;
constexpr float kCardH = 380.0f;
constexpr float kPad = 18.0f;
constexpr float kRowH = 26.0f;

}  // namespace

void WadScene::open(WadView view) {
    view_ = std::move(view);
    selected_ = view_.items.empty() ? -1 : 0;
    scroll_ = 0;
}

void WadScene::setView(WadView view) {
    view_ = std::move(view);
    clampSelection();
}

void WadScene::setProgress(bool busy, float progress, std::string status) {
    view_.busy = busy;
    view_.progress = std::clamp(progress, 0.0f, 1.0f);
    view_.status = std::move(status);
}

const WadListItem* WadScene::selectedItem() const {
    if (selected_ < 0 || static_cast<std::size_t>(selected_) >= view_.items.size()) return nullptr;
    return &view_.items[static_cast<std::size_t>(selected_)];
}

void WadScene::clampSelection() {
    const int n = static_cast<int>(view_.items.size());
    if (n == 0) {
        selected_ = -1;
        scroll_ = 0;
        return;
    }
    if (selected_ < 0) selected_ = 0;
    if (selected_ >= n) selected_ = n - 1;
    if (selected_ < scroll_) scroll_ = selected_;
    if (selected_ >= scroll_ + kVisibleRows) scroll_ = selected_ - kVisibleRows + 1;
    if (scroll_ < 0) scroll_ = 0;
}

Rect WadScene::cardRect(const UiContext& ctx) const {
    const float w = std::min(kCardW, ctx.width - 40.0f);
    const float h = std::min(kCardH, ctx.height - 40.0f);
    return Rect{(ctx.width - w) * 0.5f, (ctx.height - h) * 0.5f, w, h};
}

void WadScene::update(const UiContext&, const InputFrame& in, float, SceneRequests& out) {
    if (view_.busy) return;  // lock all inputs while writing to EmuNAND/SysNAND

    if (in.pressed(Action::Back)) {
        out.pop = true;
        out.sound = UiSound::Back;
        return;
    }

    if (in.pressed(Action::Favorite)) {
        view_.target = (view_.target == WadTarget::EmuNand) ? WadTarget::SysNand : WadTarget::EmuNand;
        selected_ = 0;
        scroll_ = 0;
        out.command = AppCommand::WadRefresh;
        out.sound = UiSound::Move;
        return;
    }

    if (in.pressed(Action::Search)) {
        out.command = AppCommand::WadActionBackup;
        out.sound = UiSound::Confirm;
        return;
    }

    if (in.pressed(Action::Left) || in.pressed(Action::Right)) {
        view_.mode = (view_.mode == WadMode::Install) ? WadMode::Installed : WadMode::Install;
        selected_ = 0;
        scroll_ = 0;
        out.command = AppCommand::WadRefresh;
        out.sound = UiSound::Move;
        return;
    }

    const int n = static_cast<int>(view_.items.size());
    const int before = selected_;
    if (n > 0) {
        if (in.pressed(Action::Up) && selected_ > 0) --selected_;
        if (in.pressed(Action::Down) && selected_ + 1 < n) ++selected_;
        clampSelection();
    }
    if (selected_ != before) {
        out.sound = UiSound::Move;
        return;
    }

    if (in.pressed(Action::Confirm) && selectedItem() != nullptr) {
        out.command = (view_.mode == WadMode::Install) ? AppCommand::WadActionInstall : AppCommand::WadActionUninstall;
        out.sound = UiSound::Confirm;
    }
}

void WadScene::draw(const UiContext& ctx, gfx::DrawList& dl) {
    if (ctx.theme == nullptr || ctx.fonts == nullptr || ctx.shapes == nullptr) return;
    const Theme& t = *ctx.theme;
    const Rect card = cardRect(ctx);
    const float textW = card.w - 2.0f * kPad;

    gfx::fillRect(dl, *ctx.shapes, Rect{0, 0, ctx.width, ctx.height}, t.overlayDim);
    gfx::wiiPanel(dl, *ctx.shapes, card, 18.0f, t.bg, t.barBorder);

    const gfx::FontFace& titleFont = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& bodyFont = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const gfx::FontFace& smallFont = ctx.fonts->face(FontSize::Small, FontWeight::Regular);

    // Header: title + target pill.
    float y = card.y + kPad;
    gfx::drawTextEllipsis(dl, titleFont, card.x + kPad, y + titleFont.ascent, textW * 0.55f, tr(Str::WadTitle), t.text);

    const char* targetLabel = tr(view_.target == WadTarget::SysNand ? Str::WadTargetSys : Str::WadTargetEmu);
    const float pillW = 165.0f;
    const Rect pill{card.x + card.w - kPad - pillW, y, pillW, 24.0f};
    const Color pillBg = view_.target == WadTarget::SysNand ? t.danger : t.tile;
    const Color pillFg = view_.target == WadTarget::SysNand ? t.onAccent : t.text;
    gfx::wiiButton(dl, *ctx.shapes, pill, 12.0f, pillBg, t.barBorder, false, t.accent);
    gfx::drawTextEllipsis(dl, smallFont, pill.x + 10.0f, pill.y + 5.0f + smallFont.ascent, pill.w - 20.0f, targetLabel,
                          pillFg);

    // Mode tabs + target info subtitle.
    y += 32.0f;
    const float tabW = (textW - 10.0f) * 0.5f;
    for (int i = 0; i < 2; ++i) {
        const bool active = (i == 0 && view_.mode == WadMode::Install) || (i == 1 && view_.mode == WadMode::Installed);
        const Rect tab{card.x + kPad + static_cast<float>(i) * (tabW + 10.0f), y, tabW, 24.0f};
        gfx::wiiButton(dl, *ctx.shapes, tab, 12.0f, active ? t.accent : t.tile, t.barBorder, false, t.accent);
        const char* tabText = tr(i == 0 ? Str::WadTabInstall : Str::WadTabInstalled);
        gfx::drawTextEllipsis(dl, smallFont, tab.x + 10.0f, tab.y + 5.0f + smallFont.ascent, tab.w - 20.0f, tabText,
                              active ? t.onAccent : t.textMuted);
    }

    y += 30.0f;
    if (!view_.targetInfo.empty()) {
        gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, y + smallFont.ascent, textW, view_.targetInfo, t.textMuted);
    }

    // List box.
    y += 20.0f;
    const float listH = static_cast<float>(kVisibleRows) * kRowH + 8.0f;
    const Rect listRect{card.x + kPad, y, textW, listH};
    gfx::roundRect(dl, *ctx.shapes, Rect{listRect.x - 1.0f, listRect.y - 1.0f, listRect.w + 2.0f, listRect.h + 2.0f},
                   11.0f, t.barBorder);
    gfx::roundRect(dl, *ctx.shapes, listRect, 10.0f, t.tile);

    if (view_.items.empty()) {
        const Str emptyStr = (view_.target == WadTarget::EmuNand && !view_.emuNandReady && view_.mode == WadMode::Installed)
                                 ? Str::WadEmuNotConfigured
                             : (view_.mode == WadMode::Install) ? Str::WadEmptyFiles
                                                                : Str::WadEmptyTitles;
        gfx::drawTextEllipsis(dl, bodyFont, listRect.x + 12.0f, listRect.y + 18.0f + bodyFont.ascent, listRect.w - 24.0f,
                              tr(emptyStr), t.textMuted);
    } else {
        const int end = std::min<int>(static_cast<int>(view_.items.size()), scroll_ + kVisibleRows);
        for (int i = scroll_; i < end; ++i) {
            const WadListItem& it = view_.items[static_cast<std::size_t>(i)];
            const float ry = listRect.y + 4.0f + static_cast<float>(i - scroll_) * kRowH;
            const Rect row{listRect.x + 4.0f, ry, listRect.w - 8.0f, kRowH - 2.0f};
            const bool focused = (i == selected_);
            if (focused) gfx::wiiButton(dl, *ctx.shapes, row, row.h * 0.5f, t.accent, t.barBorder, true, t.accent);
            const Color fg = focused ? t.onAccent : t.text;
            const Color sub = focused ? t.onAccent : t.textMuted;

            const float leftW = row.w * 0.62f;
            gfx::drawTextEllipsis(dl, bodyFont, row.x + 8.0f, row.y + 4.0f + bodyFont.ascent, leftW - 12.0f, it.label,
                                  fg);
            if (!it.detail.empty()) {
                gfx::drawTextEllipsis(dl, smallFont, row.x + leftW, row.y + 6.0f + smallFont.ascent, row.w - leftW - 8.0f,
                                      it.detail, sub);
            }
        }
    }

    // Progress bar / status line.
    const float statusY = listRect.y + listRect.h + 10.0f;
    if (view_.busy) {
        const Rect barBg{card.x + kPad, statusY, textW, 10.0f};
        gfx::wiiProgressBar(dl, *ctx.shapes, barBg, view_.progress, t.accentSoft, t.accent, t.barBorder);
        const std::string& msg = view_.status.empty() ? std::string(tr(Str::WadBusy)) : view_.status;
        gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, statusY + 16.0f + smallFont.ascent, textW, msg, t.accent);
    } else if (!view_.status.empty()) {
        gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, statusY + 6.0f + smallFont.ascent, textW, view_.status,
                              t.accent);
    }

    // Footer help.
    gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, card.y + card.h - 14.0f, textW,
                          tr(view_.busy ? Str::WadBusy : Str::WadHelp), t.textMuted);
}

}  // namespace nl::ui

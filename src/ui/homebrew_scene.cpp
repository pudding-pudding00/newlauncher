#include "ui/homebrew_scene.hpp"

#include <algorithm>
#include <cstdio>

#include "gfx/text.hpp"
#include "ui/icons.hpp"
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

bool contains(Rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

std::string deviceBadge(const HomebrewApp& app) {
    std::string dev;
    if (app.device == "sd:" || app.device == "SD:") dev = "SD";
    else if (app.device == "usb:" || app.device == "USB:") dev = "USB";
    else dev = app.device;

    std::string detail;
    if (!app.version.empty()) {
        detail = app.version;
        if (!dev.empty()) detail += " · " + dev;
    } else {
        detail = dev;
    }
    if (app.isElf) detail += " · ELF";
    return detail;
}

}  // namespace

void HomebrewScene::open(std::vector<HomebrewApp> apps) {
    apps_ = std::move(apps);
    status_.clear();
    selected_ = apps_.empty() ? -1 : 0;
    scroll_ = 0;
    keysSincePointerMove_ = false;
    popup_ = Popup::None;
    popupFocus_ = 0;
}

const HomebrewApp* HomebrewScene::selectedApp() const {
    if (selected_ < 0 || static_cast<std::size_t>(selected_) >= apps_.size()) return nullptr;
    return &apps_[static_cast<std::size_t>(selected_)];
}

void HomebrewScene::clampSelection() {
    const int n = static_cast<int>(apps_.size());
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

Rect HomebrewScene::cardRect(const UiContext& ctx) const {
    const float w = std::min(kCardW, ctx.width - 40.0f);
    const float h = std::min(kCardH, ctx.height - 40.0f);
    return Rect{(ctx.width - w) * 0.5f, (ctx.height - h) * 0.5f, w, h};
}

Rect HomebrewScene::listRect(const UiContext& ctx) const {
    const Rect card = cardRect(ctx);
    const float textW = card.w - 2.0f * kPad;
    const float listH = static_cast<float>(kVisibleRows) * kRowH + 8.0f;
    return Rect{card.x + kPad, card.y + kPad + 34.0f, textW, listH};
}

Rect HomebrewScene::rowRect(const UiContext& ctx, int row) const {
    const Rect lr = listRect(ctx);
    const float ry = lr.y + 4.0f + static_cast<float>(row - scroll_) * kRowH;
    return Rect{lr.x + 4.0f, ry, lr.w - 8.0f, kRowH - 2.0f};
}

int HomebrewScene::hitTest(const UiContext& ctx, float x, float y) const {
    const int end = std::min<int>(static_cast<int>(apps_.size()), scroll_ + kVisibleRows);
    for (int i = scroll_; i < end; ++i) {
        if (contains(rowRect(ctx, i), x, y)) return i;
    }
    return -1;
}

Rect HomebrewScene::popupCardRect(const UiContext& ctx) const {
    const float w = std::min(430.0f, ctx.width - 64.0f);
    const float h = popup_ == Popup::ConfirmUninstall ? 196.0f : 172.0f;
    return Rect{(ctx.width - w) * 0.5f, (ctx.height - h) * 0.5f, w, h};
}

Rect HomebrewScene::popupButtonRect(const UiContext& ctx, int index) const {
    const Rect pc = popupCardRect(ctx);
    constexpr float kBtnGap = 14.0f;
    constexpr float kBtnH = 40.0f;
    const float btnW = (pc.w - 2.0f * kPad - kBtnGap) * 0.5f;
    const float y = pc.y + pc.h - kPad - kBtnH;
    return Rect{pc.x + kPad + static_cast<float>(index) * (btnW + kBtnGap), y, btnW, kBtnH};
}

int HomebrewScene::hitTestPopupButton(const UiContext& ctx, float x, float y) const {
    for (int i = 0; i < 2; ++i) {
        if (contains(popupButtonRect(ctx, i), x, y)) return i;
    }
    return -1;
}

void HomebrewScene::updatePopup(const UiContext& ctx, const InputFrame& in, SceneRequests& out) {
    if (selectedApp() == nullptr) {
        popup_ = Popup::None;
        return;
    }
    if (in.pressed(Action::Back)) {
        popup_ = Popup::None;
        out.sound = UiSound::Back;
        return;
    }

    const int before = popupFocus_;
    if (in.pointerMoved) keysSincePointerMove_ = false;
    if (in.pressed(Action::Left) && popupFocus_ > 0) {
        popupFocus_ = 0;
        keysSincePointerMove_ = true;
    }
    if (in.pressed(Action::Right) && popupFocus_ < 1) {
        popupFocus_ = 1;
        keysSincePointerMove_ = true;
    }
    int hit = -1;
    if (in.pointerValid) {
        hit = hitTestPopupButton(ctx, in.pointerX, in.pointerY);
        if (!keysSincePointerMove_ && hit >= 0) popupFocus_ = hit;
    }
    if (popupFocus_ != before) {
        out.sound = UiSound::Move;
        return;
    }

    const bool pointerOff = in.pointerValid && !keysSincePointerMove_ && hit < 0;
    if (in.pressed(Action::Confirm) && !pointerOff) {
        if (popup_ == Popup::Action) {
            if (popupFocus_ == 0) {
                popup_ = Popup::None;
                out.command = AppCommand::LaunchHomebrew;
                out.sound = UiSound::Confirm;
            } else {
                popup_ = Popup::ConfirmUninstall;
                popupFocus_ = 0;  // safe default: Cancel
                keysSincePointerMove_ = true;
                out.sound = UiSound::Open;
            }
        } else if (popup_ == Popup::ConfirmUninstall) {
            if (popupFocus_ == 0) {
                popup_ = Popup::None;
                out.sound = UiSound::Back;
            } else {
                popup_ = Popup::None;
                out.command = AppCommand::UninstallHomebrew;
                out.sound = UiSound::Confirm;
            }
        }
    }
}

void HomebrewScene::update(const UiContext& ctx, const InputFrame& in, float, SceneRequests& out) {
    if (popup_ != Popup::None) {
        updatePopup(ctx, in, out);
        return;
    }
    if (in.pressed(Action::Back)) {
        out.pop = true;
        out.sound = UiSound::Back;
        return;
    }

    const int n = static_cast<int>(apps_.size());
    if (n == 0) return;

    const int before = selected_;
    if (in.pointerMoved) keysSincePointerMove_ = false;
    if (in.pressed(Action::Up) && selected_ > 0) {
        --selected_;
        keysSincePointerMove_ = true;
    }
    if (in.pressed(Action::Down) && selected_ + 1 < n) {
        ++selected_;
        keysSincePointerMove_ = true;
    }
    if (in.pressed(Action::PrevConsole) && selected_ > 0) {
        selected_ = std::max(0, selected_ - kVisibleRows);
        keysSincePointerMove_ = true;
    }
    if (in.pressed(Action::NextConsole) && selected_ + 1 < n) {
        selected_ = std::min(n - 1, selected_ + kVisibleRows);
        keysSincePointerMove_ = true;
    }
    if (in.pointerValid && !keysSincePointerMove_) {
        const int hit = hitTest(ctx, in.pointerX, in.pointerY);
        if (hit >= 0) selected_ = hit;
    }
    clampSelection();

    if (selected_ != before) {
        status_.clear();
        out.sound = UiSound::Move;
        return;
    }

    if (in.pressed(Action::Confirm) && selectedApp() != nullptr) {
        if (!in.pointerValid || keysSincePointerMove_ || hitTest(ctx, in.pointerX, in.pointerY) == selected_) {
            popup_ = Popup::Action;
            popupFocus_ = 0;  // default to Launch
            keysSincePointerMove_ = true;
            out.sound = UiSound::Open;
        }
    }
}

void HomebrewScene::drawPopup(const UiContext& ctx, gfx::DrawList& dl) const {
    const HomebrewApp* sel = selectedApp();
    if (sel == nullptr) return;
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    const Rect pc = popupCardRect(ctx);
    const float textW = pc.w - 2.0f * kPad;

    gfx::fillRect(dl, s, Rect{0, 0, ctx.width, ctx.height}, t.overlayDim);
    gfx::wiiPanel(dl, s, pc, 18.0f, t.bg, t.barBorder);

    const gfx::FontFace& titleFont = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& bodyFont = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const gfx::FontFace& btnFont = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    const gfx::FontFace& smallFont = ctx.fonts->face(FontSize::Small, FontWeight::Regular);

    if (popup_ == Popup::Action) {
        gfx::drawTextEllipsis(dl, titleFont, pc.x + kPad, pc.y + kPad + titleFont.ascent, textW, sel->name, t.text);
        const std::string detail = deviceBadge(*sel);
        if (!detail.empty()) {
            gfx::drawTextEllipsis(dl, smallFont, pc.x + kPad, pc.y + kPad + titleFont.lineHeight + 4.0f + smallFont.ascent,
                                  textW, detail, t.text2);
        }
        gfx::drawTextEllipsis(dl, smallFont, pc.x + kPad,
                              pc.y + kPad + titleFont.lineHeight + smallFont.lineHeight + 8.0f + smallFont.ascent, textW,
                              sel->dolPath, t.textMuted);

        const char* labels[2] = {tr(Str::HomebrewActionLaunch), tr(Str::HomebrewActionUninstall)};
        for (int i = 0; i < 2; ++i) {
            const Rect r = popupButtonRect(ctx, i);
            const bool focused = (popupFocus_ == i);
            const Color bg = focused ? (i == 1 ? t.danger : t.accent) : (i == 0 ? t.accentSoft : t.tile);
            const Color fg = focused ? t.onAccent : (i == 0 ? t.accentSoftText : t.text);
            const Color glow = i == 1 ? t.danger : t.accent;
            gfx::wiiButton(dl, s, r, r.h * 0.5f, bg, t.barBorder, focused, glow);
            const float tw = gfx::measureText(btnFont, labels[i]);
            const float cy = r.y + r.h * 0.5f;
            const float base = cy + (btnFont.ascent - btnFont.descent) * 0.5f;
            if (i == 0 && tw + 16.0f < r.w - 16.0f) {
                const float startX = r.x + (r.w - (tw + 16.0f)) * 0.5f;
                drawIconPlay(dl, s, startX + 5.0f, cy, 5.2f, fg);
                gfx::drawText(dl, btnFont, startX + 16.0f, base, labels[i], fg);
            } else {
                const float tx = tw < r.w - 16.0f ? r.x + (r.w - tw) * 0.5f : r.x + 8.0f;
                gfx::drawTextEllipsis(dl, btnFont, tx, base, r.w - 16.0f, labels[i], fg);
            }
        }
    } else {
        gfx::drawTextEllipsis(dl, titleFont, pc.x + kPad, pc.y + kPad + titleFont.ascent, textW,
                              tr(Str::HomebrewConfirmTitle), t.danger);
        char bodyBuf[256];
        const std::string folder = joinPath(joinPath(sel->device, "apps"), sel->dirName);
        std::snprintf(bodyBuf, sizeof bodyBuf, tr(Str::HomebrewConfirmBody), sel->name.c_str(), folder.c_str());
        gfx::Line lines[3];
        const std::string_view msg(bodyBuf);
        const int n = gfx::wrapText(bodyFont, msg, textW, lines);
        float y = pc.y + kPad + titleFont.lineHeight + 8.0f + bodyFont.ascent;
        for (int i = 0; i < n; ++i) {
            gfx::drawTextEllipsis(dl, bodyFont, pc.x + kPad, y, textW, msg.substr(lines[i].start, lines[i].length),
                                  t.text);
            y += bodyFont.lineHeight;
        }

        const char* labels[2] = {tr(Str::SavesCancel), tr(Str::SavesDelete)};
        for (int i = 0; i < 2; ++i) {
            const Rect r = popupButtonRect(ctx, i);
            const bool focused = (popupFocus_ == i);
            const Color bg = focused ? (i == 1 ? t.danger : t.accent) : t.tile;
            const Color fg = focused ? t.onAccent : (i == 1 ? t.danger : t.text);
            const Color glow = i == 1 ? t.danger : t.accent;
            gfx::wiiButton(dl, s, r, r.h * 0.5f, bg, t.barBorder, focused, glow);
            const float tw = gfx::measureText(btnFont, labels[i]);
            const float tx = tw < r.w - 16.0f ? r.x + (r.w - tw) * 0.5f : r.x + 8.0f;
            gfx::drawTextEllipsis(dl, btnFont, tx, r.y + r.h * 0.5f + (btnFont.ascent - btnFont.descent) * 0.5f,
                                  r.w - 16.0f, labels[i], fg);
        }
    }
}

void HomebrewScene::draw(const UiContext& ctx, gfx::DrawList& dl) {
    if (ctx.theme == nullptr || ctx.fonts == nullptr || ctx.shapes == nullptr) return;
    const Theme& t = *ctx.theme;
    const Rect card = cardRect(ctx);
    const float textW = card.w - 2.0f * kPad;

    gfx::fillRect(dl, *ctx.shapes, Rect{0, 0, ctx.width, ctx.height}, t.overlayDim);
    gfx::wiiPanel(dl, *ctx.shapes, card, 18.0f, t.bg, t.barBorder);

    const gfx::FontFace& titleFont = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& bodyFont = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const gfx::FontFace& smallFont = ctx.fonts->face(FontSize::Small, FontWeight::Regular);

    // Header: title + app count pill.
    const float headerY = card.y + kPad;
    gfx::drawTextEllipsis(dl, titleFont, card.x + kPad, headerY + titleFont.ascent, textW - 80.0f,
                          tr(Str::HomebrewTitle), t.text);
    char countBuf[24];
    std::snprintf(countBuf, sizeof countBuf, "%u", static_cast<unsigned>(apps_.size()));
    const Rect countPill{card.x + card.w - kPad - 56.0f, headerY, 56.0f, 24.0f};
    gfx::roundRect(dl, *ctx.shapes, countPill, 12.0f, t.accentSoft);
    const float cntW = gfx::measureText(smallFont, countBuf);
    gfx::drawText(dl, smallFont, countPill.x + (countPill.w - cntW) * 0.5f,
                  countPill.y + countPill.h * 0.5f + (smallFont.ascent - smallFont.descent) * 0.5f, countBuf,
                  t.accentSoftText);

    // List box.
    const Rect lr = listRect(ctx);
    gfx::roundRect(dl, *ctx.shapes, Rect{lr.x - 1.0f, lr.y - 1.0f, lr.w + 2.0f, lr.h + 2.0f}, 11.0f, t.barBorder);
    gfx::roundRect(dl, *ctx.shapes, lr, 10.0f, t.tile);

    if (apps_.empty()) {
        gfx::drawTextEllipsis(dl, bodyFont, lr.x + 12.0f, lr.y + 18.0f + bodyFont.ascent, lr.w - 24.0f,
                              tr(Str::HomebrewEmpty), t.textMuted);
    } else {
        const int end = std::min<int>(static_cast<int>(apps_.size()), scroll_ + kVisibleRows);
        for (int i = scroll_; i < end; ++i) {
            const HomebrewApp& app = apps_[static_cast<std::size_t>(i)];
            const Rect row = rowRect(ctx, i);
            const bool focused = (i == selected_);
            if (focused) gfx::wiiButton(dl, *ctx.shapes, row, row.h * 0.5f, t.accent, t.barBorder, true, t.accent);
            const Color fg = focused ? t.onAccent : t.text;
            const Color sub = focused ? t.onAccent : t.textMuted;

            const float leftW = row.w * 0.64f;
            gfx::drawTextEllipsis(dl, bodyFont, row.x + 8.0f, row.y + 4.0f + bodyFont.ascent, leftW - 12.0f, app.name,
                                  fg);
            const std::string detail = deviceBadge(app);
            if (!detail.empty()) {
                gfx::drawTextEllipsis(dl, smallFont, row.x + leftW, row.y + 6.0f + smallFont.ascent,
                                      row.w - leftW - 8.0f, detail, sub);
            }
        }
    }

    // Selected app details or status line.
    const float infoY = lr.y + lr.h + 10.0f;
    if (!status_.empty()) {
        gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, infoY + 4.0f + smallFont.ascent, textW, status_, t.danger);
    } else if (const HomebrewApp* sel = selectedApp()) {
        const std::string& desc = !sel->shortDescription.empty() ? sel->shortDescription : sel->longDescription;
        if (!desc.empty()) {
            gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, infoY + 2.0f + smallFont.ascent, textW, desc, t.text);
        }
        std::string meta = sel->dolPath;
        if (!sel->coder.empty()) {
            char byBuf[128];
            std::snprintf(byBuf, sizeof byBuf, tr(Str::HomebrewBy), sel->coder.c_str());
            meta = std::string(byBuf) + " · " + sel->dolPath;
        }
        gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, infoY + 22.0f + smallFont.ascent, textW, meta, t.textMuted);
    }

    // Footer help.
    gfx::drawTextEllipsis(dl, smallFont, card.x + kPad, card.y + card.h - 14.0f, textW, tr(Str::HomebrewHelp),
                          t.textMuted);

    if (popup_ != Popup::None) drawPopup(ctx, dl);
}

}  // namespace nl::ui

#include "ui/home_menu.hpp"

#include <cstdio>

#include "gfx/text.hpp"
#include "ui/layout.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {
using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kHeaderH = 60.0f, kFooterH = 56.0f;
constexpr float kTileH = 124.0f, kTileGapX = 18.0f, kTileGapY = 18.0f, kMaxTileW = 196.0f;
constexpr float kFocusPop = 4.0f;
constexpr float kAnimMs = 160.0f;
constexpr int kTopRowCount = 3;

const Str kLabels[HomeMenu::kTileCount] = {Str::HomebrewChannel, Str::WiiMenu, Str::Settings, Str::PowerOff,
                                           Str::ReadDisc};
const AppCommand kCommands[HomeMenu::kTileCount] = {AppCommand::ExitToHbc, AppCommand::WiiMenu, AppCommand::None,
                                                    AppCommand::PowerOff, AppCommand::ReadDisc};

bool contains(Rect r, float x, float y) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }

void drawTileIcon(gfx::DrawList& dl, const gfx::AtlasShapes& s, int index, float cx, float cy, Color fg, Color bg) {
    switch (index) {
        case 0:  // Homebrew Channel: wave + rising bubbles
            gfx::roundRect(dl, s, Rect{cx - 12, cy + 4, 24, 6}, 3, fg);
            gfx::circle(dl, s, cx - 6, cy - 2, 4.5f, fg);
            gfx::circle(dl, s, cx + 5, cy - 5, 3.5f, fg);
            gfx::circle(dl, s, cx + 1, cy - 11, 2.2f, fg);
            break;
        case 1:  // Wii Menu: 2x2 channel grid
            gfx::roundRect(dl, s, Rect{cx - 11, cy - 9, 9.5f, 7.5f}, 2.5f, fg);
            gfx::roundRect(dl, s, Rect{cx + 1.5f, cy - 9, 9.5f, 7.5f}, 2.5f, fg);
            gfx::roundRect(dl, s, Rect{cx - 11, cy + 1.5f, 9.5f, 7.5f}, 2.5f, fg);
            gfx::roundRect(dl, s, Rect{cx + 1.5f, cy + 1.5f, 9.5f, 7.5f}, 2.5f, fg);
            break;
        case 2:  // Settings: gear
            gfx::fillRect(dl, s, Rect{cx - 2.5f, cy - 12, 5, 24}, fg);
            gfx::fillRect(dl, s, Rect{cx - 12, cy - 2.5f, 24, 5}, fg);
            gfx::circle(dl, s, cx, cy, 9, fg);
            gfx::circle(dl, s, cx, cy, 4, bg);
            break;
        case 3:  // Power: classic power ring + top stem
            gfx::circle(dl, s, cx, cy + 1, 10, fg);
            gfx::circle(dl, s, cx, cy + 1, 6.5f, bg);
            gfx::fillRect(dl, s, Rect{cx - 4, cy - 11, 8, 8}, bg);
            gfx::roundRect(dl, s, Rect{cx - 2, cy - 11, 4, 12}, 2, fg);
            break;
        case 4:  // Read Disc: optical disc with center ring
            gfx::circle(dl, s, cx, cy, 11.5f, fg);
            gfx::circle(dl, s, cx, cy, 4.5f, bg);
            gfx::circle(dl, s, cx, cy, 2.0f, fg);
            break;
        default:
            break;
    }
}
}  // namespace

void HomeMenu::onEnter() {
    focus_ = 0;
    animFocus_ = 0;
    focusAnim_.snap(1.0f);
    closeHover_ = false;
    keysSincePointerMove_ = false;
}

Rect HomeMenu::closeRect(const UiContext& ctx) const {
    constexpr float kW = 104.0f, kH = 34.0f;
    return Rect{ctx.width - 28.0f - kW, (kHeaderH - kH) / 2.0f, kW, kH};
}

Rect HomeMenu::tileRect(const UiContext& ctx, int index) const {
    float w = (ctx.width - 80.0f - static_cast<float>(kTopRowCount - 1) * kTileGapX) / static_cast<float>(kTopRowCount);
    if (w > kMaxTileW) w = kMaxTileW;
    const float bodyTop = kHeaderH;
    const float bodyH = ctx.height - kHeaderH - kFooterH;
    const float totalH = 2.0f * kTileH + kTileGapY;
    const float y0 = bodyTop + (bodyH - totalH) / 2.0f;

    const bool topRow = index < kTopRowCount;
    const int rowCount = topRow ? kTopRowCount : (kTileCount - kTopRowCount);
    const int col = topRow ? index : (index - kTopRowCount);
    const float rowW = static_cast<float>(rowCount) * w + static_cast<float>(rowCount - 1) * kTileGapX;
    const float x0 = (ctx.width - rowW) / 2.0f;
    const float y = topRow ? y0 : (y0 + kTileH + kTileGapY);
    return Rect{x0 + static_cast<float>(col) * (w + kTileGapX), y, w, kTileH};
}

int HomeMenu::hitTest(const UiContext& ctx, float x, float y) const {
    for (int i = 0; i < kTileCount; ++i)
        if (contains(tileRect(ctx, i), x, y)) return i;
    return -1;
}

void HomeMenu::update(const UiContext& ctx, const InputFrame& in, float dtMs, SceneRequests& out) {
    FocusSound sound(out, focus_);
    const int hit = in.pointerValid ? hitTest(ctx, in.pointerX, in.pointerY) : -1;
    closeHover_ = in.pointerValid && contains(closeRect(ctx), in.pointerX, in.pointerY);
    if (in.pointerValid && in.pointerMoved) {
        if (hit >= 0) focus_ = hit;
        keysSincePointerMove_ = false;
    }
    if (in.pressed(Action::Left) && focus_ > 0) --focus_;
    if (in.pressed(Action::Right) && focus_ + 1 < kTileCount) ++focus_;
    if (in.pressed(Action::Down) && focus_ < kTopRowCount) {
        focus_ = focus_ <= 1 ? kTopRowCount : (kTileCount - 1);
    }
    if (in.pressed(Action::Up) && focus_ >= kTopRowCount) {
        focus_ = focus_ == kTopRowCount ? 0 : 2;
    }
    if (in.pressed(Action::Left) || in.pressed(Action::Right) || in.pressed(Action::Up) || in.pressed(Action::Down))
        keysSincePointerMove_ = true;

    if (focus_ != animFocus_) {
        animFocus_ = focus_;
        focusAnim_.snap(0.0f);
        focusAnim_.to(1.0f, kAnimMs);
    }
    focusAnim_.update(dtMs);

    const bool pointerOffTiles = in.pointerValid && hit < 0 && !closeHover_ && !keysSincePointerMove_;

    if (in.pressed(Action::Home) || in.pressed(Action::Back)) {
        out.pop = true;
        return;
    }
    if (in.pressed(Action::Confirm) && closeHover_) {
        out.pop = true;
        out.sound = UiSound::Back;
        return;
    }
    if (in.pressed(Action::Confirm) && !pointerOffTiles) {
        if (focus_ == 2) {  // Einstellungen: HOME ausblenden, dann die Einstellungsszene öffnen
            if (settings_ != nullptr) {
                out.pop = true;
                out.push = settings_;
            }
            return;
        }
        if (focus_ == 4) out.pop = true;
        out.command = kCommands[focus_];
    }
}

void HomeMenu::draw(const UiContext& ctx, gfx::DrawList& dl) {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;

    // Dimmed backdrop separating the HOME menu from the game grid underneath.
    gfx::fillRect(dl, s, Rect{0, 0, ctx.width, ctx.height}, t.overlayDim);

    // Header bar with title, live clock, and clickable Close pill.
    gfx::wiiBar(dl, s, Rect{0, 0, ctx.width, kHeaderH}, t.bar, t.barBorder, t.accent, true);
    const gfx::FontFace& head = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& bodyMed = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    gfx::drawText(dl, head, 28, kHeaderH / 2 + (head.ascent - head.descent) / 2, tr(Str::HomeMenu), t.text);

    const Rect closeR = closeRect(ctx);
    gfx::wiiButton(dl, s, closeR, closeR.h / 2.0f, closeHover_ ? t.accent : t.tile, t.barBorder, closeHover_, t.accent);
    const char* closeTxt = tr(Str::HomeClose);
    const float closeW = gfx::measureText(bodyMed, closeTxt);
    gfx::drawText(dl, bodyMed, closeR.x + (closeR.w - closeW) / 2.0f,
                  closeR.y + closeR.h / 2.0f + (bodyMed.ascent - bodyMed.descent) / 2.0f, closeTxt,
                  closeHover_ ? t.onAccent : t.text);

    char clockBuf[8];
    formatClock(ctx.minuteOfDay, clockBuf, sizeof clockBuf);
    const float clockW = gfx::measureText(bodyMed, clockBuf);
    gfx::drawText(dl, bodyMed, closeR.x - 18.0f - clockW, kHeaderH / 2.0f + (bodyMed.ascent - bodyMed.descent) / 2.0f,
                  clockBuf, t.text2);

    // 3+2 tile grid with smooth focus elevation.
    const gfx::FontFace& label = ctx.fonts->face(FontSize::Body, FontWeight::Medium);
    for (int i = 0; i < kTileCount; ++i) {
        Rect r = tileRect(ctx, i);
        const bool focused = i == focus_ && !closeHover_;
        if (focused) {
            const float pop = kFocusPop * focusAnim_.value();
            r = Rect{r.x - pop, r.y - pop, r.w + 2.0f * pop, r.h + 2.0f * pop};
            gfx::roundRect(dl, s, Rect{r.x, r.y + 4.0f, r.w, r.h}, 18.0f, Color{0, 0, 0, 42});
        }
        gfx::wiiButton(dl, s, r, 16.0f, focused ? t.tileFocus : t.tile, t.barBorder, focused, t.accent);
        const Color orbFill = focused ? t.accent : t.accentSoft;
        const Color iconFg = focused ? t.onAccent : t.accentSoftText;
        const float orbCy = r.y + 44.0f;
        gfx::wiiCircleButton(dl, s, r.x + r.w / 2.0f, orbCy, 25.0f, orbFill, t.barBorder, false, t.accent);
        drawTileIcon(dl, s, i, r.x + r.w / 2.0f, orbCy, iconFg, orbFill);

        gfx::Line lines[2];
        const std::string_view text(tr(kLabels[i]));
        const int n = gfx::wrapText(label, text, r.w - 20.0f, lines);
        float baseline = r.y + 84.0f + label.ascent / 2.0f;
        for (int k = 0; k < n; ++k) {
            const std::string_view line = text.substr(lines[k].start, lines[k].length);
            const float w = gfx::measureText(label, line);
            const float x = w < r.w - 20.0f ? r.x + (r.w - w) / 2.0f : r.x + 10.0f;
            gfx::drawTextEllipsis(dl, label, x, baseline, r.w - 20.0f, line, t.text);
            baseline += label.lineHeight;
        }
    }

    // Footer bar: Wii-style controller battery pills (P1..P4) + close hint.
    gfx::wiiBar(dl, s, Rect{0, ctx.height - kFooterH, ctx.width, kFooterH}, t.bar, t.barBorder, t.accent, false);
    const gfx::FontFace& small = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const float base = ctx.height - kFooterH / 2.0f + (small.ascent - small.descent) / 2.0f;
    constexpr float kBarW = 5.0f, kBarGap = 2.0f, kBarH = 12.0f, kGroupGap = 14.0f;
    constexpr Color kWarn{230, 160, 30, 255};
    float x = 28.0f;
    for (int p = 0; p < 4; ++p) {
        const int bars = ctx.battery[static_cast<std::size_t>(p)];
        char name[8];
        std::snprintf(name, sizeof name, bars < 0 ? "P%d \xE2\x80\x93" : "P%d", p + 1);
        const float nameW = gfx::measureText(small, name);
        if (bars >= 0) {
            const float pillW = nameW + 10.0f + 4.0f * (kBarW + kBarGap) + 12.0f;
            const Rect pill{x - 6.0f, ctx.height - kFooterH / 2.0f - 14.0f, pillW, 28.0f};
            gfx::roundRect(dl, s, pill, 10.0f, t.tile);
            gfx::drawText(dl, small, x, base, name, t.text);
            x += nameW + 6.0f;
            const Color on = bars <= 1 ? t.danger : (bars == 2 ? kWarn : t.accent);
            const float top = ctx.height - kFooterH / 2.0f - kBarH / 2.0f;
            for (int b = 0; b < 4; ++b) {
                gfx::fillRect(dl, s, Rect{x, top, kBarW, kBarH}, b < bars ? on : t.barBorder);
                x += kBarW + kBarGap;
            }
            // Tiny battery terminal nub
            gfx::fillRect(dl, s, Rect{x, top + 3.0f, 2.0f, kBarH - 6.0f}, t.barBorder);
            x += 4.0f;
        } else {
            gfx::drawText(dl, small, x, base, name, t.textMuted);
            x += nameW + 4.0f;
        }
        x += kGroupGap;
    }
    const float w = gfx::measureText(small, tr(Str::HomeCloses));
    gfx::drawText(dl, small, ctx.width - 28.0f - w, base, tr(Str::HomeCloses), t.text2);
}

}  // namespace nl::ui

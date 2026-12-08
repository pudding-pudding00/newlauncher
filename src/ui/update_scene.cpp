#include "ui/update_scene.hpp"

#include <cstdio>

#include "gfx/text.hpp"
#include "ui/strings.hpp"

namespace nl::ui {

namespace {
using gfx::FontSize;
using gfx::FontWeight;
using gfx::Rect;

constexpr float kCardMaxW = 480.0f, kCardH = 180.0f, kPad = 24.0f, kBarH = 12.0f;
}  // namespace

void UpdateScene::open() {
    step_ = EmuStep::Download;
    done_ = 0;
    total_ = 0;
    elapsedMs_ = 0.0f;
    closeRequested_ = false;
    nextScene_ = nullptr;
}

void UpdateScene::setProgress(EmuStep step, u32 done, u32 total) {
    step_ = step;
    done_ = done;
    total_ = total;
}

void UpdateScene::requestClose(Scene* next) {
    closeRequested_ = true;
    nextScene_ = next;
}

bool UpdateScene::hasDeterminateProgress() const { return total_ > 0 && step_ != EmuStep::Verify; }

unsigned UpdateScene::percent() const {
    if (!hasDeterminateProgress()) return 0;
    const u64 pct = u64{done_} * 100 / total_;
    return static_cast<unsigned>(pct > 100 ? 100 : pct);
}

void UpdateScene::update(const UiContext&, const InputFrame&, float dtMs, SceneRequests& out) {
    elapsedMs_ += dtMs;
    if (elapsedMs_ > 3600000.0f) elapsedMs_ = 0.0f;
    if (closeRequested_) {
        out.pop = true;
        out.push = nextScene_;
    }
}

void UpdateScene::draw(const UiContext& ctx, gfx::DrawList& dl) {
    const Theme& t = *ctx.theme;
    const gfx::AtlasShapes& s = *ctx.shapes;
    gfx::fillRect(dl, s, Rect{0, 0, ctx.width, ctx.height}, t.overlayDim);
    const float w = ctx.width - 64.0f < kCardMaxW ? ctx.width - 64.0f : kCardMaxW;
    const Rect card{(ctx.width - w) / 2, (ctx.height - kCardH) / 2, w, kCardH};
    gfx::wiiPanel(dl, s, card, 18.0f, t.bg, t.barBorder);

    const gfx::FontFace& head = ctx.fonts->face(FontSize::Title, FontWeight::Medium);
    const gfx::FontFace& body = ctx.fonts->face(FontSize::Body, FontWeight::Regular);
    const gfx::FontFace& small = ctx.fonts->face(FontSize::Small, FontWeight::Regular);
    const float x = card.x + kPad, iw = card.w - 2 * kPad;
    float y = card.y + kPad;

    gfx::drawTextEllipsis(dl, head, x, y + head.ascent, iw, tr(Str::UpdateTitle), t.text);
    y += head.lineHeight + 12.0f;

    char status[128];
    switch (step_) {
        case EmuStep::Download:
            if (total_ > 0)
                std::snprintf(status, sizeof status, tr(Str::UpdateProgress), percent());
            else
                std::snprintf(status, sizeof status, "%s", tr(Str::UpdateChecking));
            break;
        case EmuStep::Verify:
            std::snprintf(status, sizeof status, "%s", tr(Str::UpdateVerifying));
            break;
        case EmuStep::Extract:
            std::snprintf(status, sizeof status, tr(Str::UpdateExtracting), percent());
            break;
        case EmuStep::Move:
            std::snprintf(status, sizeof status, tr(Str::UpdateInstalling), percent());
            break;
    }
    gfx::drawTextEllipsis(dl, body, x, y + body.ascent, iw, status, t.text2);
    y += body.lineHeight + 14.0f;

    if (hasDeterminateProgress()) {
        const Rect track{x, y, iw, kBarH};
        gfx::roundRect(dl, s, track, kBarH / 2, t.accentSoft);
        if (done_ > 0) {
            const u32 clamped = done_ > total_ ? total_ : done_;
            float fillW = iw * (static_cast<float>(clamped) / static_cast<float>(total_));
            if (fillW < kBarH) fillW = kBarH;
            if (fillW > iw) fillW = iw;
            gfx::roundRect(dl, s, Rect{x, y, fillW, kBarH}, kBarH / 2, t.accent);
        }
    } else {
        const int lit = static_cast<int>(elapsedMs_ / 300.0f) % 3;
        for (int i = 0; i < 3; ++i) {
            const Rect dot{x + static_cast<float>(i) * 18.0f, y, 10.0f, 10.0f};
            gfx::roundRect(dl, s, dot, 5.0f, i == lit ? t.accent : t.accentSoft);
        }
    }

    gfx::drawTextEllipsis(dl, small, x, card.y + card.h - kPad + 2.0f - small.descent, iw, tr(Str::UpdateWaitHint),
                          t.textMuted);
}

}  // namespace nl::ui

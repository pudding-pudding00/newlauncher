#include "ui/pointer_cursor.hpp"

namespace nl::ui {

void drawPointerCursor(const UiContext& ctx, gfx::DrawList& dl, const InputFrame& in) {
    if (!in.pointerValid || ctx.theme == nullptr || ctx.shapes == nullptr) return;
    const gfx::AtlasShapes& s = *ctx.shapes;
    const Color accent = ctx.theme->accent;
    const float x = in.pointerX, y = in.pointerY;

    // Soft Wii-style drop shadow & glowing cyan halo (symmetric around pointerX)
    gfx::circle(dl, s, x, y + 1.5f, 12.0f, Color{0, 0, 0, 56});
    gfx::circle(dl, s, x, y, 13.0f, Color{accent.r, accent.g, accent.b, 64});
    // Crisp white porcelain outer ring
    gfx::circle(dl, s, x, y, 10.5f, Color{255, 255, 255, 242});
    // Luminous aqua inner orb
    gfx::circle(dl, s, x, y, 7.6f, accent);
    // Subtle inner glossy highlight & center pinpoint
    gfx::circle(dl, s, x, y - 2.2f, 4.2f, Color{255, 255, 255, 115});
    gfx::circle(dl, s, x, y, 2.2f, Color{255, 255, 255, 235});
}

}  // namespace nl::ui

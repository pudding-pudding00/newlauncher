#include "gfx/shapes.hpp"

#include <algorithm>

namespace nl::gfx {

namespace {

u8 clampU8(int v) { return static_cast<u8>(v < 0 ? 0 : (v > 255 ? 255 : v)); }

Color shiftLum(Color c, int delta) {
    return Color{clampU8(static_cast<int>(c.r) + delta), clampU8(static_cast<int>(c.g) + delta),
                 clampU8(static_cast<int>(c.b) + delta), c.a};
}

Color mixColor(Color a, Color b, float t) {
    auto m = [t](u8 x, u8 y) {
        return clampU8(static_cast<int>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t + 0.5f));
    };
    return Color{m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a)};
}

Color withAlpha(Color c, u8 a) { return Color{c.r, c.g, c.b, a}; }

void quadV(DrawList& dl, Rect r, UvRect uv, Color top, Color bottom) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const float x1 = r.x + r.w, y1 = r.y + r.h;
    const Vertex v[4] = {
        {r.x, r.y, uv.u0, uv.v0, top},
        {x1, r.y, uv.u1, uv.v0, top},
        {x1, y1, uv.u1, uv.v1, bottom},
        {r.x, y1, uv.u0, uv.v1, bottom},
    };
    dl.quadVerts(0, v);
}

bool isLight(Color c) { return (static_cast<int>(c.r) * 3 + static_cast<int>(c.g) * 6 + static_cast<int>(c.b)) > 1280; }

}  // namespace

void fillRect(DrawList& dl, const AtlasShapes& s, Rect r, Color c) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    dl.quad(0, r, s.white, c);
}

void fillRectV(DrawList& dl, const AtlasShapes& s, Rect r, Color top, Color bottom) { quadV(dl, r, s.white, top, bottom); }

void roundRect(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color c) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const float maxR = (r.w < r.h ? r.w : r.h) * 0.5f;
    if (radius > maxR) radius = maxR;
    if (radius <= 0.0f) {
        dl.quad(0, r, s.white, c);
        return;
    }
    const float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h;
    const float midH = r.h - 2.0f * radius;
    dl.quad(0, Rect{x0 + radius, y0, r.w - 2.0f * radius, r.h}, s.white, c);
    dl.quad(0, Rect{x0, y0 + radius, radius, midH}, s.white, c);
    dl.quad(0, Rect{x1 - radius, y0 + radius, radius, midH}, s.white, c);

    const UvRect& k = s.circle;
    const float um = (k.u0 + k.u1) * 0.5f, vm = (k.v0 + k.v1) * 0.5f;
    dl.quad(0, Rect{x0, y0, radius, radius}, UvRect{k.u0, k.v0, um, vm}, c);
    dl.quad(0, Rect{x1 - radius, y0, radius, radius}, UvRect{um, k.v0, k.u1, vm}, c);
    dl.quad(0, Rect{x1 - radius, y1 - radius, radius, radius}, UvRect{um, vm, k.u1, k.v1}, c);
    dl.quad(0, Rect{x0, y1 - radius, radius, radius}, UvRect{k.u0, vm, um, k.v1}, c);
}

void roundRectV(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color top, Color bottom) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const float maxR = (r.w < r.h ? r.w : r.h) * 0.5f;
    if (radius > maxR) radius = maxR;
    if (radius <= 0.0f) {
        quadV(dl, r, s.white, top, bottom);
        return;
    }
    const float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h;
    const float tTop = radius / r.h;
    const float tBot = (r.h - radius) / r.h;
    const Color cTopEnd = mixColor(top, bottom, tTop);
    const Color cBotStart = mixColor(top, bottom, tBot);
    const float midH = r.h - 2.0f * radius;

    quadV(dl, Rect{x0 + radius, y0, r.w - 2.0f * radius, r.h}, s.white, top, bottom);
    quadV(dl, Rect{x0, y0 + radius, radius, midH}, s.white, cTopEnd, cBotStart);
    quadV(dl, Rect{x1 - radius, y0 + radius, radius, midH}, s.white, cTopEnd, cBotStart);

    const UvRect& k = s.circle;
    const float um = (k.u0 + k.u1) * 0.5f, vm = (k.v0 + k.v1) * 0.5f;
    quadV(dl, Rect{x0, y0, radius, radius}, UvRect{k.u0, k.v0, um, vm}, top, cTopEnd);
    quadV(dl, Rect{x1 - radius, y0, radius, radius}, UvRect{um, k.v0, k.u1, vm}, top, cTopEnd);
    quadV(dl, Rect{x1 - radius, y1 - radius, radius, radius}, UvRect{um, vm, k.u1, k.v1}, cBotStart, bottom);
    quadV(dl, Rect{x0, y1 - radius, radius, radius}, UvRect{k.u0, vm, um, k.v1}, cBotStart, bottom);
}

void circle(DrawList& dl, const AtlasShapes& s, float cx, float cy, float r, Color c) {
    if (r <= 0.0f) return;
    dl.quad(0, Rect{cx - r, cy - r, 2.0f * r, 2.0f * r}, s.circle, c);
}

void wiiButton(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color fill, Color border, bool focused,
               Color glow) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    // Soft Wii drop shadow
    roundRect(dl, s, Rect{r.x, r.y + 2.5f, r.w, r.h}, radius, Color{0, 0, 0, focused ? u8{42} : u8{26}});
    // Glowing cyan outer halo when focused
    if (focused) {
        roundRect(dl, s, Rect{r.x - 4.5f, r.y - 4.5f, r.w + 9.0f, r.h + 9.0f}, radius + 4.5f, withAlpha(glow, 70));
        roundRect(dl, s, Rect{r.x - 2.5f, r.y - 2.5f, r.w + 5.0f, r.h + 5.0f}, radius + 2.5f, glow);
    }
    // Crisp metallic/silver outer rim
    const Color rim = focused ? shiftLum(glow, 35) : border;
    roundRect(dl, s, r, radius, rim);

    // Inner glossy gradient body
    const Rect inner{r.x + 1.5f, r.y + 1.5f, r.w - 3.0f, r.h - 3.0f};
    const float innerR = std::max(0.0f, radius - 1.5f);
    const Color topC = shiftLum(fill, isLight(fill) ? 14 : 22);
    const Color botC = shiftLum(fill, isLight(fill) ? -18 : -14);
    roundRectV(dl, s, inner, innerR, topC, botC);

    // Signature Wii glass highlight across top ~46%
    const float glossH = inner.h * 0.46f;
    if (glossH >= 4.0f && inner.w > 8.0f) {
        const float insetX = std::min(4.0f, inner.w * 0.08f);
        const Rect gloss{inner.x + insetX, inner.y + 1.0f, inner.w - 2.0f * insetX, glossH};
        const u8 topA = isLight(fill) ? u8{135} : u8{78};
        const u8 botA = isLight(fill) ? u8{24} : u8{12};
        roundRectV(dl, s, gloss, std::min(innerR, glossH * 0.5f), Color{255, 255, 255, topA}, Color{255, 255, 255, botA});
    }
}

void wiiCircleButton(DrawList& dl, const AtlasShapes& s, float cx, float cy, float r, Color fill, Color border,
                     bool focused, Color glow) {
    if (r <= 0.0f) return;
    circle(dl, s, cx, cy + 2.0f, r + 0.5f, Color{0, 0, 0, focused ? u8{44} : u8{28}});
    if (focused) {
        circle(dl, s, cx, cy, r + 4.5f, withAlpha(glow, 70));
        circle(dl, s, cx, cy, r + 2.2f, glow);
    }
    circle(dl, s, cx, cy, r, focused ? shiftLum(glow, 35) : border);
    const float ir = r - 1.5f;
    if (ir > 0.0f) {
        const Color topC = shiftLum(fill, isLight(fill) ? 14 : 22);
        const Color botC = shiftLum(fill, isLight(fill) ? -18 : -14);
        quadV(dl, Rect{cx - ir, cy - ir, 2.0f * ir, 2.0f * ir}, s.circle, topC, botC);
        // Glossy upper crescent sheen
        const float gx = ir * 0.72f, gy = ir * 0.44f;
        const u8 topA = isLight(fill) ? u8{145} : u8{85};
        quadV(dl, Rect{cx - gx, cy - ir + 1.5f, 2.0f * gx, 2.0f * gy}, s.circle, Color{255, 255, 255, topA},
              Color{255, 255, 255, 16});
    }
}

void wiiPanel(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color bg, Color border) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    // Soft layered drop shadow (kept within +3 px of card bounds)
    roundRect(dl, s, Rect{r.x - 1.5f, r.y + 2.0f, r.w + 3.0f, r.h + 1.0f}, radius + 2.0f, Color{0, 0, 0, 34});
    roundRect(dl, s, Rect{r.x, r.y + 1.5f, r.w, r.h + 0.5f}, radius + 1.0f, Color{0, 0, 0, 28});
    // Silver-blue outer rim
    roundRect(dl, s, Rect{r.x - 1.5f, r.y - 1.5f, r.w + 3.0f, r.h + 3.0f}, radius + 1.5f, border);
    // Subtle vertical gradient card surface
    const Color topC = shiftLum(bg, isLight(bg) ? 8 : 8);
    const Color botC = shiftLum(bg, isLight(bg) ? -8 : -6);
    roundRectV(dl, s, r, radius, topC, botC);
    // Subtle glossy top highlight
    const float sheenH = std::min(28.0f, r.h * 0.22f);
    if (sheenH >= 6.0f) {
        roundRectV(dl, s, Rect{r.x + 2.0f, r.y + 1.5f, r.w - 4.0f, sheenH}, std::max(0.0f, radius - 2.0f),
                   Color{255, 255, 255, isLight(bg) ? u8{90} : u8{24}}, Color{255, 255, 255, 0});
    }
}

void wiiBar(DrawList& dl, const AtlasShapes& s, Rect r, Color base, Color border, Color accent, bool accentAtBottom) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const Color topC = shiftLum(base, isLight(base) ? 6 : 8);
    const Color botC = shiftLum(base, isLight(base) ? -10 : -6);
    fillRectV(dl, s, r, topC, botC);
    if (accentAtBottom) {
        fillRect(dl, s, Rect{r.x, r.y + r.h - 2.0f, r.w, 2.0f}, accent);
        fillRectV(dl, s, Rect{r.x, r.y + r.h, r.w, 4.0f}, Color{0, 0, 0, 26}, Color{0, 0, 0, 0});
    } else {
        fillRectV(dl, s, Rect{r.x, r.y - 4.0f, r.w, 4.0f}, Color{0, 0, 0, 0}, Color{0, 0, 0, 24});
        fillRect(dl, s, Rect{r.x, r.y, r.w, 2.0f}, accent);
        fillRect(dl, s, Rect{r.x, r.y + 2.0f, r.w, 1.0f}, withAlpha(border, 120));
    }
}

}  // namespace nl::gfx

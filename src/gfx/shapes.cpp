#include "gfx/shapes.hpp"

#include <algorithm>
#include <cmath>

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

void fillTriangle(DrawList& dl, const AtlasShapes& s, float x0, float y0, float x1, float y1, float x2, float y2,
                  Color c) {
    const float u = (s.white.u0 + s.white.u1) * 0.5f;
    const float v = (s.white.v0 + s.white.v1) * 0.5f;
    const Vertex verts[4] = {
        {x0, y0, u, v, c},
        {x1, y1, u, v, c},
        {x2, y2, u, v, c},
        {x2, y2, u, v, c},
    };
    dl.quadVerts(0, verts);
}

void fillQuadRotated(DrawList& dl, const AtlasShapes& s, float cx, float cy, float w, float h, float angleRad,
                     Color c) {
    if (w <= 0.0f || h <= 0.0f) return;
    const float hw = w * 0.5f, hh = h * 0.5f;
    const float ca = std::cos(angleRad), sa = std::sin(angleRad);
    const float dxX = hw * ca, dxY = hw * sa;
    const float dyX = -hh * sa, dyY = hh * ca;
    const Vertex verts[4] = {
        {cx - dxX - dyX, cy - dxY - dyY, s.white.u0, s.white.v0, c},
        {cx + dxX - dyX, cy + dxY - dyY, s.white.u1, s.white.v0, c},
        {cx + dxX + dyX, cy + dxY + dyY, s.white.u1, s.white.v1, c},
        {cx - dxX + dyX, cy - dxY + dyY, s.white.u0, s.white.v1, c},
    };
    dl.quadVerts(0, verts);
}

void roundTexturedRect(DrawList& dl, TextureId tex, Rect r, UvRect uv, float radius, Color c, bool silhouette) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const float maxR = (r.w < r.h ? r.w : r.h) * 0.5f;
    if (radius > maxR) radius = maxR;
    if (radius <= 0.0f) {
        if (silhouette) dl.silhouette(tex, r, uv, c);
        else dl.quad(tex, r, uv, c);
        return;
    }

    const float x0 = r.x, y0 = r.y, x1 = r.x + r.w, y1 = r.y + r.h;
    const float invW = 1.0f / r.w, invH = 1.0f / r.h;
    const float du = uv.u1 - uv.u0, dv = uv.v1 - uv.v0;
    auto vtx = [&](float x, float y) -> Vertex {
        return Vertex{x, y, uv.u0 + (x - x0) * invW * du, uv.v0 + (y - y0) * invH * dv, c};
    };
    auto emit = [&](const Vertex (&verts)[4]) {
        if (silhouette) dl.silhouetteVerts(tex, verts);
        else dl.quadVerts(tex, verts);
    };
    auto emitRect = [&](float ax, float ay, float bx, float by) {
        if (bx <= ax || by <= ay) return;
        const Vertex verts[4] = {vtx(ax, ay), vtx(bx, ay), vtx(bx, by), vtx(ax, by)};
        emit(verts);
    };

    // 3 interior strips covering the non-corner area.
    emitRect(x0 + radius, y0, x1 - radius, y1);
    emitRect(x0, y0 + radius, x0 + radius, y1 - radius);
    emitRect(x1 - radius, y0 + radius, x1, y1 - radius);

    // 4 smooth quarter-circle corners (4 segments = 2 convex quads per corner, 22.5 deg steps).
    static constexpr float kCos[5] = {1.0f, 0.92387953f, 0.70710678f, 0.38268343f, 0.0f};
    static constexpr float kSin[5] = {0.0f, 0.38268343f, 0.70710678f, 0.92387953f, 1.0f};
    const float corners[4][4] = {
        {x0 + radius, y0 + radius, -1.0f, -1.0f},  // top-left
        {x1 - radius, y0 + radius, 1.0f, -1.0f},   // top-right
        {x1 - radius, y1 - radius, 1.0f, 1.0f},    // bottom-right
        {x0 + radius, y1 - radius, -1.0f, 1.0f},   // bottom-left
    };
    for (const auto& cn : corners) {
        const Vertex center = vtx(cn[0], cn[1]);
        Vertex arc[5];
        for (int k = 0; k < 5; ++k) {
            arc[k] = vtx(cn[0] + cn[2] * radius * kCos[k], cn[1] + cn[3] * radius * kSin[k]);
        }
        const Vertex q0[4] = {center, arc[0], arc[1], arc[2]};
        const Vertex q1[4] = {center, arc[2], arc[3], arc[4]};
        emit(q0);
        emit(q1);
    }
}

void wiiButton(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color fill, Color border, bool focused,
               Color glow) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const bool light = isLight(fill);

    // Soft Wii drop shadow
    roundRect(dl, s, Rect{r.x, r.y + 2.5f, r.w, r.h}, radius, Color{0, 0, 0, focused ? u8{46} : u8{26}});

    // Glowing Wii disc-slot cyan halo when focused
    if (focused) {
        roundRect(dl, s, Rect{r.x - 5.0f, r.y - 5.0f, r.w + 10.0f, r.h + 10.0f}, radius + 5.0f, withAlpha(glow, 52));
        roundRect(dl, s, Rect{r.x - 2.5f, r.y - 2.5f, r.w + 5.0f, r.h + 5.0f}, radius + 2.5f, withAlpha(glow, 225));
    }

    // Metallic 3D bevel rim (brighter top edge, deeper bottom edge)
    const Color rimBase = focused ? shiftLum(glow, 38) : border;
    roundRectV(dl, s, r, radius, shiftLum(rimBase, 22), shiftLum(rimBase, -18));

    // Inner glossy glass body
    const Rect inner{r.x + 1.5f, r.y + 1.5f, r.w - 3.0f, r.h - 3.0f};
    const float innerR = std::max(0.0f, radius - 1.5f);
    if (inner.w <= 0.0f || inner.h <= 0.0f) return;
    const Color topC = shiftLum(fill, light ? 14 : 24);
    const Color botC = shiftLum(fill, light ? -20 : -16);
    roundRectV(dl, s, inner, innerR, topC, botC);

    // Subtle Aqua/Wii bottom bounce-light reflection along lower 28%
    const float bounceH = inner.h * 0.28f;
    if (bounceH >= 4.0f && inner.w > 10.0f) {
        const float bx = std::min(5.0f, inner.w * 0.08f);
        const Rect bounce{inner.x + bx, inner.y + inner.h - bounceH - 1.0f, inner.w - 2.0f * bx, bounceH};
        const u8 bA = light ? u8{58} : u8{34};
        roundRectV(dl, s, bounce, std::min(innerR, bounceH * 0.5f), Color{255, 255, 255, 0}, Color{255, 255, 255, bA});
    }

    // Signature Wii upper glass sheen across top ~44%
    const float glossH = inner.h * 0.44f;
    if (glossH >= 4.0f && inner.w > 8.0f) {
        const float insetX = std::min(4.0f, inner.w * 0.08f);
        const Rect gloss{inner.x + insetX, inner.y + 1.0f, inner.w - 2.0f * insetX, glossH};
        const u8 topA = light ? u8{155} : u8{88};
        const u8 botA = light ? u8{22} : u8{12};
        roundRectV(dl, s, gloss, std::min(innerR, glossH * 0.5f), Color{255, 255, 255, topA}, Color{255, 255, 255, botA});
    }
}

void wiiCircleButton(DrawList& dl, const AtlasShapes& s, float cx, float cy, float r, Color fill, Color border,
                     bool focused, Color glow) {
    if (r <= 0.0f) return;
    const bool light = isLight(fill);

    // Soft drop shadow
    circle(dl, s, cx, cy + 2.5f, r + 0.5f, Color{0, 0, 0, focused ? u8{48} : u8{28}});

    // Multi-ring cyan focus halo
    if (focused) {
        circle(dl, s, cx, cy, r + 5.0f, withAlpha(glow, 52));
        circle(dl, s, cx, cy, r + 2.4f, withAlpha(glow, 225));
    }

    // Metallic gradient outer ring (top-lit silver/cyan bevel)
    const Color rimBase = focused ? shiftLum(glow, 38) : border;
    quadV(dl, Rect{cx - r, cy - r, 2.0f * r, 2.0f * r}, s.circle, shiftLum(rimBase, 26), shiftLum(rimBase, -20));

    const float ir = r - 1.8f;
    if (ir > 0.0f) {
        const Color topC = shiftLum(fill, light ? 16 : 26);
        const Color botC = shiftLum(fill, light ? -22 : -18);
        quadV(dl, Rect{cx - ir, cy - ir, 2.0f * ir, 2.0f * ir}, s.circle, topC, botC);

        // Subtle lower bounce highlight inside orb
        const float bx = ir * 0.68f, by = ir * 0.34f;
        quadV(dl, Rect{cx - bx, cy + ir - 2.0f * by - 1.0f, 2.0f * bx, 2.0f * by}, s.circle, Color{255, 255, 255, 0},
              Color{255, 255, 255, light ? u8{65} : u8{38}});

        // Glossy upper crescent sheen
        const float gx = ir * 0.74f, gy = ir * 0.44f;
        const u8 topA = light ? u8{165} : u8{96};
        quadV(dl, Rect{cx - gx, cy - ir + 1.2f, 2.0f * gx, 2.0f * gy}, s.circle, Color{255, 255, 255, topA},
              Color{255, 255, 255, 14});
    }
}

void wiiPanel(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color bg, Color border) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const bool light = isLight(bg);

    // Soft 2-layer drop shadow (kept within +3 px of card bounds)
    roundRect(dl, s, Rect{r.x - 1.5f, r.y + 2.5f, r.w + 3.0f, r.h + 0.5f}, radius + 2.0f, Color{0, 0, 0, 36});
    roundRect(dl, s, Rect{r.x, r.y + 1.5f, r.w, r.h + 0.5f}, radius + 1.0f, Color{0, 0, 0, 26});

    // Metallic vertical-gradient outer bevel rim
    roundRectV(dl, s, Rect{r.x - 1.5f, r.y - 1.5f, r.w + 3.0f, r.h + 3.0f}, radius + 1.5f, shiftLum(border, 22),
               shiftLum(border, -16));

    // Smooth vertical gradient card surface
    const Color topC = shiftLum(bg, light ? 8 : 10);
    const Color botC = shiftLum(bg, light ? -8 : -6);
    roundRectV(dl, s, r, radius, topC, botC);

    // Subtle top glass sheen
    const float sheenH = std::min(32.0f, r.h * 0.20f);
    if (sheenH >= 6.0f && r.w > 8.0f) {
        roundRectV(dl, s, Rect{r.x + 2.0f, r.y + 1.5f, r.w - 4.0f, sheenH}, std::max(0.0f, radius - 2.0f),
                   Color{255, 255, 255, light ? u8{110} : u8{28}}, Color{255, 255, 255, 0});
    }
}

void wiiBar(DrawList& dl, const AtlasShapes& s, Rect r, Color base, Color border, Color accent, bool accentAtBottom) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const bool light = isLight(base);
    const Color topC = shiftLum(base, light ? 6 : 10);
    const Color botC = shiftLum(base, light ? -12 : -8);
    fillRectV(dl, s, r, topC, botC);
    if (accentAtBottom) {
        // Subtle cyan ambient glow rising slightly from the bottom accent line
        fillRectV(dl, s, Rect{r.x, r.y + r.h - 10.0f, r.w, 8.0f}, withAlpha(accent, 0),
                  withAlpha(accent, light ? u8{26} : u8{36}));
        fillRect(dl, s, Rect{r.x, r.y + r.h - 2.0f, r.w, 2.0f}, accent);
        fillRect(dl, s, Rect{r.x, r.y + r.h - 3.0f, r.w, 1.0f}, withAlpha(border, 90));
        fillRectV(dl, s, Rect{r.x, r.y + r.h, r.w, 5.0f}, Color{0, 0, 0, 30}, Color{0, 0, 0, 0});
    } else {
        fillRectV(dl, s, Rect{r.x, r.y - 5.0f, r.w, 5.0f}, Color{0, 0, 0, 0}, Color{0, 0, 0, 28});
        fillRect(dl, s, Rect{r.x, r.y, r.w, 2.0f}, accent);
        // Subtle cyan ambient glow bleeding down into the bottom bar
        fillRectV(dl, s, Rect{r.x, r.y + 2.0f, r.w, 8.0f}, withAlpha(accent, light ? u8{28} : u8{38}),
                  withAlpha(accent, 0));
        fillRect(dl, s, Rect{r.x, r.y + 2.0f, r.w, 1.0f}, Color{255, 255, 255, light ? u8{140} : u8{40}});
    }
}

void wiiProgressBar(DrawList& dl, const AtlasShapes& s, Rect r, float fraction, Color track, Color fill, Color border) {
    if (r.w <= 0.0f || r.h <= 0.0f) return;
    const float rad = r.h * 0.5f;
    // Recessed track with subtle border
    roundRect(dl, s, Rect{r.x - 1.0f, r.y - 1.0f, r.w + 2.0f, r.h + 2.0f}, rad + 1.0f, border);
    roundRectV(dl, s, r, rad, shiftLum(track, -12), shiftLum(track, 6));
    const float clamped = std::clamp(fraction, 0.0f, 1.0f);
    const float fillW = r.w * clamped;
    if (fillW >= 2.0f) {
        const Rect f{r.x, r.y, std::max(fillW, std::min(r.w, r.h)), r.h};
        roundRectV(dl, s, f, rad, shiftLum(fill, 24), shiftLum(fill, -18));
        const float sheenH = f.h * 0.45f;
        if (sheenH >= 2.0f) {
            roundRectV(dl, s, Rect{f.x + 1.5f, f.y + 1.0f, std::max(0.0f, f.w - 3.0f), sheenH}, sheenH * 0.5f,
                       Color{255, 255, 255, 130}, Color{255, 255, 255, 16});
        }
    }
}

}  // namespace nl::gfx

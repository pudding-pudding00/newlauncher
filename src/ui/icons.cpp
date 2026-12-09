#include "ui/icons.hpp"

#include <cmath>

namespace nl::ui {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kDegToRad = kPi / 180.0f;

Color withAlpha(Color c, u8 a) { return Color{c.r, c.g, c.b, a}; }

// Draws a smooth curved arc centered at (cx, cy) with radius r, thickness t, from deg0 to deg1 (0 = right, -90 = up).
void drawArc(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, float r, float thickness, float deg0,
             float deg1, int segments, Color c) {
    if (segments <= 0 || r <= 0.0f) return;
    const float step = (deg1 - deg0) / static_cast<float>(segments);
    for (int i = 0; i < segments; ++i) {
        const float a0 = (deg0 + step * static_cast<float>(i)) * kDegToRad;
        const float a1 = (deg0 + step * static_cast<float>(i + 1)) * kDegToRad;
        const float am = 0.5f * (a0 + a1);
        const float x0 = cx + r * std::cos(a0), y0 = cy + r * std::sin(a0);
        const float x1 = cx + r * std::cos(a1), y1 = cy + r * std::sin(a1);
        const float mx = 0.5f * (x0 + x1), my = 0.5f * (y0 + y1);
        const float segLen = std::hypot(x1 - x0, y1 - y0) + 0.6f;
        gfx::fillQuadRotated(dl, s, mx, my, segLen, thickness, am + kPi * 0.5f, c);
    }
    // Rounded end caps
    const float rad0 = deg0 * kDegToRad, rad1 = deg1 * kDegToRad;
    const float capR = thickness * 0.5f;
    gfx::circle(dl, s, cx + r * std::cos(rad0), cy + r * std::sin(rad0), capR, c);
    gfx::circle(dl, s, cx + r * std::cos(rad1), cy + r * std::sin(rad1), capR, c);
}

}  // namespace

void drawIconHome(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    // Chimney on right slope
    gfx::roundRect(dl, s, gfx::Rect{cx + 3.5f, cy - 9.0f, 3.2f, 6.5f}, 1.0f, fg);
    // Pitched triangular roof with classic Wii overhang
    gfx::fillTriangle(dl, s, cx, cy - 11.0f, cx - 12.0f, cy - 0.5f, cx + 12.0f, cy - 0.5f, fg);
    // House body
    gfx::roundRect(dl, s, gfx::Rect{cx - 8.0f, cy - 1.5f, 16.0f, 11.0f}, 2.0f, fg);
    // Doorway cutout
    gfx::roundRect(dl, s, gfx::Rect{cx - 2.6f, cy + 2.5f, 5.2f, 7.2f}, 1.8f, bg);
}

void drawIconGear(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg, float scale) {
    const float toothW = 4.2f * scale;
    const float toothL = 22.0f * scale;
    // 8 evenly spaced teeth (0°, 45°, 90°, 135°)
    gfx::fillQuadRotated(dl, s, cx, cy, toothW, toothL, 0.0f, fg);
    gfx::fillQuadRotated(dl, s, cx, cy, toothW, toothL, kPi * 0.25f, fg);
    gfx::fillQuadRotated(dl, s, cx, cy, toothW, toothL, kPi * 0.50f, fg);
    gfx::fillQuadRotated(dl, s, cx, cy, toothW, toothL, kPi * 0.75f, fg);
    // Outer ring & center hub cutout
    gfx::circle(dl, s, cx, cy, 8.4f * scale, fg);
    gfx::circle(dl, s, cx, cy, 4.2f * scale, bg);
}

void drawIconTheme(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, bool dark, Color fg, Color bg) {
    if (dark) {
        // Crescent moon + tiny sparkle star
        gfx::circle(dl, s, cx - 1.0f, cy, 8.8f, fg);
        gfx::circle(dl, s, cx + 3.4f, cy - 2.4f, 7.4f, bg);
        drawIconStar(dl, s, cx + 6.5f, cy - 5.5f, 3.2f, fg);
    } else {
        // Crisp 8-ray sun
        for (int i = 0; i < 4; ++i) {
            gfx::fillQuadRotated(dl, s, cx, cy, 2.4f, 20.5f, static_cast<float>(i) * (kPi * 0.25f), fg);
        }
        gfx::circle(dl, s, cx, cy, 6.8f, bg);
        gfx::circle(dl, s, cx, cy, 5.3f, fg);
    }
}

void drawIconWifi(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float bottomY, WifiStatus status,
                  float animMs, const Theme& t) {
    constexpr Color kWarn{235, 165, 32, 255};
    const int runner = static_cast<int>(animMs / 240.0f) % 5;  // 0..3 active, 4 = pause
    const float baseY = bottomY - 2.5f;

    auto waveColor = [&](int level) -> Color {
        if (status == WifiStatus::Connected) return t.accent;
        if (status == WifiStatus::Limited) return level <= 1 ? t.accent : t.barBorder;
        if (status == WifiStatus::Connecting) return (runner < 4 && level <= runner) ? t.accent : t.barBorder;
        return t.barBorder;
    };

    // Base signal dot (level 0)
    gfx::circle(dl, s, cx, baseY, 2.2f, waveColor(0));
    // Three concentric curved Wi-Fi arcs (levels 1, 2, 3)
    drawArc(dl, s, cx, baseY, 6.2f, 2.2f, -135.0f, -45.0f, 5, waveColor(1));
    drawArc(dl, s, cx, baseY, 10.6f, 2.2f, -135.0f, -45.0f, 6, waveColor(2));
    drawArc(dl, s, cx, baseY, 15.0f, 2.2f, -135.0f, -45.0f, 7, waveColor(3));

    // Status indicator badge
    if (status == WifiStatus::Disconnected) {
        gfx::circle(dl, s, cx + 10.0f, bottomY - 14.0f, 3.6f, t.bar);
        gfx::circle(dl, s, cx + 10.0f, bottomY - 14.0f, 2.8f, t.danger);
    } else if (status == WifiStatus::Limited) {
        gfx::circle(dl, s, cx + 10.0f, bottomY - 14.0f, 3.6f, t.bar);
        gfx::circle(dl, s, cx + 10.0f, bottomY - 14.0f, 2.8f, kWarn);
    }
}

void drawIconStar(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, float radius, Color c) {
    if (radius <= 0.0f) return;
    const float innerR = radius * 0.42f;
    for (int i = 0; i < 5; ++i) {
        const float aTip = (-90.0f + static_cast<float>(i) * 72.0f) * kDegToRad;
        const float aLeft = (-90.0f + static_cast<float>(i) * 72.0f - 36.0f) * kDegToRad;
        const float aRight = (-90.0f + static_cast<float>(i) * 72.0f + 36.0f) * kDegToRad;
        gfx::fillTriangle(dl, s, cx, cy, cx + radius * std::cos(aTip), cy + radius * std::sin(aTip),
                          cx + innerR * std::cos(aRight), cy + innerR * std::sin(aRight), c);
        gfx::fillTriangle(dl, s, cx, cy, cx + innerR * std::cos(aLeft), cy + innerR * std::sin(aLeft),
                          cx + radius * std::cos(aTip), cy + radius * std::sin(aTip), c);
    }
}

void drawIconLock(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    // Rounded shackle
    gfx::circle(dl, s, cx, cy - 2.6f, 4.2f, fg);
    gfx::circle(dl, s, cx, cy - 2.6f, 2.3f, bg);
    gfx::fillRect(dl, s, gfx::Rect{cx - 4.2f, cy - 2.6f, 1.9f, 3.0f}, fg);
    gfx::fillRect(dl, s, gfx::Rect{cx + 2.3f, cy - 2.6f, 1.9f, 3.0f}, fg);
    // Lock body
    gfx::roundRect(dl, s, gfx::Rect{cx - 5.2f, cy - 0.8f, 10.4f, 7.6f}, 2.0f, fg);
    // Keyhole cutout
    gfx::circle(dl, s, cx, cy + 2.5f, 1.3f, bg);
    gfx::fillRect(dl, s, gfx::Rect{cx - 0.65f, cy + 2.8f, 1.3f, 2.2f}, bg);
}

void drawIconHomebrew(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    (void)bg;
    // Classic Wii Homebrew Channel wave base
    gfx::roundRect(dl, s, gfx::Rect{cx - 12.5f, cy + 4.5f, 25.0f, 6.0f}, 3.0f, fg);
    gfx::circle(dl, s, cx - 6.0f, cy + 5.0f, 4.5f, fg);
    gfx::circle(dl, s, cx + 5.0f, cy + 5.5f, 4.0f, fg);
    // Rising glossy bubbles with tiny specular highlights
    const Color glint = withAlpha(Color{255, 255, 255, 255}, 150);
    gfx::circle(dl, s, cx - 6.5f, cy - 2.5f, 4.8f, fg);
    gfx::circle(dl, s, cx - 8.0f, cy - 4.0f, 1.4f, glint);
    gfx::circle(dl, s, cx + 5.5f, cy - 5.0f, 3.8f, fg);
    gfx::circle(dl, s, cx + 4.3f, cy - 6.2f, 1.1f, glint);
    gfx::circle(dl, s, cx + 0.5f, cy - 11.2f, 2.5f, fg);
}

void drawIconWiiMenu(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    // Classic 2x2 rounded Wii Channel tiles with subtle inner bevel
    const Color sheen = withAlpha(bg, 65);
    const float w = 10.2f, h = 8.0f, gap = 2.6f;
    for (int r = 0; r < 2; ++r) {
        for (int c = 0; c < 2; ++c) {
            const float x = cx - w - gap * 0.5f + static_cast<float>(c) * (w + gap);
            const float y = cy - h - gap * 0.5f + static_cast<float>(r) * (h + gap);
            gfx::roundRect(dl, s, gfx::Rect{x, y, w, h}, 2.6f, fg);
            gfx::roundRect(dl, s, gfx::Rect{x + 1.5f, y + 1.2f, w - 3.0f, 2.4f}, 1.2f, sheen);
        }
    }
}

void drawIconPower(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    gfx::circle(dl, s, cx, cy + 1.2f, 10.5f, fg);
    gfx::circle(dl, s, cx, cy + 1.2f, 6.8f, bg);
    gfx::fillRect(dl, s, gfx::Rect{cx - 4.6f, cy - 11.0f, 9.2f, 9.5f}, bg);
    gfx::roundRect(dl, s, gfx::Rect{cx - 2.0f, cy - 11.5f, 4.0f, 12.0f}, 2.0f, fg);
}

void drawIconDisc(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    gfx::circle(dl, s, cx, cy, 12.0f, fg);
    // Subtle diagonal specular reflection band across optical disc
    const Color sheen = withAlpha(bg, 75);
    gfx::fillQuadRotated(dl, s, cx - 3.5f, cy - 3.5f, 16.0f, 3.0f, -kPi * 0.25f, sheen);
    // Clamping ring and spindle hole
    gfx::circle(dl, s, cx, cy, 5.2f, bg);
    gfx::circle(dl, s, cx, cy, 3.8f, fg);
    gfx::circle(dl, s, cx, cy, 2.2f, bg);
}

void drawIconBack(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg) {
    // Crisp left-pointing chevron
    gfx::fillQuadRotated(dl, s, cx - 1.0f, cy - 3.2f, 8.5f, 2.4f, -kPi * 0.25f, fg);
    gfx::fillQuadRotated(dl, s, cx - 1.0f, cy + 3.2f, 8.5f, 2.4f, kPi * 0.25f, fg);
    gfx::circle(dl, s, cx - 3.8f, cy, 1.2f, fg);
}

void drawIconPlay(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, float radius, Color fg) {
    gfx::fillTriangle(dl, s, cx - radius * 0.65f, cy - radius * 0.85f, cx + radius * 0.95f, cy,
                      cx - radius * 0.65f, cy + radius * 0.85f, fg);
}

void drawIconSearch(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg) {
    // Crisp magnifying glass: outer ring, inner lens cutout, angled rounded handle.
    const float lx = cx - 2.0f, ly = cy - 2.0f;
    gfx::circle(dl, s, lx, ly, 6.4f, fg);
    gfx::circle(dl, s, lx, ly, 4.0f, bg);
    gfx::fillQuadRotated(dl, s, cx + 4.4f, cy + 4.4f, 7.6f, 2.6f, kPi * 0.25f, fg);
    gfx::circle(dl, s, cx + 7.0f, cy + 7.0f, 1.3f, fg);
}

void drawIconSettingsCategory(gfx::DrawList& dl, const gfx::AtlasShapes& s, int categoryIndex, float cx, float cy,
                              Color fg, Color bg) {
    switch (categoryIndex) {
        case 0: {  // Appearance & Audio: glossy screen + sparkle
            gfx::roundRect(dl, s, gfx::Rect{cx - 9.5f, cy - 7.5f, 19.0f, 12.5f}, 2.6f, fg);
            gfx::roundRect(dl, s, gfx::Rect{cx - 7.5f, cy - 5.5f, 15.0f, 8.5f}, 1.5f, bg);
            gfx::fillRect(dl, s, gfx::Rect{cx - 2.2f, cy + 5.0f, 4.4f, 2.5f}, fg);
            gfx::roundRect(dl, s, gfx::Rect{cx - 5.5f, cy + 7.0f, 11.0f, 2.0f}, 1.0f, fg);
            drawIconStar(dl, s, cx, cy - 1.3f, 3.4f, fg);
            break;
        }
        case 1: {  // Library & Covers: 2x2 game cover cases
            const float w = 6.8f, h = 8.4f, gap = 2.4f;
            for (int r = 0; r < 2; ++r) {
                for (int c = 0; c < 2; ++c) {
                    const float x = cx - w - gap * 0.5f + static_cast<float>(c) * (w + gap);
                    const float y = cy - h - gap * 0.5f + static_cast<float>(r) * (h + gap);
                    gfx::roundRect(dl, s, gfx::Rect{x, y, w, h}, 1.8f, fg);
                    gfx::fillRect(dl, s, gfx::Rect{x + 1.2f, y + 1.2f, w - 2.4f, 1.8f}, bg);
                }
            }
            break;
        }
        case 2: {  // Games & Emulators: classic D-pad + A/B buttons
            gfx::roundRect(dl, s, gfx::Rect{cx - 10.5f, cy - 6.0f, 21.0f, 12.0f}, 5.5f, fg);
            // D-pad cutout left
            gfx::fillRect(dl, s, gfx::Rect{cx - 6.8f, cy - 1.2f, 5.4f, 2.4f}, bg);
            gfx::fillRect(dl, s, gfx::Rect{cx - 5.3f, cy - 2.7f, 2.4f, 5.4f}, bg);
            // A/B buttons cutout right
            gfx::circle(dl, s, cx + 3.4f, cy + 1.2f, 1.6f, bg);
            gfx::circle(dl, s, cx + 6.4f, cy - 1.4f, 1.6f, bg);
            break;
        }
        case 3: {  // Saves & Cloud: fluffy Wii cloud
            gfx::roundRect(dl, s, gfx::Rect{cx - 9.0f, cy - 0.5f, 18.0f, 7.5f}, 3.7f, fg);
            gfx::circle(dl, s, cx - 4.5f, cy - 1.5f, 4.6f, fg);
            gfx::circle(dl, s, cx + 1.0f, cy - 3.6f, 5.6f, fg);
            gfx::circle(dl, s, cx + 6.2f, cy - 0.2f, 3.8f, fg);
            // Small save/sync dot inside
            gfx::circle(dl, s, cx, cy + 1.8f, 2.0f, bg);
            break;
        }
        case 4: {  // Network & Tools: curved Wi-Fi waves
            const float by = cy + 6.5f;
            gfx::circle(dl, s, cx, by, 2.0f, fg);
            drawArc(dl, s, cx, by, 5.8f, 2.1f, -135.0f, -45.0f, 5, fg);
            drawArc(dl, s, cx, by, 10.2f, 2.1f, -135.0f, -45.0f, 6, fg);
            drawArc(dl, s, cx, by, 14.5f, 2.1f, -135.0f, -45.0f, 7, fg);
            break;
        }
        case 5:  // System & Maintenance: precision 8-tooth gear
        default:
            drawIconGear(dl, s, cx, cy, fg, bg, 0.86f);
            break;
    }
}

}  // namespace nl::ui

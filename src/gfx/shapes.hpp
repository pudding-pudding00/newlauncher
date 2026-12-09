#pragma once
// Formen aus dem UI-Atlas: ein weißer Block für Flächen, ein geglätteter Kreis für Rundungen.
// So bleiben Flächen, Rundungen und Text in einer Textur und damit in einem Draw-Call.

#include "gfx/draw_list.hpp"

namespace nl::gfx {

struct AtlasShapes {
    UvRect white;   // Innenbereich eines vollständig deckenden Blocks
    UvRect circle;  // vollständiger Kreis mit geglättetem Rand
};

void fillRect(DrawList& dl, const AtlasShapes& s, Rect r, Color c);
// Vertical gradient quad (top -> bottom) in the same UI-atlas batch.
void fillRectV(DrawList& dl, const AtlasShapes& s, Rect r, Color top, Color bottom);
// 7 Quads: Mittelstreifen, linker und rechter Streifen, 4 Kreisviertel. Radius wird auf
// min(w, h) / 2 geklemmt; Radius 0 ergibt ein Quad, leere Rechtecke keins.
void roundRect(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color c);
// Rounded rectangle with a vertical gradient (top -> bottom).
void roundRectV(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color top, Color bottom);
void circle(DrawList& dl, const AtlasShapes& s, float cx, float cy, float r, Color c);
// Solid triangle in the UI-atlas batch (useful for arrows, roofs, play symbols, stars).
void fillTriangle(DrawList& dl, const AtlasShapes& s, float x0, float y0, float x1, float y1, float x2, float y2,
                  Color c);
// Rotated rectangle centered at (cx, cy) with dimensions (w, h) and angle in radians.
void fillQuadRotated(DrawList& dl, const AtlasShapes& s, float cx, float cy, float w, float h, float angleRad, Color c);
// Textured rounded rectangle (11 quads in a single texture batch) with exact UV interpolation.
// When silhouette is true, emits silhouette quads (texture alpha * vertex color) for rounded focus rings.
void roundTexturedRect(DrawList& dl, TextureId tex, Rect r, UvRect uv, float radius, Color c, bool silhouette = false);

// Wii-style glossy UI primitives (all in the single UI-atlas batch):
// Glossy pill / rounded button with drop shadow, metallic bevel rim, vertical gradient, bottom bounce-light, and glass sheen.
void wiiButton(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color fill, Color border, bool focused,
               Color glow);
// Circular Wii System Menu orb button (HOME / Settings) with drop shadow, metallic bevel rim, and glossy crescent sheen.
void wiiCircleButton(DrawList& dl, const AtlasShapes& s, float cx, float cy, float r, Color fill, Color border,
                     bool focused, Color glow);
// Floating Wii-style panel/dialog card with soft shadow, metallic bevel rim, inner highlight, and subtle top sheen.
void wiiPanel(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color bg, Color border);
// Glossy Wii top/bottom bar with subtle metallic gradient, cyan accent stripe, and soft ambient glow.
void wiiBar(DrawList& dl, const AtlasShapes& s, Rect r, Color base, Color border, Color accent, bool accentAtBottom);
// Glossy Wii-style pill progress bar (fraction clamped to 0..1).
void wiiProgressBar(DrawList& dl, const AtlasShapes& s, Rect r, float fraction, Color track, Color fill, Color border);

}  // namespace nl::gfx

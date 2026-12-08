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

// Wii-style glossy UI primitives (all in the single UI-atlas batch):
// Glossy pill / rounded button with drop shadow, silver/accent rim, vertical gradient, and top glass sheen.
void wiiButton(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color fill, Color border, bool focused,
               Color glow);
// Circular Wii System Menu orb button (HOME / Settings) with drop shadow, metallic rim, and glossy sheen.
void wiiCircleButton(DrawList& dl, const AtlasShapes& s, float cx, float cy, float r, Color fill, Color border,
                     bool focused, Color glow);
// Floating Wii-style panel/dialog card with soft shadow, crisp rim, and subtle top sheen.
void wiiPanel(DrawList& dl, const AtlasShapes& s, Rect r, float radius, Color bg, Color border);
// Glossy Wii top/bottom bar with subtle vertical gradient and cyan accent line.
void wiiBar(DrawList& dl, const AtlasShapes& s, Rect r, Color base, Color border, Color accent, bool accentAtBottom);

}  // namespace nl::gfx

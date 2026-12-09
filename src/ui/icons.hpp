#pragma once
// Procedural Wii-era vector icons drawn in the single UI-atlas batch (zero extra draw calls).

#include "core/theme.hpp"
#include "gfx/draw_list.hpp"
#include "gfx/shapes.hpp"
#include "ui/scene.hpp"

namespace nl::ui {

// Classic Wii HOME house with pitched roof, chimney, and doorway cutout.
void drawIconHome(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);

// Precision 8-tooth gear icon for Settings / System.
void drawIconGear(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg,
                  float scale = 1.0f);

// Theme toggle icon: 8-ray sun in light mode, crescent moon + star in dark mode.
void drawIconTheme(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, bool dark, Color fg, Color bg);

// Curved 3-arc Wi-Fi signal icon centered horizontally at cx, resting on bottomY.
void drawIconWifi(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float bottomY, WifiStatus status,
                  float animMs, const Theme& t);

// Crisp 5-pointed star (used for Favorites badges and buttons).
void drawIconStar(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, float radius, Color c);

// Rounded-shackle padlock with keyhole cutout.
void drawIconLock(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);

// HOME menu icons (sized for ~50 px glossy Wii orbs).
void drawIconHomebrew(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);
void drawIconWiiMenu(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);
void drawIconPower(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);
void drawIconDisc(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);

// Small UI action icons (buttons & navigation).
void drawIconBack(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg);
void drawIconPlay(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, float radius, Color fg);
void drawIconSearch(gfx::DrawList& dl, const gfx::AtlasShapes& s, float cx, float cy, Color fg, Color bg);

// Settings hub category icons (0=Appearance, 1=Library, 2=Games, 3=Saves, 4=Network, 5=System).
void drawIconSettingsCategory(gfx::DrawList& dl, const gfx::AtlasShapes& s, int categoryIndex, float cx, float cy,
                              Color fg, Color bg);

}  // namespace nl::ui

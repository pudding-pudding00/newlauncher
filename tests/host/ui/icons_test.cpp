#include "ui/icons.hpp"

#include <doctest/doctest.h>

using namespace nl;
using namespace nl::ui;

namespace {
const gfx::AtlasShapes kShapes{gfx::UvRect{0.0f, 0.0f, 0.01f, 0.01f}, gfx::UvRect{0.5f, 0.5f, 0.6f, 0.6f}};
}

TEST_CASE("procedural Wii-era icons render in a single UI-atlas batch") {
    gfx::DrawList dl(512, 8);
    const Theme& t = lightTheme();
    const Color fg = t.text;
    const Color bg = t.tile;

    drawIconHome(dl, kShapes, 40, 40, fg, bg);
    drawIconGear(dl, kShapes, 80, 40, fg, bg);
    drawIconTheme(dl, kShapes, 120, 40, false, fg, bg);
    drawIconTheme(dl, kShapes, 160, 40, true, fg, bg);
    drawIconWifi(dl, kShapes, 200, 50, WifiStatus::Connected, 0.0f, t);
    drawIconWifi(dl, kShapes, 240, 50, WifiStatus::Connecting, 500.0f, t);
    drawIconWifi(dl, kShapes, 280, 50, WifiStatus::Limited, 0.0f, t);
    drawIconWifi(dl, kShapes, 320, 50, WifiStatus::Disconnected, 0.0f, t);
    drawIconStar(dl, kShapes, 360, 40, 8.0f, t.accent);
    drawIconLock(dl, kShapes, 400, 40, fg, bg);
    drawIconHomebrew(dl, kShapes, 40, 100, fg, bg);
    drawIconWiiMenu(dl, kShapes, 80, 100, fg, bg);
    drawIconPower(dl, kShapes, 120, 100, fg, bg);
    drawIconDisc(dl, kShapes, 160, 100, fg, bg);
    drawIconBack(dl, kShapes, 200, 100, fg);
    drawIconPlay(dl, kShapes, 240, 100, 6.0f, fg);
    drawIconSearch(dl, kShapes, 280, 100, fg, bg);
    for (int cat = 0; cat < 6; ++cat) {
        drawIconSettingsCategory(dl, kShapes, cat, 40.0f + static_cast<float>(cat) * 40.0f, 160.0f, fg, bg);
    }

    CHECK(dl.quadCount() > 100);
    CHECK(dl.droppedQuads() == 0);
    REQUIRE(dl.batches().size() == 1);
    CHECK(dl.batches()[0].texture == 0);
}

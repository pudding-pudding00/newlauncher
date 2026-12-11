#include <doctest/doctest.h>

#include "core/categories.hpp"
#include "core/config.hpp"
#include "core/game_manage.hpp"
#include "core/hidden_games.hpp"
#include "core/settings_model.hpp"
#include "gfx/draw_list.hpp"
#include "support/fake_font.hpp"
#include "ui/details_scene.hpp"
#include "ui/jump_bar.hpp"
#include "ui/layout.hpp"
#include "ui/main_scene.hpp"

using namespace nl;
using namespace nl::ui;

namespace {
const gfx::AtlasShapes kShapes{gfx::UvRect{0, 0, 0.01f, 0.01f}, gfx::UvRect{0.5f, 0.5f, 0.6f, 0.6f}};

struct UiFixture {
    gfx::FontSet fonts = test::fakeFontSet(8, 16);
    UiContext ctx;
    UiFixture() {
        ctx.theme = &lightTheme();
        ctx.fonts = &fonts;
        ctx.shapes = &kShapes;
    }
};

Game makeGame(Console c, const char* key, const char* title, const char* path = "roms/nes/a.nes") {
    Game g{};
    g.console = c;
    g.key = key;
    g.title = title;
    g.year = 1996;
    g.players = 1;
    g.path = path;
    g.device = 0;
    return g;
}
}  // namespace

TEST_CASE("M36: config round-trips [ui] view and [library] show_hidden") {
    const IniDoc ini = IniDoc::parse("[library]\nshow_hidden = 1\n[ui]\nview = list\n");
    Config c = configFromIni(ini);
    CHECK(c.showHidden);
    CHECK(c.gridDensity == GridDensity::List);

    stepSetting(c, SettingRow::GridView, 1);  // list -> compact
    CHECK(c.gridDensity == GridDensity::Compact);
    stepSetting(c, SettingRow::ShowHidden, 1);  // true -> false
    CHECK_FALSE(c.showHidden);

    const std::string text = configToIniText(c, defaultConfigText());
    const Config rt = configFromIni(IniDoc::parse(text));
    CHECK(rt.gridDensity == GridDensity::Compact);
    CHECK_FALSE(rt.showHidden);
}

TEST_CASE("M36: gridMetrics supports Compact, Normal, Large, and List") {
    CHECK(gridMetrics(854.0f, 5.0f / 7.0f, GridDensity::Compact).columns == 8);
    CHECK(gridMetrics(854.0f, 5.0f / 7.0f, GridDensity::Normal).columns == 6);
    CHECK(gridMetrics(854.0f, 5.0f / 7.0f, GridDensity::Large).columns == 4);
    const GridMetrics list = gridMetrics(854.0f, 10.0f / 7.0f, GridDensity::List);
    CHECK(list.columns == 1);
    CHECK(list.tileH == 44.0f);  // fixed row height regardless of coverAspect
}

TEST_CASE("M36: MainScene hides games unless showHidden is enabled, renders List mode, and picks random") {
    const Game games[] = {
        makeGame(Console::Wii, "RMCP01", "Mario Kart Wii"),
        makeGame(Console::Wii, "RMGP01", "Super Mario Galaxy"),
        makeGame(Console::Wii, "RSBP01", "Super Smash Bros. Brawl"),
    };
    Library lib{games, {}, {}};
    MainScene scene(lib);
    UiFixture ui;
    InputFrame in{};
    SceneRequests req{};
    scene.update(ui.ctx, in, 16.0f, req);
    CHECK(scene.grid().count() == 3);

    HiddenGames hidden;
    hidden.setHidden("RMGP01", true);
    scene.setHiddenGames(&hidden, false);
    CHECK(scene.grid().count() == 2);

    scene.setHiddenGames(&hidden, true);
    CHECK(scene.grid().count() == 3);

    scene.setGridDensity(GridDensity::List);
    CHECK(scene.grid().count() == 3);
    gfx::DrawList dl(4096, 16);
    scene.draw(ui.ctx, dl);
    CHECK(dl.vertices().size() > 0);

    const Game* picked = scene.pickRandom(12345);
    REQUIRE(picked != nullptr);
    CHECK(scene.focusIndex() >= 0);
}

TEST_CASE("M36: JumpBar + / R triggers PickRandom") {
    const Game games[] = {makeGame(Console::Wii, "RMCP01", "Mario Kart Wii")};
    Library lib{games, {}, {}};
    MainScene mainScene(lib);
    JumpBar bar(mainScene);
    UiFixture ui;
    bar.onEnter();

    InputFrame in{};
    in.actions = 1u << static_cast<u32>(Action::NextConsole);
    SceneRequests req{};
    bar.update(ui.ctx, in, 16.0f, req);
    CHECK(req.command == AppCommand::PickRandom);
    CHECK(req.pop);
}

TEST_CASE("M36: DetailsScene supports Hide, Delete, and + New Category") {
    const Game g = makeGame(Console::Wii, "RMCP01", "Mario Kart Wii", "wbfs/MKW/RMCP01.wbfs");
    DetailsScene details;
    details.setAllowManage(true);
    details.open(g, false, 0);
    details.setCanDelete(true);
    details.setCategories({"Party"}, {false});
    UiFixture ui;

    // Down from Start (0) -> Hide (kFocusHide), Confirm -> ToggleHidden
    InputFrame down{};
    down.actions = 1u << static_cast<u32>(Action::Down);
    SceneRequests req{};
    details.update(ui.ctx, down, 16.0f, req);
    CHECK(details.focusedButton() == DetailsScene::kFocusHide);

    InputFrame confirm{};
    confirm.actions = 1u << static_cast<u32>(Action::Confirm);
    details.update(ui.ctx, confirm, 16.0f, req);
    CHECK(req.command == AppCommand::ToggleHidden);

    // Right from Hide -> Delete (kFocusDelete), Confirm -> DeleteGame
    InputFrame right{};
    right.actions = 1u << static_cast<u32>(Action::Right);
    req = {};
    details.update(ui.ctx, right, 16.0f, req);
    CHECK(details.focusedButton() == DetailsScene::kFocusDelete);
    details.update(ui.ctx, confirm, 16.0f, req);
    CHECK(req.command == AppCommand::DeleteGame);

    // Up -> button 1, Up -> Categories, Right -> "+ New Category", Confirm -> NewCategory
    InputFrame up{};
    up.actions = 1u << static_cast<u32>(Action::Up);
    req = {};
    details.update(ui.ctx, up, 16.0f, req);
    details.update(ui.ctx, up, 16.0f, req);
    CHECK(details.focusedButton() == DetailsScene::kFocusCategories);
    details.update(ui.ctx, right, 16.0f, req);
    details.update(ui.ctx, confirm, 16.0f, req);
    CHECK(req.command == AppCommand::NewCategory);
}

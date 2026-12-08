#include "ui/wad_scene.hpp"

#include <doctest/doctest.h>

using namespace nl;
using namespace nl::ui;

namespace {
InputFrame press(Action a) {
    InputFrame in;
    in.actions = 1u << static_cast<u32>(a);
    return in;
}
}  // namespace

TEST_CASE("WadScene: switches targets, tabs, moves selection, and triggers actions") {
    WadScene scene;
    WadView v;
    v.target = WadTarget::EmuNand;
    v.mode = WadMode::Install;
    v.items = {
        {"a.wad", "1.2 MB", "sd:/wad/a.wad", 0, WadTitleCategory::DownloadedChannel},
        {"b.wad", "4.0 MB", "sd:/wad/b.wad", 0, WadTitleCategory::DownloadedChannel},
    };
    scene.open(v);
    CHECK(scene.selected() == 0);
    CHECK(scene.selectedItem()->label == "a.wad");

    UiContext ctx;
    SceneRequests out;

    // Move down.
    scene.update(ctx, press(Action::Down), 16.0f, out);
    CHECK(scene.selected() == 1);
    CHECK(scene.selectedItem()->label == "b.wad");

    // Confirm install.
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(out.command == AppCommand::WadActionInstall);

    // Toggle target with Favorite (button 1).
    out = {};
    scene.update(ctx, press(Action::Favorite), 16.0f, out);
    CHECK(scene.target() == WadTarget::SysNand);
    CHECK(out.command == AppCommand::WadRefresh);

    // Switch mode with Right -> Installed.
    out = {};
    scene.update(ctx, press(Action::Right), 16.0f, out);
    CHECK(scene.mode() == WadMode::Installed);
    CHECK(out.command == AppCommand::WadRefresh);

    // Confirm uninstall.
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(out.command == AppCommand::WadActionUninstall);

    // Search (button 2) triggers NAND backup.
    out = {};
    scene.update(ctx, press(Action::Search), 16.0f, out);
    CHECK(out.command == AppCommand::WadActionBackup);

    // Busy locks Back and Confirm.
    scene.setProgress(true, 0.5f, "working");
    out = {};
    scene.update(ctx, press(Action::Back), 16.0f, out);
    CHECK_FALSE(out.pop);
    CHECK(out.command == AppCommand::None);

    // Unbusy allows Back.
    scene.setProgress(false, 1.0f, "done");
    out = {};
    scene.update(ctx, press(Action::Back), 16.0f, out);
    CHECK(out.pop);
}

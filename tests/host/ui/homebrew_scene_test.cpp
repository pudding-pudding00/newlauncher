#include <doctest/doctest.h>

#include "ui/homebrew_scene.hpp"

using namespace nl;
using namespace nl::ui;

namespace {

InputFrame press(Action a) {
    InputFrame in;
    in.actions = 1u << static_cast<u32>(a);
    return in;
}

}  // namespace

TEST_CASE("HomebrewScene: navigation, launch command, and back pop") {
    HomebrewScene scene;
    UiContext ctx;

    HomebrewApp a;
    a.dirName = "app_a";
    a.device = "sd:";
    a.dolPath = "sd:/apps/app_a/boot.dol";
    a.name = "App A";

    HomebrewApp b;
    b.dirName = "app_b";
    b.device = "usb:";
    b.dolPath = "usb:/apps/app_b/boot.dol";
    b.name = "App B";

    scene.open({a, b});
    REQUIRE(scene.selected() == 0);
    REQUIRE(scene.selectedApp() != nullptr);
    CHECK(scene.selectedApp()->name == "App A");

    SceneRequests out;
    scene.update(ctx, press(Action::Down), 16.0f, out);
    CHECK(scene.selected() == 1);
    CHECK(out.sound == UiSound::Move);
    CHECK(out.command == AppCommand::None);

    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(out.command == AppCommand::LaunchHomebrew);
    CHECK(out.sound == UiSound::Confirm);

    out = {};
    scene.update(ctx, press(Action::Back), 16.0f, out);
    CHECK(out.pop);
    CHECK(out.sound == UiSound::Back);
}

TEST_CASE("HomebrewScene: empty list ignores confirm and closes on back") {
    HomebrewScene scene;
    UiContext ctx;
    scene.open({});
    CHECK(scene.selected() == -1);
    CHECK(scene.selectedApp() == nullptr);

    SceneRequests out;
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(out.command == AppCommand::None);

    out = {};
    scene.update(ctx, press(Action::Back), 16.0f, out);
    CHECK(out.pop);
}

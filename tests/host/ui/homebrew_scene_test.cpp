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
    CHECK(scene.popup() == HomebrewScene::Popup::Action);
    CHECK(scene.popupFocus() == 0);
    CHECK(out.command == AppCommand::None);
    CHECK(out.sound == UiSound::Open);

    // Confirm on default Launch button launches the app.
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(scene.popup() == HomebrewScene::Popup::None);
    CHECK(out.command == AppCommand::LaunchHomebrew);
    CHECK(out.sound == UiSound::Confirm);

    // Reopen Action popup, pick Uninstall -> opens ConfirmUninstall defaulting to Cancel.
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    REQUIRE(scene.popup() == HomebrewScene::Popup::Action);
    out = {};
    scene.update(ctx, press(Action::Right), 16.0f, out);
    CHECK(scene.popupFocus() == 1);
    CHECK(out.sound == UiSound::Move);
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(scene.popup() == HomebrewScene::Popup::ConfirmUninstall);
    CHECK(scene.popupFocus() == 0);  // safe default: Cancel
    CHECK(out.command == AppCommand::None);

    // Confirm on Cancel returns to list without uninstalling.
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(scene.popup() == HomebrewScene::Popup::None);
    CHECK(out.command == AppCommand::None);
    CHECK(out.sound == UiSound::Back);

    // Full Uninstall confirmation flow -> emits UninstallHomebrew.
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    scene.update(ctx, press(Action::Right), 16.0f, out);
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    REQUIRE(scene.popup() == HomebrewScene::Popup::ConfirmUninstall);
    out = {};
    scene.update(ctx, press(Action::Right), 16.0f, out);
    CHECK(scene.popupFocus() == 1);
    out = {};
    scene.update(ctx, press(Action::Confirm), 16.0f, out);
    CHECK(scene.popup() == HomebrewScene::Popup::None);
    CHECK(out.command == AppCommand::UninstallHomebrew);
    CHECK(out.sound == UiSound::Confirm);

    // Back in list pops the scene.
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
    CHECK(scene.popup() == HomebrewScene::Popup::None);

    out = {};
    scene.update(ctx, press(Action::Back), 16.0f, out);
    CHECK(out.pop);
}

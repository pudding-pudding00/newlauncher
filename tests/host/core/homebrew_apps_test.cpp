#include <doctest/doctest.h>

#include <string_view>

#include "core/homebrew_apps.hpp"
#include "support/dol_images.hpp"
#include "support/mem_fs.hpp"

using namespace nl;
using nl::test::MemFileSystem;

namespace {

std::vector<u8> bytesOf(std::string_view s) {
    return std::vector<u8>(s.begin(), s.end());
}

}  // namespace

TEST_CASE("homebrew_apps: parseHomebrewMetaXml extracts fields, entities, and arguments") {
    constexpr std::string_view xml = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<app version="1">
  <name>  CleanRip &amp; Tools  </name>
  <coder>emukidid</coder>
  <version>2.1.1</version>
  <short_description>Disc &lt;dumper&gt;</short_description>
  <long_description><![CDATA[Dump GameCube & Wii discs]]></long_description>
  <arguments>
    <arg>--fast</arg>
    <arg>sd:/dumps</arg>
  </arguments>
</app>)";
    const HomebrewMeta m = parseHomebrewMetaXml(xml);
    CHECK(m.name == "CleanRip & Tools");
    CHECK(m.coder == "emukidid");
    CHECK(m.version == "2.1.1");
    CHECK(m.shortDescription == "Disc <dumper>");
    CHECK(m.longDescription == "Dump GameCube & Wii discs");
    REQUIRE(m.arguments.size() == 2);
    CHECK(m.arguments[0] == "--fast");
    CHECK(m.arguments[1] == "sd:/dumps");
}

TEST_CASE("homebrew_apps: scanHomebrewApps skips self, deduplicates SD over USB, and sorts by name") {
    MemFileSystem fs;
    const auto validDol = nl::test::dolImage({{0, 0x80004000, 0x200}}, {}, 0x80004000);

    // Self folders must be skipped
    fs.addFile("sd:/apps/rivo/boot.dol", validDol);
    fs.addFile("sd:/apps/NewLauncher/boot.dol", validDol);
    fs.addFile("sd:/apps/custom_self/boot.dol", validDol);

    // App with meta.xml on SD and duplicate on USB
    fs.addFile("sd:/apps/cleanrip/boot.dol", validDol);
    fs.addFile("sd:/apps/cleanrip/meta.xml", bytesOf("<app><name>CleanRip</name><version>2.1</version></app>"));
    fs.addFile("usb:/apps/CleanRip/boot.dol", validDol);

    // App without meta.xml (fallback to folder name) and ELF-only app on USB
    fs.addFile("sd:/apps/AlphaTool/boot.dol", validDol);
    fs.addFile("usb:/apps/elfapp/boot.elf", bytesOf("\x7F""ELF"));
    fs.addFile("usb:/apps/elfapp/meta.xml", bytesOf("<app><name>Beta ELF</name></app>"));

    // Folder without boot.dol/boot.elf must be ignored
    fs.addFile("sd:/apps/emptyapp/meta.xml", bytesOf("<app><name>Broken</name></app>"));

    constexpr std::string_view kRoots[] = {"sd:", "usb:"};
    const auto apps = scanHomebrewApps(fs, kRoots, "sd:/apps/custom_self/boot.dol");
    REQUIRE(apps.size() == 3);
    CHECK(apps[0].name == "AlphaTool");
    CHECK(apps[0].device == "sd:");
    CHECK_FALSE(apps[0].isElf);

    CHECK(apps[1].name == "Beta ELF");
    CHECK(apps[1].device == "usb:");
    CHECK(apps[1].isElf);
    CHECK(apps[1].dolPath == "usb:/apps/elfapp/boot.elf");

    CHECK(apps[2].name == "CleanRip");
    CHECK(apps[2].device == "sd:");
    CHECK(apps[2].version == "2.1");
}

TEST_CASE("homebrew_apps: planHomebrewLaunch validates DOL and packs argv with meta arguments") {
    MemFileSystem fs;
    const auto validDol = nl::test::dolImage({{0, 0x80004000, 0x200}}, {}, 0x80004000);
    fs.addFile("sd:/apps/tool/boot.dol", validDol);

    HomebrewApp app;
    app.dirName = "tool";
    app.device = "sd:";
    app.dolPath = "sd:/apps/tool/boot.dol";
    app.name = "Tool";
    app.arguments = {"--mode=1"};

    auto planned = planHomebrewLaunch(fs, app);
    REQUIRE(planned.isOk());
    CHECK(planned.value().convertedDol.empty());
    CHECK(planned.value().plan.dolPath == "sd:/apps/tool/boot.dol");
    CHECK(planned.value().plan.dolSize == validDol.size());
    REQUIRE(planned.value().plan.args.size() == 2);
    CHECK(planned.value().plan.args[0] == "sd:/apps/tool/boot.dol");
    CHECK(planned.value().plan.args[1] == "--mode=1");
    CHECK_FALSE(planned.value().plan.argvBlock.empty());

    // Invalid DOL is rejected
    fs.addFile("sd:/apps/bad/boot.dol", bytesOf("not a dol"));
    app.dolPath = "sd:/apps/bad/boot.dol";
    CHECK_FALSE(planHomebrewLaunch(fs, app).isOk());
}

TEST_CASE("homebrew_apps: uninstallHomebrewApp deletes app tree and blocks self/traversal") {
    MemFileSystem fs;
    fs.addFile("sd:/apps/tool/boot.dol", bytesOf("dol"));
    fs.addFile("sd:/apps/tool/meta.xml", bytesOf("<app/>"));
    fs.addFile("sd:/apps/tool/data/cfg.ini", bytesOf("k=v"));
    fs.addFile("sd:/apps/other/boot.dol", bytesOf("keep"));

    HomebrewApp app;
    app.dirName = "tool";
    app.device = "sd:";
    app.dolPath = "sd:/apps/tool/boot.dol";
    app.name = "Tool";

    CHECK(uninstallHomebrewApp(fs, app).isOk());
    CHECK(fs.filesUnder("sd:/apps/tool").empty());
    CHECK(fs.file("sd:/apps/other/boot.dol") != nullptr);

    // Self folders and traversal must be rejected.
    HomebrewApp selfApp = app;
    selfApp.dirName = "rivo";
    CHECK_FALSE(uninstallHomebrewApp(fs, selfApp).isOk());
    selfApp.dirName = "newlauncher";
    CHECK_FALSE(uninstallHomebrewApp(fs, selfApp).isOk());
    selfApp.dirName = "../other";
    CHECK_FALSE(uninstallHomebrewApp(fs, selfApp).isOk());
}


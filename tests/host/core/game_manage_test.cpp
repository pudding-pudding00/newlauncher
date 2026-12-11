#include "core/game_manage.hpp"

#include <doctest/doctest.h>

#include "core/index_file.hpp"
#include "support/mem_fs.hpp"

using namespace nl;
using namespace nl::test;

TEST_CASE("pickRandomIndex: bounds and avoiding current focus") {
    CHECK(pickRandomIndex(0, -1, 1) == -1);
    CHECK(pickRandomIndex(1, 0, 42) == 0);
    for (u64 seed = 0; seed < 50; ++seed) {
        const int idx = pickRandomIndex(5, 2, seed);
        CHECK(idx >= 0);
        CHECK(idx < 5);
        CHECK(idx != 2);
    }
}

TEST_CASE("canDeleteGame: refuses discs, channels, no-device, and WBFS partitions") {
    Game g{};
    g.console = Console::Wii;
    g.path = "wbfs/Game [RMCP01]/RMCP01.wbfs";
    g.device = 0;
    CHECK(canDeleteGame(g));

    g.flags = kFlagDisc;
    CHECK_FALSE(canDeleteGame(g));
    g.flags = 0;

    g.console = Console::Channel;
    CHECK_FALSE(canDeleteGame(g));
    g.console = Console::Wii;

    g.device = kNoDevice;
    CHECK_FALSE(canDeleteGame(g));
    g.device = 0;

    g.path = "wbfs:0";
    CHECK_FALSE(canDeleteGame(g));
}

TEST_CASE("deleteGameFiles: removes split WBFS parts and GC disc2.iso") {
    MemFileSystem fs;
    const u8 dummy[4] = {1, 2, 3, 4};
    REQUIRE(fs.writeAtomic("usb:/wbfs/Big [RMGP01]/RMGP01.wbfs", dummy).isOk());
    REQUIRE(fs.writeAtomic("usb:/wbfs/Big [RMGP01]/RMGP01.wbf1", dummy).isOk());
    REQUIRE(fs.writeAtomic("usb:/wbfs/Big [RMGP01]/RMGP01.wbf2", dummy).isOk());

    Game wii{};
    wii.console = Console::Wii;
    wii.path = "wbfs/Big [RMGP01]/RMGP01.wbfs";
    wii.device = 0;

    auto res = deleteGameFiles(fs, "usb:", wii);
    REQUIRE(res.isOk());
    CHECK(res.value() == 3);
    CHECK_FALSE(fs.readAll("usb:/wbfs/Big [RMGP01]/RMGP01.wbfs", 16).isOk());
    CHECK_FALSE(fs.readAll("usb:/wbfs/Big [RMGP01]/RMGP01.wbf1", 16).isOk());
    CHECK_FALSE(fs.readAll("usb:/wbfs/Big [RMGP01]/RMGP01.wbf2", 16).isOk());

    REQUIRE(fs.writeAtomic("sd:/games/Two [G2XE01]/game.iso", dummy).isOk());
    REQUIRE(fs.writeAtomic("sd:/games/Two [G2XE01]/disc2.iso", dummy).isOk());
    Game gc{};
    gc.console = Console::Gc;
    gc.path = "games/Two [G2XE01]/game.iso";
    gc.flags = kFlagSecondDisc;
    gc.device = 0;

    auto gcRes = deleteGameFiles(fs, "sd:", gc);
    REQUIRE(gcRes.isOk());
    CHECK(gcRes.value() == 2);
    CHECK_FALSE(fs.readAll("sd:/games/Two [G2XE01]/game.iso", 16).isOk());
    CHECK_FALSE(fs.readAll("sd:/games/Two [G2XE01]/disc2.iso", 16).isOk());
}

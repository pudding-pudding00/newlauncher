#include <doctest/doctest.h>

#include "core/forwarder_plan.hpp"
#include "core/wii_title.hpp"
#include "support/mem_fs.hpp"

using namespace nl;

TEST_CASE("isSelfChannelTitle recognizes UNLA and ignores other titles") {
    CHECK(isSelfChannelTitle(0x00010001554E4C41ull));
    CHECK(isChannelTitle(kSelfChannelTitleId));
    CHECK_FALSE(isSelfChannelTitle(0x0001000148415858ull));  // HAXX
    CHECK_FALSE(isSelfChannelTitle(0x0001000248414141ull));
}

TEST_CASE("forwarderCandidates, forwarderArgv, and hasForwarderFlag work as specified") {
    auto cands = forwarderCandidates();
    REQUIRE(cands.size() == 2);
    CHECK(cands[0] == "sd:/apps/rivo/boot.dol");
    CHECK(cands[1] == "usb:/apps/rivo/boot.dol");

    auto args = forwarderArgv("sd:/apps/rivo/boot.dol");
    REQUIRE(args.size() == 2);
    CHECK(args[0] == "sd:/apps/rivo/boot.dol");
    CHECK(args[1] == "--from-forwarder");

    const char* argvYes[] = {"sd:/apps/rivo/boot.dol", "--from-forwarder"};
    const char* argvNo[] = {"sd:/apps/rivo/boot.dol", "--remote"};
    CHECK(hasForwarderFlag(2, argvYes));
    CHECK_FALSE(hasForwarderFlag(2, argvNo));
    CHECK_FALSE(hasForwarderFlag(0, nullptr));
}

TEST_CASE("needsPriiloaderMigration and migratePriiloaderToForwarder detect stale Rivo DOLs safely") {
    const std::vector<u8> fwd{'F', 'W', 'D', '_', 'D', 'O', 'L'};
    const std::vector<u8> oldRivo{'X', 'N', 'L', '_', 'R', 'E', 'A', 'D', 'Y', 'Y', 'N', 'L', '_', 'S', 'C', 'E', 'N', 'E', 'Z'};
    const std::vector<u8> otherApp{'H', 'B', 'C', '_', 'A', 'P', 'P'};

    test::MemFileSystem emptyFs;
    CHECK_FALSE(needsPriiloaderMigration(emptyFs, fwd));
    CHECK(migratePriiloaderToForwarder(emptyFs, fwd) == PriiloaderMigrateOutcome::NotApplicable);

    test::MemFileSystem otherFs;
    otherFs.addFile(std::string(kPriiloaderMainBin), otherApp);
    CHECK_FALSE(needsPriiloaderMigration(otherFs, fwd));
    CHECK(migratePriiloaderToForwarder(otherFs, fwd) == PriiloaderMigrateOutcome::OtherApp);

    test::MemFileSystem staleFs;
    staleFs.addFile(std::string(kPriiloaderMainBin), oldRivo);
    CHECK(needsPriiloaderMigration(staleFs, fwd));
    CHECK(migratePriiloaderToForwarder(staleFs, fwd) == PriiloaderMigrateOutcome::Migrated);
    CHECK_FALSE(needsPriiloaderMigration(staleFs, fwd));
    CHECK(migratePriiloaderToForwarder(staleFs, fwd) == PriiloaderMigrateOutcome::AlreadyForwarder);
}

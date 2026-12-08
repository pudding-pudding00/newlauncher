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
    std::string err;
    CHECK(migratePriiloaderToForwarder(staleFs, fwd, &err) == PriiloaderMigrateOutcome::Migrated);
    CHECK(err.empty());
    CHECK_FALSE(needsPriiloaderMigration(staleFs, fwd));
    CHECK(migratePriiloaderToForwarder(staleFs, fwd, &err) == PriiloaderMigrateOutcome::AlreadyForwarder);

    // A binary containing only split literals must not be mistaken for a stale Rivo DOL or forwarder.
    const std::vector<u8> splitLit{'N', 'L', '_', '\0', 'R', 'E', 'A', 'D', 'Y', '\0', 'S', 'C', 'E', 'N', 'E', '\0',
                                   'F', 'W', 'D', '\0', 'r', 'i', 'v', 'o', ' ', '\0', 'f', 'o', 'r', 'w', 'a', 'r', 'd', 'e', 'r'};
    test::MemFileSystem splitLitFs;
    splitLitFs.addFile(std::string(kPriiloaderMainBin), splitLit);
    CHECK_FALSE(needsPriiloaderMigration(splitLitFs, fwd));
    CHECK(migratePriiloaderToForwarder(splitLitFs, fwd, &err) == PriiloaderMigrateOutcome::OtherApp);

    // An older Rivo forwarder (different bytes, carrying its real markers) must be upgraded to the new forwarder.
    const std::string oldFwdStr = "xx NL_FWD missing yy rivo forwarder (UNLA) zz";
    const std::vector<u8> oldRivoFwd(oldFwdStr.begin(), oldFwdStr.end());
    test::MemFileSystem oldRivoFwdFs;
    oldRivoFwdFs.addFile(std::string(kPriiloaderMainBin), oldRivoFwd);
    CHECK(needsPriiloaderMigration(oldRivoFwdFs, fwd));
    CHECK(migratePriiloaderToForwarder(oldRivoFwdFs, fwd, &err) == PriiloaderMigrateOutcome::Migrated);
    CHECK(err.empty());
    CHECK_FALSE(needsPriiloaderMigration(oldRivoFwdFs, fwd));
    CHECK(migratePriiloaderToForwarder(oldRivoFwdFs, fwd, &err) == PriiloaderMigrateOutcome::AlreadyForwarder);

    struct ReadOnlyFs final : FileSystem {
        test::MemFileSystem inner;
        Result<std::vector<DirEntry>> list(std::string_view d) override { return inner.list(d); }
        Result<std::size_t> read(std::string_view f, u64 off, std::span<u8> out) override {
            return inner.read(f, off, out);
        }
        Result<std::vector<u8>> readAll(std::string_view f, std::size_t max) override { return inner.readAll(f, max); }
        Result<void> writeAtomic(std::string_view, std::span<const u8>) override {
            return Result<void>::err(Error{ErrorCode::IoError, "SetAttr (-102)"});
        }
        Result<void> makeDirs(std::string_view d) override { return inner.makeDirs(d); }
        Result<void> removeFile(std::string_view f) override { return inner.removeFile(f); }
        Result<void> renameFile(std::string_view a, std::string_view b) override { return inner.renameFile(a, b); }
    };
    ReadOnlyFs failFs;
    failFs.inner.addFile(std::string(kPriiloaderMainBin), oldRivo);
    CHECK(migratePriiloaderToForwarder(failFs, fwd, &err) == PriiloaderMigrateOutcome::Failed);
    CHECK(err == "SetAttr (-102)");
}

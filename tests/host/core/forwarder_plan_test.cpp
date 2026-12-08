#include <doctest/doctest.h>

#include <cstring>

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
    CHECK(checkPriiloaderMigration(staleFs, fwd) == PriiloaderMigrationKind::StaleRivoDol);
    CHECK(needsPriiloaderMigration(staleFs, fwd));
    std::string err;
    CHECK(migratePriiloaderToForwarder(staleFs, fwd, &err) == PriiloaderMigrateOutcome::Migrated);
    CHECK(err.empty());
    CHECK(checkPriiloaderMigration(staleFs, fwd) == PriiloaderMigrationKind::None);
    CHECK_FALSE(needsPriiloaderMigration(staleFs, fwd));
    CHECK(migratePriiloaderToForwarder(staleFs, fwd, &err) == PriiloaderMigrateOutcome::AlreadyForwarder);

    // A binary containing only split literals must not be mistaken for a stale Rivo DOL or forwarder.
    const std::vector<u8> splitLit{'N', 'L', '_', '\0', 'R', 'E', 'A', 'D', 'Y', '\0', 'S', 'C', 'E', 'N', 'E', '\0',
                                   'F', 'W', 'D', '\0', 'r', 'i', 'v', 'o', ' ', '\0', 'f', 'o', 'r', 'w', 'a', 'r', 'd', 'e', 'r'};
    test::MemFileSystem splitLitFs;
    splitLitFs.addFile(std::string(kPriiloaderMainBin), splitLit);
    CHECK(checkPriiloaderMigration(splitLitFs, fwd) == PriiloaderMigrationKind::None);
    CHECK_FALSE(needsPriiloaderMigration(splitLitFs, fwd));
    CHECK(migratePriiloaderToForwarder(splitLitFs, fwd, &err) == PriiloaderMigrateOutcome::OtherApp);

    // An older Rivo forwarder (different bytes, carrying its real markers) must be classified as OutdatedForwarder
    // so boot can upgrade it silently, and upgraded cleanly to AlreadyForwarder.
    const std::string oldFwdStr = "xx NL_FWD missing yy rivo forwarder (UNLA) zz";
    const std::vector<u8> oldRivoFwd(oldFwdStr.begin(), oldFwdStr.end());
    test::MemFileSystem oldRivoFwdFs;
    oldRivoFwdFs.addFile(std::string(kPriiloaderMainBin), oldRivoFwd);
    CHECK(checkPriiloaderMigration(oldRivoFwdFs, fwd) == PriiloaderMigrationKind::OutdatedForwarder);
    CHECK(needsPriiloaderMigration(oldRivoFwdFs, fwd));
    CHECK(migratePriiloaderToForwarder(oldRivoFwdFs, fwd, &err) == PriiloaderMigrateOutcome::Migrated);
    CHECK(err.empty());
    CHECK(checkPriiloaderMigration(oldRivoFwdFs, fwd) == PriiloaderMigrationKind::None);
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

TEST_CASE("loadExternalForwarderDol validates DOL header and Rivo forwarder markers") {
    auto writeBe32 = [](std::vector<u8>& buf, std::size_t off, u32 v) {
        buf[off + 0] = static_cast<u8>((v >> 24) & 0xFF);
        buf[off + 1] = static_cast<u8>((v >> 16) & 0xFF);
        buf[off + 2] = static_cast<u8>((v >> 8) & 0xFF);
        buf[off + 3] = static_cast<u8>(v & 0xFF);
    };
    auto makeMinimalDol = [&](std::string_view payload) {
        std::vector<u8> dol(0x100 + payload.size(), 0);
        writeBe32(dol, 0x00, 0x100);                             // text[0] offset
        writeBe32(dol, 0x48, 0x80004000u);                       // text[0] address
        writeBe32(dol, 0x90, static_cast<u32>(payload.size()));  // text[0] size
        writeBe32(dol, 0xE0, 0x80004000u);                       // entrypoint
        std::memcpy(dol.data() + 0x100, payload.data(), payload.size());
        return dol;
    };

    test::MemFileSystem fs;
    CHECK(loadExternalForwarderDol(fs).empty());

    // Invalid DOL bytes even with forwarder markers must be rejected.
    const std::string markerPayload = "NL_FWD missing / rivo forwarder (UNLA)";
    fs.addFile(std::string(kInstalledForwarderDol), std::vector<u8>(markerPayload.begin(), markerPayload.end()));
    CHECK(loadExternalForwarderDol(fs).empty());

    // Valid DOL without Rivo forwarder markers must be rejected.
    fs.addFile(std::string(kInstalledForwarderDol), makeMinimalDol("some other homebrew dol payload"));
    CHECK(loadExternalForwarderDol(fs).empty());

    // Valid DOL with Rivo forwarder markers is accepted.
    const std::vector<u8> validFwd = makeMinimalDol(markerPayload);
    fs.addFile(std::string(kInstalledForwarderDol), validFwd);
    CHECK(loadExternalForwarderDol(fs) == validFwd);
}

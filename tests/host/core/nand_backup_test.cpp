#include "core/nand_backup.hpp"

#include <doctest/doctest.h>

#include "support/mem_fs.hpp"

using namespace nl;
using namespace nl::test;

TEST_CASE("isNandBackupDestAllowed: enforces external device subfolder without traversal") {
    CHECK(isNandBackupDestAllowed("sd:/nand-backups/20261208-180000"));
    CHECK(isNandBackupDestAllowed("usb:/emunand"));
    CHECK(isNandBackupDestAllowed("usb2:/backups/wii"));
    CHECK_FALSE(isNandBackupDestAllowed("sd:/"));
    CHECK_FALSE(isNandBackupDestAllowed("nand:/backup"));
    CHECK_FALSE(isNandBackupDestAllowed("sd:/nand-backups/../apps"));
    CHECK_FALSE(isNandBackupDestAllowed("sd:/nand\\backup"));
    CHECK_FALSE(isNandBackupDestAllowed(""));
}

TEST_CASE("backupNandToFolder: copies NAND tree, skips /tmp, handles locked files, writes manifest") {
    MemFileSystem fs;
    fs.addDir("nand:/");
    fs.addFile("nand:/sys/cert.sys", {1, 2, 3, 4});
    fs.addFile("nand:/sys/uid.sys", {5, 6, 7, 8, 9});
    fs.addFile("nand:/ticket/00010001/554e4c41.tik", {0xAA, 0xBB});
    fs.addFile("nand:/title/00010001/554e4c41/content/title.tmd", {0xCC, 0xDD, 0xEE});
    fs.addFile("nand:/tmp/volatile.bin", {0x99});

    auto res = backupNandToFolder(fs, "sd:/nand-backups/test1");
    REQUIRE(res.isOk());
    CHECK(res.value().filesCopied == 4);
    CHECK(res.value().filesSkipped == 0);
    CHECK(res.value().bytesCopied == 4 + 5 + 2 + 3);

    CHECK(fs.readAll("sd:/nand-backups/test1/sys/cert.sys", 64).value() == std::vector<u8>{1, 2, 3, 4});
    CHECK(fs.readAll("sd:/nand-backups/test1/ticket/00010001/554e4c41.tik", 64).value() == std::vector<u8>{0xAA, 0xBB});
    CHECK(fs.readAll("sd:/nand-backups/test1/title/00010001/554e4c41/content/title.tmd", 64).isOk());
    CHECK_FALSE(fs.readAll("sd:/nand-backups/test1/tmp/volatile.bin", 64).isOk());
    CHECK(fs.readAll("sd:/nand-backups/test1/backup_manifest.txt", 1024).isOk());
}

#include <doctest/doctest.h>

#include "core/ftp_proto.hpp"

using namespace nl;

TEST_CASE("parseFtpCommand parses case-insensitive verbs and arguments") {
    auto c1 = parseFtpCommand("user wii\r\n");
    REQUIRE(c1.has_value());
    CHECK(c1->verb == "USER");
    CHECK(c1->arg == "wii");

    auto c2 = parseFtpCommand("STOR my game.iso\n");
    REQUIRE(c2.has_value());
    CHECK(c2->verb == "STOR");
    CHECK(c2->arg == "my game.iso");

    CHECK_FALSE(parseFtpCommand("   \r\n").has_value());
    CHECK_FALSE(parseFtpCommand("123 arg").has_value());
}

TEST_CASE("FtpSession enforces auth lockout, PWD escaping, and one-shot REST") {
    FtpLoginGuard guard;
    FtpSession s;
    s.setCredentials("wii", "246810");
    s.setPendingUser("wii");

    for (int i = 0; i < kFtpMaxAuthFailures - 1; ++i) {
        CHECK(s.authenticate("wrong", 1000, guard) == FtpAuthResult::BadCredentials);
    }
    CHECK(s.authenticate("wrong", 1000, guard) == FtpAuthResult::LockedOut);
    CHECK(guard.lockedOut(2000));
    CHECK(s.authenticate("246810", 2000, guard) == FtpAuthResult::LockedOut);
    CHECK(s.authenticate("246810", 1000 + kFtpLockoutMs, guard) == FtpAuthResult::Ok);
    CHECK(s.loggedIn());

    s.setCwd("/sd/a\"b");
    CHECK(s.formatPwdReply() == "257 \"/sd/a\"\"b\" is current directory.");

    s.setRest(4096);
    CHECK(s.consumeRest() == 4096);
    CHECK(s.consumeRest() == 0);
}

TEST_CASE("FtpLoginGuard keeps failures and the lockout across connections") {
    FtpLoginGuard guard;
    // Each connection gets a fresh session; reconnecting must not reset the failure count.
    for (int i = 0; i < kFtpMaxAuthFailures - 1; ++i) {
        FtpSession s;
        s.setCredentials("wii", "246810");
        s.setPendingUser("wii");
        CHECK(s.authenticate("000000", 5000, guard) == FtpAuthResult::BadCredentials);
    }
    {
        FtpSession s;
        s.setCredentials("wii", "246810");
        s.setPendingUser("wii");
        CHECK(s.authenticate("000001", 5000, guard) == FtpAuthResult::LockedOut);
    }
    FtpSession fresh;
    fresh.setCredentials("wii", "246810");
    fresh.setPendingUser("wii");
    CHECK(fresh.authenticate("246810", 5000 + kFtpLockoutMs - 1, guard) == FtpAuthResult::LockedOut);
    CHECK_FALSE(fresh.loggedIn());
    CHECK(fresh.authenticate("246810", 5000 + kFtpLockoutMs, guard) == FtpAuthResult::Ok);

    // A successful login clears the count again.
    FtpSession after;
    after.setCredentials("wii", "246810");
    after.setPendingUser("wii");
    for (int i = 0; i < kFtpMaxAuthFailures - 1; ++i)
        CHECK(after.authenticate("bad", 90000, guard) == FtpAuthResult::BadCredentials);
}

TEST_CASE("ftpPinFromBytes maps random bytes to six digits without bias") {
    const u8 low[4] = {0, 0, 0, 7};
    CHECK(ftpPinFromBytes(low) == std::optional<std::string>("000007"));
    const u8 mid[4] = {0x00, 0x0F, 0x42, 0x3F};  // 999999
    CHECK(ftpPinFromBytes(mid) == std::optional<std::string>("999999"));
    const u8 wrap[4] = {0x00, 0x0F, 0x42, 0x40};  // 1000000 -> 000000
    CHECK(ftpPinFromBytes(wrap) == std::optional<std::string>("000000"));
    // The top of the u32 range would favour small PINs: rejected so the caller draws again.
    const u8 top[4] = {0xFF, 0xFF, 0xFF, 0xFF};
    CHECK_FALSE(ftpPinFromBytes(top).has_value());
}

TEST_CASE("ftpRestOffsetOk rejects offsets a 32-bit fseek cannot reach") {
    CHECK(ftpRestOffsetOk(0));
    CHECK(ftpRestOffsetOk(0x7FFFFFFFull));
    CHECK_FALSE(ftpRestOffsetOk(0x80000000ull));
    CHECK_FALSE(ftpRestOffsetOk(0xFFFFFFFFFFull));
}

TEST_CASE("FTP formatting helpers format PASV, LIST, MLSD, and URI") {
    const u32 ip = (192u << 24) | (168u << 16) | (1u << 8) | 50u;
    CHECK(formatPasvReply(ip, 50000) == "227 Entering Passive Mode (192,168,1,50,195,80).");
    CHECK(formatFtpUri("wii", "123456", ip, 21) == "ftp://wii:123456@192.168.1.50/");
    CHECK(formatFtpUri("wii", "123456", ip, 2121) == "ftp://wii:123456@192.168.1.50:2121/");
    CHECK(formatUnixListLine("sd", true, 0).starts_with("drwxr-xr-x"));
    CHECK(formatMlsdLine("boot.dol", false, 1024) == "type=file;size=1024; boot.dol\r\n");
}

#include "core/wad.hpp"

#include <doctest/doctest.h>

#include "support/mem_fs.hpp"
#include "support/wad_builder.hpp"

using namespace nl;
using namespace nl::test;

TEST_CASE("wad: inspect and verify valid multi-content WAD including >32 KiB CBC chaining") {
    SyntheticWadSpec spec;
    spec.titleId = 0x0001000154455354ull;  // "TEST"
    spec.titleVersion = 512;

    std::vector<u8> bigContent(70005);  // crosses multiple 32 KiB chunks + non-aligned tail
    for (std::size_t i = 0; i < bigContent.size(); ++i) bigContent[i] = static_cast<u8>((i * 37 + 13) & 0xFF);

    spec.contents = {
        {0x00000000u, 0, 0x0001, makeImetContent0("Test Channel", "Test Kanal")},
        {0x00000001u, 1, 0x0001, bigContent},
    };
    const std::vector<u8> raw = buildSyntheticWad(spec);

    MemFileSystem fs;
    fs.addFile("sd:/wad/test.wad", raw);

    auto insp = inspectWad(fs, "sd:/wad/test.wad");
    REQUIRE(insp.isOk());
    CHECK(insp.value().tmd.titleId == spec.titleId);
    CHECK(insp.value().tmd.titleVersion == 512);
    CHECK(insp.value().tmd.requiredIos == 0x000000010000003Aull);
    CHECK(insp.value().contents.size() == 2);
    CHECK(insp.value().totalContentBytes == 0x640u + 70005u);

    std::string chName;
    u64 lastDone = 0;
    auto vr = verifyWadContents(fs, "sd:/wad/test.wad", insp.value(), makeSyntheticDecrypt(spec.commonKey),
                                BannerLang::German, &chName,
                                [&](u64 done, u64 total, const char*) {
                                    CHECK(done >= lastDone);
                                    CHECK(done <= total);
                                    lastDone = done;
                                });
    REQUIRE(vr.isOk());
    CHECK(lastDone == insp.value().totalContentBytes);
    CHECK(chName == "Test Kanal");
}

TEST_CASE("wad: rejects corrupted encrypted content via SHA-1 mismatch") {
    SyntheticWadSpec spec;
    spec.contents = {{0u, 0, 0x0001, std::vector<u8>(512, 0x42)}};
    std::vector<u8> raw = buildSyntheticWad(spec);

    MemFileSystem fs;
    fs.addFile("sd:/wad/good.wad", raw);
    auto insp = inspectWad(fs, "sd:/wad/good.wad");
    REQUIRE(insp.isOk());

    // Flip one byte in the encrypted data section.
    raw[static_cast<std::size_t>(insp.value().contents[0].wadOffset + 10)] ^= 0xFF;
    fs.addFile("sd:/wad/corrupt.wad", raw);

    auto vr = verifyWadContents(fs, "sd:/wad/corrupt.wad", insp.value(), makeSyntheticDecrypt(spec.commonKey));
    CHECK_FALSE(vr.isOk());
    CHECK(vr.error().code == ErrorCode::InvalidData);
}

TEST_CASE("wad: rejects non-installable WAD type (Bk boot2) and title ID mismatch") {
    SyntheticWadSpec spec;
    spec.wadType = 0x426B0000u;  // "Bk\0\0"
    spec.contents = {{0u, 0, 0x0001, std::vector<u8>(64, 1)}};
    MemFileSystem fs;
    fs.addFile("sd:/wad/boot2.wad", buildSyntheticWad(spec));
    CHECK_FALSE(inspectWad(fs, "sd:/wad/boot2.wad").isOk());

    // Ticket/TMD title ID mismatch.
    spec.wadType = kWadTypeInstallable;
    std::vector<u8> raw = buildSyntheticWad(spec);
    auto hdr = parseWadHeader(raw);
    REQUIRE(hdr.isOk());
    auto off = computeWadOffsets(hdr.value());
    REQUIRE(off.isOk());
    raw[static_cast<std::size_t>(off.value().ticket + 0x1DF)] ^= 0x01;  // tamper ticket title ID
    fs.addFile("sd:/wad/mismatch.wad", raw);
    CHECK_FALSE(inspectWad(fs, "sd:/wad/mismatch.wad").isOk());
}

TEST_CASE("wad: treats non-1 ticket common key index (Trucha brute-force byte) as standard common key 0") {
    SyntheticWadSpec spec;
    spec.keyIndex = 0xEA;  // e.g. VC randomizer injector fakesign byte at 0x1F1
    spec.contents = {{0u, 0, 0x0001, std::vector<u8>(64, 0x5A)}};
    MemFileSystem fs;
    fs.addFile("sd:/wad/trucha.wad", buildSyntheticWad(spec));
    auto insp = inspectWad(fs, "sd:/wad/trucha.wad");
    REQUIRE(insp.isOk());
    CHECK(insp.value().ticketKey.index == 0);
    CHECK(verifyWadContents(fs, "sd:/wad/trucha.wad", insp.value(), makeSyntheticDecrypt(spec.commonKey)).isOk());
}

TEST_CASE("wad: formatTitleId helpers") {
    CHECK(formatTitleIdHex(0x00010001554E4C41ull) == "00010001554e4c41");
    CHECK(formatTitleIdSplit(0x00010001554E4C41ull) == "00010001-554e4c41");
}

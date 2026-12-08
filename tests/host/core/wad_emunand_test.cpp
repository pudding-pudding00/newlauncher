#include "core/wad_emunand.hpp"

#include <doctest/doctest.h>

#include "support/mem_fs.hpp"
#include "support/wad_builder.hpp"

using namespace nl;
using namespace nl::test;

TEST_CASE("wad_emunand: installs normal and shared contents, updates content.map and uid.sys, and uninstalls") {
    SyntheticWadSpec spec;
    spec.titleId = 0x000100014E4C5453ull;  // "NLTS"
    spec.titleVersion = 2;
    const std::vector<u8> sharedPayload = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    spec.contents = {
        {0x00000000u, 0, 0x0001, makeImetContent0("My Channel", "Mein Kanal")},
        {0x00000002u, 1, 0x8001, sharedPayload},  // shared content
    };

    MemFileSystem fs;
    fs.addDir("sd:/emunand/title");
    // Seed an existing sys/uid.sys with one entry (UID 0x1000).
    std::vector<u8> uidInit = {0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x10, 0x00};
    fs.addFile("sd:/emunand/sys/uid.sys", uidInit);
    fs.addFile("sd:/wad/mychan.wad", buildSyntheticWad(spec));

    const EmuNandPath emu{"sd", "/emunand"};
    const WadSafetyContext safety{WadTarget::EmuNand, 58, false, 0, false};

    auto res = installWadToEmuNand(fs, emu, "sd:/wad/mychan.wad", makeSyntheticDecrypt(spec.commonKey), safety, {},
                                   BannerLang::German);
    REQUIRE(res.isOk());
    CHECK(res.value().displayName == "Mein Kanal");

    // Verify expected EmuNAND files exist and match.
    CHECK(fs.readAll("sd:/emunand/ticket/00010001/4e4c5453.tik", 65536).isOk());
    CHECK(fs.readAll("sd:/emunand/title/00010001/4e4c5453/content/title.tmd", 65536).isOk());
    CHECK(fs.readAll("sd:/emunand/title/00010001/4e4c5453/content/00000000.app", 65536).isOk());
    auto sh = fs.readAll("sd:/emunand/shared1/00000000.app", 65536);
    REQUIRE(sh.isOk());
    CHECK(sh.value() == sharedPayload);

    auto cmap = fs.readAll("sd:/emunand/shared1/content.map", 65536);
    REQUIRE(cmap.isOk());
    CHECK(cmap.value().size() == 28);

    // Verify uid.sys gained the new entry with UID 0x1001.
    auto uid = fs.readAll("sd:/emunand/sys/uid.sys", 65536);
    REQUIRE(uid.isOk());
    CHECK(uid.value().size() == 24);
    CHECK(uid.value()[23] == 0x01);

    // Reinstalling a second WAD with the same shared content reuses 00000000.app without duplicating content.map.
    spec.titleId = 0x000100014E4C5432ull;
    fs.addFile("sd:/wad/mychan2.wad", buildSyntheticWad(spec));
    auto res2 = installWadToEmuNand(fs, emu, "sd:/wad/mychan2.wad", makeSyntheticDecrypt(spec.commonKey), safety);
    REQUIRE(res2.isOk());
    auto cmap2 = fs.readAll("sd:/emunand/shared1/content.map", 65536);
    REQUIRE(cmap2.isOk());
    CHECK(cmap2.value().size() == 28);

    // Channel shows up in EmuNAND scan.
    auto listed = listEmuNandManageableTitles(fs, emu, BannerLang::English);
    CHECK(listed.size() == 2);

    // Uninstall first title and verify it disappears.
    REQUIRE(uninstallTitleFromEmuNand(fs, emu, 0x000100014E4C5453ull, safety).isOk());
    CHECK_FALSE(fs.readAll("sd:/emunand/ticket/00010001/4e4c5453.tik", 65536).isOk());
    CHECK_FALSE(fs.readAll("sd:/emunand/title/00010001/4e4c5453/content/title.tmd", 65536).isOk());
    CHECK(listEmuNandManageableTitles(fs, emu, BannerLang::English).size() == 1);
}

TEST_CASE("wad_emunand: rolls back staged files when a content fails SHA-1 verification") {
    SyntheticWadSpec spec;
    spec.titleId = 0x0001000142414431ull;
    spec.contents = {
        {0u, 0, 0x0001, std::vector<u8>(128, 0x11)},
        {1u, 1, 0x0001, std::vector<u8>(128, 0x22)},
    };
    std::vector<u8> raw = buildSyntheticWad(spec);

    MemFileSystem fs;
    fs.addFile("sd:/wad/bad.wad", raw);
    auto insp = inspectWad(fs, "sd:/wad/bad.wad");
    REQUIRE(insp.isOk());
    // Corrupt second content after first has already been written.
    raw[static_cast<std::size_t>(insp.value().contents[1].wadOffset + 4)] ^= 0x55;
    fs.addFile("sd:/wad/bad.wad", raw);

    const EmuNandPath emu{"sd", "/emunand"};
    const WadSafetyContext safety{WadTarget::EmuNand, 58, false, 0, false};
    auto res = installWadToEmuNand(fs, emu, "sd:/wad/bad.wad", makeSyntheticDecrypt(spec.commonKey), safety);
    CHECK_FALSE(res.isOk());
    CHECK_FALSE(fs.readAll("sd:/emunand/title/00010001/42414431/content/00000000.app", 65536).isOk());
    CHECK_FALSE(fs.readAll("sd:/emunand/ticket/00010001/42414431.tik", 65536).isOk());
}

TEST_CASE("wad_emunand: scanWadFiles finds .wad files case-insensitively across roots") {
    MemFileSystem fs;
    fs.addFile("sd:/wad/b.wad", {1, 2});
    fs.addFile("sd:/wad/a.WAD", {1, 2, 3});
    fs.addFile("sd:/wad/readme.txt", {1});
    fs.addFile("usb:/WAD/c.wad", {1, 2, 3, 4});

    const std::vector<std::string> roots = {"sd:", "usb:"};
    const auto found = scanWadFiles(fs, roots);
    REQUIRE(found.size() == 3);
    CHECK(found[0].path == "sd:/wad/a.WAD");
    CHECK(found[1].path == "sd:/wad/b.wad");
    CHECK(found[2].path == "usb:/WAD/c.wad");
}

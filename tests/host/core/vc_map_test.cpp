#include "core/ini.hpp"
#include "core/vc_map.hpp"
#include <doctest/doctest.h>
#include <string>
#include <vector>
using namespace nl;

TEST_CASE("parseTitleId") {
    CHECK(parseTitleId("000100014E414D50") == 0x000100014E414D50ULL);
    CHECK(parseTitleId("000100014e414d50") == 0x000100014E414D50ULL);
    CHECK(parseTitleId(" 000100014E414D50 ") == 0x000100014E414D50ULL);
    CHECK_FALSE(parseTitleId("000100014E414D5").has_value());
    CHECK_FALSE(parseTitleId("000100014E414D500").has_value());
    CHECK_FALSE(parseTitleId("0x0001000144414D50").has_value());
    CHECK_FALSE(parseTitleId("00010001 4E414D50").has_value());
    CHECK_FALSE(parseTitleId("00010001ZZZZZZZZ").has_value());
    CHECK_FALSE(parseTitleId("").has_value());
}

TEST_CASE("formatTitleId") {
    CHECK(formatTitleId(0x000100014E414D50ULL) == "000100014E414D50");
    CHECK(formatTitleId(1) == "0000000000000001");
}

TEST_CASE("VcMap liest Spiel-Schlüssel und bloße Dateinamen") {
    const VcMap m = VcMap::fromIni(IniDoc::parse(
        "[map]\nSuper Mario 64 (Europe).z64 = 000100014E414D50\n"
        "n64/Mario Kart 64 (Europe).z64 = 000100014E4B5450\nn64/kaputt.z64 = 123\n"));
    CHECK(m.titleFor("n64/Super Mario 64 (Europe).z64") == 0x000100014E414D50ULL);
    CHECK(m.titleFor("n64/Mario Kart 64 (Europe).z64") == 0x000100014E4B5450ULL);
    CHECK_FALSE(m.titleFor("n64/kaputt.z64").has_value());
    CHECK(m.size() == 2);
}

TEST_CASE("VcMap schreibt Spiel-Schlüssel, löschen per nullopt") {
    VcMap m;
    m.set("n64/Super Mario 64 (Europe).z64", 0x000100014E414D50ULL);
    m.set("n64/weg.z64", 0x0001000100000001ULL);
    m.set("n64/weg.z64", std::nullopt);
    const std::string text = m.toIni().serialize();
    CHECK(text.find("n64/Super Mario 64 (Europe).z64 = 000100014E414D50") != std::string::npos);
    CHECK(text.find("weg") == std::string::npos);
    CHECK(m.size() == 1);
}

TEST_CASE("channelDisplayName fällt auf die Title-ID zurück") {
    CHECK(channelDisplayName({0x000100014E4C5443ULL, "NL Testkanal"}) == "NL Testkanal");
    CHECK(channelDisplayName({0x000100014E4C5443ULL, ""}) == "000100014E4C5443");
}

TEST_CASE("suggestChannel findet den passenden Kanal") {
    const std::vector<ChannelInfo> ch{{1, "Mario Kart 64"}, {2, "Super Mario 64"}, {3, "The Legend of Zelda"}};
    CHECK(suggestChannel("Super Mario 64", ch) == 1u);
    CHECK(suggestChannel("Mario Kart 64", ch) == 0u);
    CHECK_FALSE(suggestChannel("Zelda Ocarina of Time", ch).has_value());
    CHECK_FALSE(suggestChannel("Pilotwings 64", ch).has_value());
}

TEST_CASE("Namensabgleich faltet Akzente und Tags") {
    CHECK(vcMatchScore("Pokémon Snap", "POKEMON SNAP") == doctest::Approx(1.0));
    CHECK(vcMatchScore("Super Mario 64 (Europe) (En,Fr,De)", "Super Mario 64") == doctest::Approx(1.0));
}

TEST_CASE("Namensabgleich mit leeren Eingaben") {
    CHECK(vcMatchScore("", "x") == 0.0f);
    CHECK(vcMatchScore("(Europe)", "Europe") == 0.0f);
    CHECK_FALSE(suggestChannel("Super Mario 64", std::vector<ChannelInfo>{}).has_value());
    CHECK_FALSE(suggestChannel("Super Mario 64", std::vector<ChannelInfo>{{1, ""}}).has_value());
}

TEST_CASE("VcMap::serialize behält Kommentare, kaputte Einträge und fremde Abschnitte") {
    // Spec §10: unter HBC-Rechten notiert man Kanalnamen als Kommentar in n64_vc.ini; Speichern darf sie nicht löschen.
    const std::string original =
        "; NAMP = Mario Party\n"
        "[map]\n"
        "# Notiz\n"
        "n64/A.z64 = 000100014E414D50\n"
        "n64/B.z64 = 0x123\n"
        "C.z64 = 000100014E414D51\n"
        "[andere]\n"
        "x = 1";
    VcMap m = VcMap::fromIni(IniDoc::parse(original));
    m.set("n64/A.z64", 0x0001000100000001ULL);
    m.set("n64/C.z64", std::nullopt);
    m.set("n64/D.z64", 0x0001000100000002ULL);
    CHECK(m.serialize(original) ==
          "; NAMP = Mario Party\n"
          "[map]\n"
          "# Notiz\n"
          "n64/A.z64 = 0001000100000001\n"
          "n64/B.z64 = 0x123\n"
          "n64/D.z64 = 0001000100000002\n"
          "[andere]\n"
          "x = 1\n");
}

TEST_CASE("VcMap::serialize legt [map] an, wenn die Datei keinen hat") {
    VcMap m;
    m.set("n64/A.z64", 0x0001000100000001ULL);
    CHECK(m.serialize("; nur Kommentar\n") == "; nur Kommentar\n[map]\nn64/A.z64 = 0001000100000001\n");
    CHECK(m.serialize("") == "[map]\nn64/A.z64 = 0001000100000001\n");
}

TEST_CASE("autoMapVcChannels ordnet unzugeordnete N64-Spiele automatisch zu ohne manuelle Einträge zu überschreiben") {
    const std::vector<ChannelInfo> channels = {
        {0x000100014E415245ULL, "Majora's Mask"},
        {0x000100014E414145ULL, "Super Mario 64"},
        {0x000100014E414345ULL, "Ocarina of Time"},
    };
    const std::vector<VcGameRef> games = {
        {"n64/mm.z64", "The Legend of Zelda - Majora's Mask (Europe)"},
        {"n64/sm64.z64", "Super Mario 64 (USA)"},
        {"n64/manual.z64", "Ocarina of Time (USA)"},
    };
    VcMap m;
    m.set("n64/manual.z64", 0x000100014E414350ULL);  // manual mapping must be preserved

    CHECK(vcMatchScore("The Legend of Zelda - Majora's Mask (Europe)", "Majora's Mask") >= kVcAutoMapThreshold);
    const std::size_t added = autoMapVcChannels(m, games, channels);
    CHECK(added == 2);
    CHECK(m.titleFor("n64/mm.z64") == 0x000100014E415245ULL);
    CHECK(m.titleFor("n64/sm64.z64") == 0x000100014E414145ULL);
    CHECK(m.titleFor("n64/manual.z64") == 0x000100014E414350ULL);
    // Second run adds nothing
    CHECK(autoMapVcChannels(m, games, channels) == 0);
}

TEST_CASE("autoMapVcChannels matches abbreviated Zelda randomizer titles") {
    const std::vector<ChannelInfo> channels = {
        {0x000100014E4D5245ULL, "Majora's Mask"},
        {0x000100014E494345ULL, "Ocarina of Time"},
    };
    const std::vector<VcGameRef> games = {
        {"n64/mmr.z64", "MM Randomizer"},
        {"n64/ootr.z64", "OoT Randomizer"},
    };
    CHECK(vcMatchScore("OoT Randomizer", "Ocarina of Time") >= kVcAutoMapThreshold);
    CHECK(vcMatchScore("MM Randomizer", "Majora's Mask") >= kVcAutoMapThreshold);
    CHECK(vcMatchScore("Majora's Mask Randomizer", "Majora's Mask") >= kVcAutoMapThreshold);
    CHECK(vcMatchScore("Majoras Mask Randomizer", "Majora's Mask") >= kVcAutoMapThreshold);
    VcMap m;
    CHECK(autoMapVcChannels(m, games, channels) == 2);
    CHECK(m.titleFor("n64/mmr.z64") == 0x000100014E4D5245ULL);
    CHECK(m.titleFor("n64/ootr.z64") == 0x000100014E494345ULL);
}


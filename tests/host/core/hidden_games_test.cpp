#include "core/hidden_games.hpp"
#include <doctest/doctest.h>

using namespace nl;

TEST_CASE("HiddenGames: parse, query, toggle, and serialize") {
    HiddenGames h = HiddenGames::fromText("; comment\n# another\n  RMCP01  \n\nnes/smb.nes\r\n");
    CHECK(h.size() == 2);
    CHECK(h.isHidden("RMCP01"));
    CHECK(h.isHidden("nes/smb.nes"));
    CHECK_FALSE(h.isHidden("SMNP01"));
    CHECK_FALSE(h.isHidden(""));

    CHECK(h.toggle("SMNP01"));
    CHECK(h.isHidden("SMNP01"));
    CHECK_FALSE(h.toggle("RMCP01"));
    CHECK_FALSE(h.isHidden("RMCP01"));

    CHECK_FALSE(h.setHidden("", true));
    CHECK_FALSE(h.setHidden(";bad", true));
    CHECK_FALSE(h.setHidden("[sec]", true));

    const HiddenGames roundTrip = HiddenGames::fromText(h.toText());
    CHECK(roundTrip.size() == 2);
    CHECK(roundTrip.isHidden("SMNP01"));
    CHECK(roundTrip.isHidden("nes/smb.nes"));
    CHECK_FALSE(roundTrip.isHidden("RMCP01"));
}

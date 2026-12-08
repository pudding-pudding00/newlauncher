#include "core/sha1.hpp"
#include "core/sha256.hpp"

#include <doctest/doctest.h>

#include <string>
#include <string_view>

using namespace nl;

namespace {
std::string sha1Hex(std::string_view s) {
    const auto h = sha1(std::span<const u8>(reinterpret_cast<const u8*>(s.data()), s.size()));
    return bytesToHex(h);
}
}  // namespace

TEST_CASE("sha1: RFC 3174 vectors") {
    CHECK(sha1Hex("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    CHECK(sha1Hex("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d");
    CHECK(sha1Hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    CHECK(sha1Hex(std::string(1000000, 'a')) == "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
}

TEST_CASE("sha1: streaming matches one-shot across chunk boundaries") {
    std::string data;
    for (int i = 0; i < 300; ++i) data.push_back(static_cast<char>('A' + (i % 26)));

    Sha1 s;
    const u8* p = reinterpret_cast<const u8*>(data.data());
    std::size_t off = 0;
    constexpr std::size_t kSteps[] = {1, 7, 55, 1, 64, 13, 100};
    for (std::size_t step : kSteps) {
        if (off >= data.size()) break;
        const std::size_t take = (data.size() - off < step) ? (data.size() - off) : step;
        s.update(std::span<const u8>(p + off, take));
        off += take;
    }
    if (off < data.size()) s.update(std::span<const u8>(p + off, data.size() - off));

    CHECK(s.finish() == sha1(std::span<const u8>(p, data.size())));
}

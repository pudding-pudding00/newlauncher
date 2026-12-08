#pragma once
// Synthetic WAD builder for host unit tests (M35). Uses only synthetic test keys — never any real Wii key.

#include <array>
#include <cstring>
#include <string>
#include <vector>

#include "core/aes128.hpp"
#include "core/sha1.hpp"
#include "core/types.hpp"
#include "core/wad.hpp"

namespace nl::test {

struct SyntheticContent {
    u32 id = 0;
    u16 index = 0;
    u16 type = 0x0001;  // 0x0001 normal, 0x8001 shared
    std::vector<u8> plain;
};

struct SyntheticWadSpec {
    u64 titleId = 0x0001000148414243ull;  // "HABC" channel
    u16 titleVersion = 1;
    u64 requiredIos = 0x000000010000003Aull;  // IOS58
    u8 keyIndex = 0;
    u32 wadType = nl::kWadTypeInstallable;
    AesBlock commonKey = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                          0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F};
    AesBlock titleKey = {0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
                         0xA8, 0xA9, 0xAA, 0xAB, 0xAC, 0xAD, 0xAE, 0xAF};
    std::vector<SyntheticContent> contents;
};

inline void putBe16(std::vector<u8>& v, std::size_t at, u16 x) {
    v[at] = static_cast<u8>(x >> 8);
    v[at + 1] = static_cast<u8>(x);
}

inline void putBe32(std::vector<u8>& v, std::size_t at, u32 x) {
    v[at] = static_cast<u8>(x >> 24);
    v[at + 1] = static_cast<u8>(x >> 16);
    v[at + 2] = static_cast<u8>(x >> 8);
    v[at + 3] = static_cast<u8>(x);
}

inline void putBe64(std::vector<u8>& v, std::size_t at, u64 x) {
    putBe32(v, at, static_cast<u32>(x >> 32));
    putBe32(v, at + 4, static_cast<u32>(x));
}

inline std::vector<u8> makeImetContent0(const std::string& enName, const std::string& deName = "") {
    std::vector<u8> d(0x640, 0);
    d[0x40] = 'I';
    d[0x41] = 'M';
    d[0x42] = 'E';
    d[0x43] = 'T';
    auto writeLang = [&](std::size_t langIdx, const std::string& s) {
        const std::size_t base = 0x40 + 0x1C + langIdx * 42 * 2;
        for (std::size_t i = 0; i < s.size() && i < 41; ++i)
            putBe16(d, base + i * 2, static_cast<u8>(s[i]));
    };
    writeLang(1, enName);
    if (!deName.empty()) writeLang(2, deName);
    return d;
}

inline TitleKeyDecrypt makeSyntheticDecrypt(const AesBlock& commonKey) {
    return [commonKey](const WiiTicketKey& k) -> std::optional<AesBlock> {
        const Aes128 aes(commonKey);
        AesBlock out{};
        if (!aesCbcDecrypt(aes, k.iv, k.encrypted, out)) return std::nullopt;
        return out;
    };
}

inline std::vector<u8> buildSyntheticWad(const SyntheticWadSpec& spec) {
    // Minimal synthetic cert chain (256 bytes).
    std::vector<u8> certs(256, 0xCC);

    // Ticket (0x2A4 bytes).
    std::vector<u8> ticket(kWadTicketMinSize, 0);
    putBe32(ticket, 0x00, 0x00010001u);  // RSA-2048
    putBe64(ticket, 0x1DC, spec.titleId);
    ticket[0x1F1] = spec.keyIndex;

    AesBlock tikIv{};
    std::memcpy(tikIv.data(), ticket.data() + 0x1DC, 8);
    AesBlock encTitleKey{};
    aesCbcEncrypt(Aes128(spec.commonKey), tikIv, spec.titleKey, encTitleKey);
    std::memcpy(ticket.data() + 0x1BF, encTitleKey.data(), 16);

    // TMD (0x1E4 + 36 * N bytes).
    const std::size_t n = spec.contents.size();
    std::vector<u8> tmd(0x1E4 + n * 36, 0);
    putBe32(tmd, 0x00, 0x00010001u);  // RSA-2048
    putBe64(tmd, 0x184, spec.requiredIos);
    putBe64(tmd, 0x18C, spec.titleId);
    putBe16(tmd, 0x1DC, spec.titleVersion);
    putBe16(tmd, 0x1DE, static_cast<u16>(n));
    putBe16(tmd, 0x1E0, 0);

    // Encrypted content data section.
    std::vector<u8> data;
    const Aes128 titleAes(spec.titleKey);
    for (std::size_t i = 0; i < n; ++i) {
        const SyntheticContent& c = spec.contents[i];
        const std::array<u8, 20> hash = sha1(c.plain);
        const std::size_t at = 0x1E4 + i * 36;
        putBe32(tmd, at + 0, c.id);
        putBe16(tmd, at + 4, c.index);
        putBe16(tmd, at + 6, c.type);
        putBe64(tmd, at + 8, c.plain.size());
        std::memcpy(tmd.data() + at + 16, hash.data(), 20);

        const std::size_t padded16 = static_cast<std::size_t>(wadAlign16(c.plain.size()));
        const std::size_t padded64 = static_cast<std::size_t>(wadAlign64(c.plain.size()));
        std::vector<u8> paddedPlain(padded16, 0);
        std::memcpy(paddedPlain.data(), c.plain.data(), c.plain.size());

        std::vector<u8> enc(padded16, 0);
        AesBlock iv{};
        iv[0] = static_cast<u8>(c.index >> 8);
        iv[1] = static_cast<u8>(c.index & 0xFFu);
        aesCbcEncrypt(titleAes, iv, paddedPlain, enc);
        enc.resize(padded64, 0);
        data.insert(data.end(), enc.begin(), enc.end());
    }

    // Assemble WAD with 64-byte alignment per section.
    std::vector<u8> wad(0x40, 0);
    putBe32(wad, 0x00, kWadHeaderSize);
    putBe32(wad, 0x04, spec.wadType);
    putBe32(wad, 0x08, static_cast<u32>(certs.size()));
    putBe32(wad, 0x0C, 0);
    putBe32(wad, 0x10, static_cast<u32>(ticket.size()));
    putBe32(wad, 0x14, static_cast<u32>(tmd.size()));
    putBe32(wad, 0x18, static_cast<u32>(data.size()));
    putBe32(wad, 0x1C, 0);

    auto appendAligned = [&](const std::vector<u8>& sec) {
        wad.insert(wad.end(), sec.begin(), sec.end());
        wad.resize(static_cast<std::size_t>(wadAlign64(wad.size())), 0);
    };
    appendAligned(certs);
    appendAligned(ticket);
    appendAligned(tmd);
    appendAligned(data);
    return wad;
}

}  // namespace nl::test

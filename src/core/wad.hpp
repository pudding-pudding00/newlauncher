#pragma once
// Wii WAD parser and streaming content decryptor/verifier (M35). Platform-independent, host-testable.
// Never contains any Wii Common Key: title key decryption is injected via TitleKeyDecrypt (IOS ES_Decrypt on Wii).

#include <cstddef>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "core/fs.hpp"
#include "core/result.hpp"
#include "core/types.hpp"
#include "core/wii_partition.hpp"
#include "core/wii_title.hpp"

namespace nl {

inline constexpr u32 kWadHeaderSize = 0x20u;
inline constexpr u32 kWadTypeInstallable = 0x49730000u;  // "Is\0\0"
inline constexpr u32 kWadTicketMinSize = 0x2A4u;
inline constexpr u32 kWadChunkBytes = 32u * 1024u;
inline constexpr u64 kWadMaxDataBytes = 256ull * 1024u * 1024u;
inline constexpr u32 kWadMaxFileBytes = 64u * 1024u * 1024u;  // streaming remote upload cap

inline constexpr u64 wadAlign16(u64 n) { return (n + 15ull) & ~15ull; }
inline constexpr u64 wadAlign64(u64 n) { return (n + 63ull) & ~63ull; }

struct WadHeader {
    u32 headerSize = 0;
    u32 type = 0;
    u32 certsSize = 0;
    u32 crlSize = 0;
    u32 ticketSize = 0;
    u32 tmdSize = 0;
    u32 dataSize = 0;
    u32 footerSize = 0;
};

struct WadSectionOffsets {
    u64 certs = 0;
    u64 crl = 0;
    u64 ticket = 0;
    u64 tmd = 0;
    u64 data = 0;
    u64 footer = 0;
    u64 totalMinFileBytes = 0;
};

struct WadContentEntry {
    TmdContent tmd;
    u64 wadOffset = 0;      // absolute offset in the .wad file
    u64 paddedSize = 0;     // 64-byte aligned encrypted size in the .wad file
    bool isShared() const { return (tmd.type & 0x8000u) != 0; }
};

struct WadSummary {
    WadHeader header;
    WadSectionOffsets offsets;
    WiiTicketKey ticketKey;
    TmdInfo tmd;
    std::vector<WadContentEntry> contents;
    u64 totalContentBytes = 0;
    std::string displayName;  // optional IMET channel name if extracted
};

using WadProgressFn = std::function<void(u64 doneBytes, u64 totalBytes, const char* stage)>;
using WadPlainChunkFn = std::function<Result<void>(std::span<const u8> plainChunk)>;

// Formats a 64-bit Title ID as 16 lowercase hex chars ("00010001554e4c41") or split ("00010001-554e4c41").
std::string formatTitleIdHex(u64 titleId);
std::string formatTitleIdSplit(u64 titleId);

// Parses the 32-byte WAD header and validates section sizes and offsets (overflow-safe).
Result<WadHeader> parseWadHeader(std::span<const u8> data);
Result<WadSectionOffsets> computeWadOffsets(const WadHeader& h);

// Parses Title ID, encrypted title key, IV, and common key index from a raw Wii ticket.
Result<WiiTicketKey> parseWadTicket(std::span<const u8> ticket, u64* titleIdOut = nullptr);

// Reads and validates WAD header, ticket, and TMD from `path` (does not decrypt contents).
Result<WadSummary> inspectWad(FileSystem& fs, std::string_view path);

// Streams and decrypts a single WAD content in 32 KiB chunks, verifies its SHA-1 against TMD,
// and forwards exact decrypted bytes (without trailing padding) to `onChunk` (if provided).
Result<void> decryptAndVerifyWadContent(FileSystem& fs, std::string_view path, const WadContentEntry& content,
                                        const AesBlock& titleKey, const WadPlainChunkFn& onChunk,
                                        u64* progressDone = nullptr, u64 progressTotal = 0,
                                        const WadProgressFn& progress = {});

// Verifies SHA-1 hashes of all contents in a WAD using `decrypt` for the title key.
// If `outChannelName` is non-null and the title is a channel, extracts its IMET display name from Content 0.
Result<void> verifyWadContents(FileSystem& fs, std::string_view path, const WadSummary& wad,
                               const TitleKeyDecrypt& decrypt, BannerLang lang = BannerLang::English,
                               std::string* outChannelName = nullptr, const WadProgressFn& progress = {});

}  // namespace nl

#include "core/wad.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/sha1.hpp"

namespace nl {

namespace {

constexpr u32 kRsa2048SigType = 0x00010001u;
constexpr u32 kMaxCertsBytes = 64u * 1024u;
constexpr u32 kMaxCrlBytes = 64u * 1024u;
constexpr u32 kMaxTicketBytes = 64u * 1024u;
constexpr u32 kMaxTmdBytes = 256u * 1024u;
constexpr u32 kMaxFooterBytes = 16u * 1024u * 1024u;
constexpr std::size_t kTicketKeyOffset = 0x1BF;
constexpr std::size_t kTicketTitleIdOffset = 0x1DC;
constexpr std::size_t kTicketKeyIndexOffset = 0x1F1;

u32 be32(const u8* p) {
    return (static_cast<u32>(p[0]) << 24) | (static_cast<u32>(p[1]) << 16) | (static_cast<u32>(p[2]) << 8) | p[3];
}

u64 be64(const u8* p) { return (static_cast<u64>(be32(p)) << 32) | be32(p + 4); }

template <class T>
Result<T> invalid(const char* what) {
    return Result<T>::err(Error{ErrorCode::InvalidData, what});
}

Result<void> readExact(FileSystem& fs, std::string_view path, u64 offset, std::span<u8> out) {
    std::size_t gotTotal = 0;
    while (gotTotal < out.size()) {
        auto r = fs.read(path, offset + gotTotal, out.subspan(gotTotal));
        if (!r.isOk()) return Result<void>::err(r.error());
        if (r.value() == 0) return Result<void>::err(Error{ErrorCode::InvalidData, "WAD truncated"});
        gotTotal += r.value();
    }
    return Result<void>::ok();
}

}  // namespace

std::string formatTitleIdHex(u64 titleId) {
    char buf[17];
    std::snprintf(buf, sizeof buf, "%08x%08x", static_cast<unsigned>(titleId >> 32),
                  static_cast<unsigned>(titleId & 0xFFFFFFFFu));
    return std::string(buf);
}

std::string formatTitleIdSplit(u64 titleId) {
    char buf[18];
    std::snprintf(buf, sizeof buf, "%08x-%08x", static_cast<unsigned>(titleId >> 32),
                  static_cast<unsigned>(titleId & 0xFFFFFFFFu));
    return std::string(buf);
}

Result<WadHeader> parseWadHeader(std::span<const u8> data) {
    if (data.size() < kWadHeaderSize) return invalid<WadHeader>("WAD header too short");
    WadHeader h;
    h.headerSize = be32(data.data() + 0x00);
    h.type = be32(data.data() + 0x04);
    h.certsSize = be32(data.data() + 0x08);
    h.crlSize = be32(data.data() + 0x0C);
    h.ticketSize = be32(data.data() + 0x10);
    h.tmdSize = be32(data.data() + 0x14);
    h.dataSize = be32(data.data() + 0x18);
    h.footerSize = be32(data.data() + 0x1C);

    if (h.headerSize != kWadHeaderSize) return invalid<WadHeader>("WAD invalid header size");
    if (h.type != kWadTypeInstallable) return invalid<WadHeader>("WAD unsupported type");
    if (h.certsSize == 0 || h.certsSize > kMaxCertsBytes) return invalid<WadHeader>("WAD invalid cert size");
    if (h.crlSize > kMaxCrlBytes) return invalid<WadHeader>("WAD invalid CRL size");
    if (h.ticketSize < kWadTicketMinSize || h.ticketSize > kMaxTicketBytes)
        return invalid<WadHeader>("WAD invalid ticket size");
    if (h.tmdSize < 0x1E4u || h.tmdSize > kMaxTmdBytes) return invalid<WadHeader>("WAD invalid TMD size");
    if (h.dataSize == 0 || h.dataSize > kWadMaxDataBytes) return invalid<WadHeader>("WAD invalid data size");
    if (h.footerSize > kMaxFooterBytes) return invalid<WadHeader>("WAD invalid footer size");
    return Result<WadHeader>::ok(h);
}

Result<WadSectionOffsets> computeWadOffsets(const WadHeader& h) {
    WadSectionOffsets off;
    off.certs = wadAlign64(h.headerSize);
    off.crl = off.certs + wadAlign64(h.certsSize);
    off.ticket = off.crl + wadAlign64(h.crlSize);
    off.tmd = off.ticket + wadAlign64(h.ticketSize);
    off.data = off.tmd + wadAlign64(h.tmdSize);
    off.footer = off.data + wadAlign64(h.dataSize);
    // The final section (footer if present, otherwise data) may omit trailing alignment padding in some tools.
    off.totalMinFileBytes = h.footerSize > 0 ? (off.footer + h.footerSize) : (off.data + h.dataSize);
    return Result<WadSectionOffsets>::ok(off);
}

Result<WiiTicketKey> parseWadTicket(std::span<const u8> ticket, u64* titleIdOut) {
    if (ticket.size() < kWadTicketMinSize) return invalid<WiiTicketKey>("WAD ticket too short");
    if (be32(ticket.data()) != kRsa2048SigType) return invalid<WiiTicketKey>("WAD ticket signature type unsupported");

    // Real Wii IOS treats key index 1 as the Korean common key and any other byte (including Trucha brute-force
    // bytes written by VC injectors/fakesigners) as the standard Common Key (0).
    const u8 keyIdx = (ticket[kTicketKeyIndexOffset] == 1u) ? 1u : 0u;

    WiiTicketKey key{};
    std::memcpy(key.encrypted.data(), ticket.data() + kTicketKeyOffset, 16);
    key.iv.fill(0);
    std::memcpy(key.iv.data(), ticket.data() + kTicketTitleIdOffset, 8);
    key.index = keyIdx;
    if (titleIdOut != nullptr) *titleIdOut = be64(ticket.data() + kTicketTitleIdOffset);
    return Result<WiiTicketKey>::ok(key);
}

Result<WadSummary> inspectWad(FileSystem& fs, std::string_view path) {
    u8 hdrBuf[kWadHeaderSize];
    if (auto r = readExact(fs, path, 0, hdrBuf); !r.isOk()) return Result<WadSummary>::err(r.error());
    auto hdr = parseWadHeader(hdrBuf);
    if (!hdr.isOk()) return Result<WadSummary>::err(hdr.error());
    auto off = computeWadOffsets(hdr.value());
    if (!off.isOk()) return Result<WadSummary>::err(off.error());

    std::vector<u8> ticketBytes(hdr.value().ticketSize);
    if (auto r = readExact(fs, path, off.value().ticket, ticketBytes); !r.isOk())
        return Result<WadSummary>::err(r.error());
    u64 ticketTid = 0;
    auto key = parseWadTicket(ticketBytes, &ticketTid);
    if (!key.isOk()) return Result<WadSummary>::err(key.error());

    std::vector<u8> tmdBytes(hdr.value().tmdSize);
    if (auto r = readExact(fs, path, off.value().tmd, tmdBytes); !r.isOk()) return Result<WadSummary>::err(r.error());
    if (be32(tmdBytes.data()) != kRsa2048SigType) return invalid<WadSummary>("WAD TMD signature type unsupported");
    auto tmd = parseTmd(tmdBytes);
    if (!tmd.isOk()) return Result<WadSummary>::err(tmd.error());
    if (tmd.value().titleId != ticketTid) return invalid<WadSummary>("WAD ticket/TMD title ID mismatch");
    if (tmd.value().contents.empty()) return invalid<WadSummary>("WAD TMD has no contents");

    WadSummary out;
    out.header = hdr.value();
    out.offsets = off.value();
    out.ticketKey = key.value();
    out.tmd = std::move(tmd.value());
    out.contents.reserve(out.tmd.contents.size());

    u64 rel = 0;
    const u64 dataLimit = wadAlign64(out.header.dataSize);
    for (const TmdContent& c : out.tmd.contents) {
        if (c.size == 0 || c.size > kWadMaxDataBytes) return invalid<WadSummary>("WAD invalid content size");
        const u64 padded = wadAlign64(c.size);
        if (padded > dataLimit - rel) return invalid<WadSummary>("WAD content exceeds data section");
        out.contents.push_back(WadContentEntry{c, out.offsets.data + rel, padded});
        rel += padded;
        out.totalContentBytes += c.size;
    }
    return Result<WadSummary>::ok(std::move(out));
}

Result<void> decryptAndVerifyWadContent(FileSystem& fs, std::string_view path, const WadContentEntry& content,
                                        const AesBlock& titleKey, const WadPlainChunkFn& onChunk,
                                        u64* progressDone, u64 progressTotal, const WadProgressFn& progress) {
    const Aes128 aes(titleKey);
    AesBlock iv{};
    iv[0] = static_cast<u8>(content.tmd.index >> 8);
    iv[1] = static_cast<u8>(content.tmd.index & 0xFFu);

    Sha1 hasher;
    std::vector<u8> encBuf(kWadChunkBytes);
    std::vector<u8> plainBuf(kWadChunkBytes);

    const u64 encTotal = wadAlign16(content.tmd.size);
    u64 encPos = 0;
    u64 plainRemaining = content.tmd.size;

    while (encPos < encTotal) {
        const std::size_t chunk = static_cast<std::size_t>(std::min<u64>(kWadChunkBytes, encTotal - encPos));
        if (auto r = readExact(fs, path, content.wadOffset + encPos, std::span<u8>(encBuf.data(), chunk)); !r.isOk())
            return r;

        AesBlock nextIv{};
        std::memcpy(nextIv.data(), encBuf.data() + chunk - 16, 16);
        if (!aesCbcDecrypt(aes, iv, std::span<const u8>(encBuf.data(), chunk),
                           std::span<u8>(plainBuf.data(), chunk))) {
            return Result<void>::err(Error{ErrorCode::InvalidData, "AES-CBC decrypt failed"});
        }
        iv = nextIv;
        encPos += chunk;

        const std::size_t validBytes = static_cast<std::size_t>(std::min<u64>(chunk, plainRemaining));
        const std::span<const u8> plainSpan(plainBuf.data(), validBytes);
        hasher.update(plainSpan);
        if (onChunk) {
            if (auto r = onChunk(plainSpan); !r.isOk()) return r;
        }
        plainRemaining -= validBytes;
        if (progressDone != nullptr) {
            *progressDone += validBytes;
            if (progress) progress(*progressDone, progressTotal, "verify");
        }
    }

    const std::array<u8, 20> actual = hasher.finish();
    if (actual != content.tmd.sha1) return Result<void>::err(Error{ErrorCode::InvalidData, "WAD content SHA-1 mismatch"});
    return Result<void>::ok();
}

Result<void> verifyWadContents(FileSystem& fs, std::string_view path, const WadSummary& wad,
                               const TitleKeyDecrypt& decrypt, BannerLang lang, std::string* outChannelName,
                               const WadProgressFn& progress) {
    if (!decrypt) return Result<void>::err(Error{ErrorCode::Unsupported, "no title key decryptor"});
    const std::optional<AesBlock> titleKey = decrypt(wad.ticketKey);
    if (!titleKey) return Result<void>::err(Error{ErrorCode::IoError, "ES title key decrypt failed"});

    u64 done = 0;
    std::vector<u8> imetBuf;
    const bool wantImet = outChannelName != nullptr && isChannelTitle(wad.tmd.titleId);

    for (const WadContentEntry& c : wad.contents) {
        const bool captureImet = wantImet && c.tmd.index == 0;
        if (captureImet) imetBuf.clear();
        auto sink = [&](std::span<const u8> chunk) -> Result<void> {
            if (captureImet && imetBuf.size() < kImetReadBytes) {
                const std::size_t take = std::min(chunk.size(), kImetReadBytes - imetBuf.size());
                imetBuf.insert(imetBuf.end(), chunk.begin(), chunk.begin() + static_cast<std::ptrdiff_t>(take));
            }
            return Result<void>::ok();
        };
        if (auto r = decryptAndVerifyWadContent(fs, path, c, *titleKey, captureImet ? WadPlainChunkFn(sink) : WadPlainChunkFn{},
                                                &done, wad.totalContentBytes, progress);
            !r.isOk()) {
            return r;
        }
    }

    if (wantImet && !imetBuf.empty()) *outChannelName = imetChannelName(imetBuf, lang);
    return Result<void>::ok();
}

}  // namespace nl

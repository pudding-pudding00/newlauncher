#include "platform/wad_sysnand.hpp"

#include <gccore.h>
#include <malloc.h>
#include <ogc/cache.h>
#include <ogc/es.h>
#include <ogc/isfs.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "core/text_fold.hpp"
#include "platform/ios_patch.hpp"
#include "platform/log.hpp"
#include "platform/nand_titles.hpp"

namespace nl::platform {

namespace {

struct AlignedFree {
    void operator()(void* p) const { std::free(p); }
};
using AlignedBuf = std::unique_ptr<u8, AlignedFree>;

AlignedBuf alignedAlloc(std::size_t bytes) {
    const std::size_t rounded = (bytes + 31u) & ~std::size_t{31u};
    return AlignedBuf(static_cast<u8*>(memalign(32, rounded == 0 ? 32 : rounded)));
}

struct IsfsStats {
    u32 blockSize;
    u32 freeBlocks;
    u32 usedBlocks;
    u32 badBlocks;
    u32 reservedBlocks;
    u32 freeInodes;
    u32 usedInodes;
};

class StdioWadFileSink final : public WadFileSink {
public:
    StdioWadFileSink(std::string finalPath, std::string tmpPath, std::FILE* fp)
        : finalPath_(std::move(finalPath)), tmpPath_(std::move(tmpPath)), fp_(fp) {}

    ~StdioWadFileSink() override {
        if (fp_ != nullptr) {
            std::fclose(fp_);
            std::remove(tmpPath_.c_str());
        }
    }

    Result<void> writeChunk(std::span<const u8> data) override {
        if (fp_ == nullptr) return Result<void>::err(Error{ErrorCode::IoError, "sink closed"});
        if (data.empty()) return Result<void>::ok();
        if (std::fwrite(data.data(), 1, data.size(), fp_) != data.size())
            return Result<void>::err(Error{ErrorCode::IoError, "write failed"});
        return Result<void>::ok();
    }

    Result<void> finish() override {
        if (fp_ == nullptr) return Result<void>::err(Error{ErrorCode::IoError, "sink closed"});
        const bool ok = std::fflush(fp_) == 0;
        const bool closed = std::fclose(fp_) == 0;
        fp_ = nullptr;
        if (!ok || !closed) {
            std::remove(tmpPath_.c_str());
            return Result<void>::err(Error{ErrorCode::IoError, "flush failed"});
        }
        std::remove(finalPath_.c_str());
        if (std::rename(tmpPath_.c_str(), finalPath_.c_str()) != 0) {
            std::remove(tmpPath_.c_str());
            return Result<void>::err(Error{ErrorCode::IoError, "rename failed"});
        }
        return Result<void>::ok();
    }

    void abort() override {
        if (fp_ != nullptr) {
            std::fclose(fp_);
            fp_ = nullptr;
        }
        std::remove(tmpPath_.c_str());
    }

private:
    std::string finalPath_;
    std::string tmpPath_;
    std::FILE* fp_ = nullptr;
};

Result<void> readExact(FileSystem& fs, std::string_view path, u64 offset, std::span<u8> out) {
    std::size_t got = 0;
    while (got < out.size()) {
        auto r = fs.read(path, offset + got, out.subspan(got));
        if (!r.isOk()) return Result<void>::err(r.error());
        if (r.value() == 0) return Result<void>::err(Error{ErrorCode::InvalidData, "WAD truncated"});
        got += r.value();
    }
    return Result<void>::ok();
}

std::string esErrorText(const char* op, s32 rc) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%s (%d)", op, static_cast<int>(rc));
    return std::string(buf);
}

bool isStubInstalledIos(u64 titleId) {
    u32 size = 0;
    if (ES_GetStoredTMDSize(titleId, &size) < 0 || size == 0 || size > 65536u) return true;
    AlignedBuf buf = alignedAlloc(size);
    if (!buf) return true;
    if (ES_GetStoredTMD(titleId, reinterpret_cast<signed_blob*>(buf.get()), size) < 0) return true;
    auto tmd = parseTmd(std::span<const u8>(buf.get(), size));
    if (!tmd.isOk()) return true;
    return tmd.value().titleVersion >= 0xFF00u;
}

}  // namespace

std::optional<AesBlock> esDecryptWadTitleKey(const WiiTicketKey& k) {
    AlignedBuf ivBuf = alignedAlloc(16);
    AlignedBuf inBuf = alignedAlloc(32);
    AlignedBuf outBuf = alignedAlloc(32);
    if (!ivBuf || !inBuf || !outBuf) return std::nullopt;
    std::memset(inBuf.get(), 0, 32);
    std::memset(outBuf.get(), 0, 32);
    std::memcpy(ivBuf.get(), k.iv.data(), 16);
    std::memcpy(inBuf.get(), k.encrypted.data(), 16);
    DCFlushRange(ivBuf.get(), 32);
    DCFlushRange(inBuf.get(), 32);
    const u32 keynum = k.index == 1u ? ES_KEY_KOREAN : ES_KEY_COMMON;
    if (ES_Decrypt(keynum, reinterpret_cast<u32*>(ivBuf.get()), inBuf.get(), 16, outBuf.get()) < 0) return std::nullopt;
    DCInvalidateRange(outBuf.get(), 32);
    AesBlock key{};
    std::memcpy(key.data(), outBuf.get(), 16);
    return key;
}

WadSinkFactory makeStdioWadSinkFactory() {
    return [](std::string_view finalPath) -> Result<std::unique_ptr<WadFileSink>> {
        std::string dst(finalPath);
        std::string tmp = dst + ".tmp";
        std::FILE* fp = std::fopen(tmp.c_str(), "wb");
        if (fp == nullptr) return Result<std::unique_ptr<WadFileSink>>::err(Error{ErrorCode::IoError, "open tmp failed"});
        return Result<std::unique_ptr<WadFileSink>>::ok(
            std::make_unique<StdioWadFileSink>(std::move(dst), std::move(tmp), fp));
    };
}

std::optional<u64> sysNandFreeBytes() {
    if (ISFS_Initialize() < 0) return std::nullopt;
    AlignedBuf buf = alignedAlloc(sizeof(IsfsStats));
    if (!buf) return std::nullopt;
    std::memset(buf.get(), 0, 32);
    DCFlushRange(buf.get(), 32);
    if (ISFS_GetStats(buf.get()) < 0) return std::nullopt;
    DCInvalidateRange(buf.get(), 32);
    IsfsStats st{};
    std::memcpy(&st, buf.get(), sizeof st);
    if (st.blockSize == 0) return std::nullopt;
    return u64{st.freeBlocks} * u64{st.blockSize};
}

std::vector<ManageableTitle> listSysNandManageableTitles(BannerLang lang) {
    u32 count = 0;
    if (ES_GetNumTitles(&count) < 0 || count == 0) return {};
    AlignedBuf buf = alignedAlloc(count * sizeof(u64));
    if (!buf) return {};
    auto* ids = reinterpret_cast<u64*>(buf.get());
    if (ES_GetTitles(ids, count) < 0) return {};

    std::vector<u64> channelIds;
    std::vector<ManageableTitle> out;
    for (u32 i = 0; i < count; ++i) {
        const u64 tid = ids[i];
        if (!isManageableTitleId(tid, WadTarget::SysNand)) continue;
        u32 slot = 0;
        const WadTitleCategory cat = classifyTitleId(tid, &slot);
        if (cat == WadTitleCategory::DownloadedChannel) {
            channelIds.push_back(tid);
        } else if (cat == WadTitleCategory::CustomIos) {
            if (isStubInstalledIos(tid)) continue;
            char label[32];
            std::snprintf(label, sizeof label, "cIOS %u", static_cast<unsigned>(slot));
            out.push_back(ManageableTitle{tid, label, cat, slot});
        } else {
            out.push_back(ManageableTitle{tid, formatTitleIdSplit(tid), cat, 0});
        }
    }

    const auto named = loadChannelNames(channelIds, lang);
    for (const ChannelInfo& ch : named) {
        out.push_back(ManageableTitle{ch.titleId, channelDisplayName(ch), WadTitleCategory::DownloadedChannel, 0});
    }

    std::sort(out.begin(), out.end(), [](const ManageableTitle& a, const ManageableTitle& b) {
        if (a.category != b.category) return static_cast<u8>(a.category) < static_cast<u8>(b.category);
        return foldForSearch(a.name) < foldForSearch(b.name);
    });
    return out;
}

Result<WadSummary> installWadToSysNand(FileSystem& fs, std::string_view wadPath, const WadSafetyContext& safety,
                                       bool confirmCios, BannerLang lang, const WadProgressFn& progress) {
    auto summaryRes = inspectWad(fs, wadPath);
    if (!summaryRes.isOk()) return Result<WadSummary>::err(summaryRes.error());
    WadSummary wad = std::move(summaryRes.value());

    WadSafetyContext sysSafety = safety;
    sysSafety.target = WadTarget::SysNand;
    if (!sysSafety.checkFreeSpace) {
        if (auto freeBytes = sysNandFreeBytes()) {
            sysSafety.freeNandBytes = *freeBytes;
            sysSafety.checkFreeSpace = true;
        }
    }

    const WadSafetyDecision decision = evaluateWadInstall(wad, sysSafety);
    if (decision.verdict == WadSafetyVerdict::Block)
        return Result<WadSummary>::err(Error{ErrorCode::Unsupported, wadBlockReasonName(decision.reason)});
    if (decision.verdict == WadSafetyVerdict::WarnCios && !confirmCios)
        return Result<WadSummary>::err(Error{ErrorCode::Unsupported, "cios_confirmation_required"});

    // Apply ES Trucha patch when running under stock IOS with AHBPROT off (no-op on Dolphin / cIOS).
    const IosPatchResult patchRes = applyEsTruchaPatch();
    log::line("NL_WAD_ESPATCH %s", iosPatchName(patchRes));

    // Pre-verify content SHA-1 on PPC when ES_Decrypt is permitted (e.g. cIOS/Dolphin); under stock IOS 58
    // ES_Decrypt(ES_KEY_COMMON) is restricted, in which case IOS itself decrypts and verifies SHA-1 during
    // ES_AddContentData / ES_AddContentFinish before ES_AddTitleFinish commits.
    if (esDecryptWadTitleKey(wad.ticketKey).has_value()) {
        std::string channelName;
        if (auto vr = verifyWadContents(fs, wadPath, wad, esDecryptWadTitleKey, lang, &channelName, progress);
            !vr.isOk()) {
            return Result<WadSummary>::err(vr.error());
        }
        wad.displayName = std::move(channelName);
    } else {
        log::line("NL_WAD_PREVERIFY skipped_es_decrypt");
    }

    // Read certs, optional CRL, ticket, and TMD into 32-byte aligned buffers for IOS IPC.
    AlignedBuf certs = alignedAlloc(wad.header.certsSize);
    AlignedBuf crl = wad.header.crlSize > 0 ? alignedAlloc(wad.header.crlSize) : nullptr;
    AlignedBuf ticket = alignedAlloc(wad.header.ticketSize);
    AlignedBuf tmd = alignedAlloc(wad.header.tmdSize);
    AlignedBuf chunkBuf = alignedAlloc(kWadChunkBytes);
    if (!certs || (wad.header.crlSize > 0 && !crl) || !ticket || !tmd || !chunkBuf)
        return Result<WadSummary>::err(Error{ErrorCode::IoError, "out of aligned memory"});

    if (auto r = readExact(fs, wadPath, wad.offsets.certs, std::span<u8>(certs.get(), wad.header.certsSize)); !r.isOk())
        return Result<WadSummary>::err(r.error());
    if (wad.header.crlSize > 0) {
        if (auto r = readExact(fs, wadPath, wad.offsets.crl, std::span<u8>(crl.get(), wad.header.crlSize)); !r.isOk())
            return Result<WadSummary>::err(r.error());
    }
    if (auto r = readExact(fs, wadPath, wad.offsets.ticket, std::span<u8>(ticket.get(), wad.header.ticketSize)); !r.isOk())
        return Result<WadSummary>::err(r.error());
    // Some VC injectors/fakesigners write a non-0/1 byte at ticket 0x1F1 (common_key_index), which causes stock
    // IOS 58 ES_AddTitleStart to return -1029. Normalize any >1 value to 0 (standard Common Key).
    if (wad.header.ticketSize > 0x1F1u && ticket.get()[0x1F1] > 1u) {
        ticket.get()[0x1F1] = 0u;
    }
    if (auto r = readExact(fs, wadPath, wad.offsets.tmd, std::span<u8>(tmd.get(), wad.header.tmdSize)); !r.isOk())
        return Result<WadSummary>::err(r.error());

    DCFlushRange(certs.get(), wad.header.certsSize);
    if (crl) DCFlushRange(crl.get(), wad.header.crlSize);
    DCFlushRange(ticket.get(), wad.header.ticketSize);
    DCFlushRange(tmd.get(), wad.header.tmdSize);

    const auto* certsBlob = reinterpret_cast<const signed_blob*>(certs.get());
    const auto* crlBlob = reinterpret_cast<const signed_blob*>(crl.get());
    const auto* tikBlob = reinterpret_cast<const signed_blob*>(ticket.get());
    const auto* tmdBlob = reinterpret_cast<const signed_blob*>(tmd.get());

    s32 rc = ES_AddTicket(tikBlob, wad.header.ticketSize, certsBlob, wad.header.certsSize, crlBlob, wad.header.crlSize);
    if (rc < 0) return Result<WadSummary>::err(Error{ErrorCode::IoError, esErrorText("ES_AddTicket", rc)});

    rc = ES_AddTitleStart(tmdBlob, wad.header.tmdSize, certsBlob, wad.header.certsSize, crlBlob, wad.header.crlSize);
    if (rc < 0) return Result<WadSummary>::err(Error{ErrorCode::IoError, esErrorText("ES_AddTitleStart", rc)});

    u64 doneBytes = 0;
    for (const WadContentEntry& c : wad.contents) {
        const s32 cfd = ES_AddContentStart(wad.tmd.titleId, c.tmd.id);
        if (cfd < 0) {
            ES_AddTitleCancel();
            return Result<WadSummary>::err(Error{ErrorCode::IoError, esErrorText("ES_AddContentStart", cfd)});
        }

        // ES_AddContentData expects the encrypted content bytes padded to 16/64 bytes as stored in the WAD.
        const u64 sendTotal = c.paddedSize;
        u64 sent = 0;
        while (sent < sendTotal) {
            const u32 step = static_cast<u32>(std::min<u64>(kWadChunkBytes, sendTotal - sent));
            if (auto r = readExact(fs, wadPath, c.wadOffset + sent, std::span<u8>(chunkBuf.get(), step)); !r.isOk()) {
                ES_AddContentFinish(static_cast<u32>(cfd));
                ES_AddTitleCancel();
                return Result<WadSummary>::err(r.error());
            }
            DCFlushRange(chunkBuf.get(), step);
            rc = ES_AddContentData(cfd, chunkBuf.get(), step);
            if (rc < 0) {
                ES_AddContentFinish(static_cast<u32>(cfd));
                ES_AddTitleCancel();
                return Result<WadSummary>::err(Error{ErrorCode::IoError, esErrorText("ES_AddContentData", rc)});
            }
            sent += step;
            doneBytes = std::min(wad.totalContentBytes, doneBytes + step);
            if (progress) progress(doneBytes, wad.totalContentBytes, "install");
        }

        rc = ES_AddContentFinish(static_cast<u32>(cfd));
        if (rc < 0) {
            ES_AddTitleCancel();
            return Result<WadSummary>::err(Error{ErrorCode::IoError, esErrorText("ES_AddContentFinish", rc)});
        }
    }

    rc = ES_AddTitleFinish();
    if (rc < 0) {
        ES_AddTitleCancel();
        return Result<WadSummary>::err(Error{ErrorCode::IoError, esErrorText("ES_AddTitleFinish", rc)});
    }

    if (progress) progress(wad.totalContentBytes, wad.totalContentBytes, "done");
    return Result<WadSummary>::ok(std::move(wad));
}

Result<void> uninstallTitleFromSysNand(u64 titleId, const WadSafetyContext& safety, bool confirmCios) {
    WadSafetyContext sysSafety = safety;
    sysSafety.target = WadTarget::SysNand;
    const WadSafetyDecision decision = evaluateWadUninstall(titleId, sysSafety);
    if (decision.verdict == WadSafetyVerdict::Block)
        return Result<void>::err(Error{ErrorCode::Unsupported, wadBlockReasonName(decision.reason)});
    if (decision.verdict == WadSafetyVerdict::WarnCios && !confirmCios)
        return Result<void>::err(Error{ErrorCode::Unsupported, "cios_confirmation_required"});

    s32 rc = ES_DeleteTitleContent(titleId);
    if (rc < 0 && rc != -106)  // -106 = not found (allow cleaning up orphaned ticket)
        return Result<void>::err(Error{ErrorCode::IoError, esErrorText("ES_DeleteTitleContent", rc)});

    rc = ES_DeleteTitle(titleId);
    if (rc < 0 && rc != -106) return Result<void>::err(Error{ErrorCode::IoError, esErrorText("ES_DeleteTitle", rc)});

    u32 numViews = 0;
    if (ES_GetNumTicketViews(titleId, &numViews) >= 0 && numViews > 0 && numViews <= 64u) {
        AlignedBuf viewsBuf = alignedAlloc(numViews * sizeof(tikview));
        if (viewsBuf) {
            auto* views = reinterpret_cast<tikview*>(viewsBuf.get());
            if (ES_GetTicketViews(titleId, views, numViews) >= 0) {
                for (u32 i = 0; i < numViews; ++i) {
                    (void)ES_DeleteTicket(&views[i]);
                }
            }
        }
    }
    return Result<void>::ok();
}

}  // namespace nl::platform

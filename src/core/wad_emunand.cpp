#include "core/wad_emunand.hpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

namespace nl {

namespace {

constexpr std::size_t kContentMapEntrySize = 28;  // 8 ASCII hex chars + 20-byte SHA-1
constexpr std::size_t kUidEntrySize = 12;         // 8-byte BE Title ID + 4-byte BE UID
constexpr u32 kFirstUserUid = 0x00001000u;

class MemWadFileSink final : public WadFileSink {
public:
    MemWadFileSink(FileSystem& fs, std::string path) : fs_(fs), path_(std::move(path)) {}

    Result<void> writeChunk(std::span<const u8> data) override {
        buf_.insert(buf_.end(), data.begin(), data.end());
        return Result<void>::ok();
    }

    Result<void> finish() override {
        if (aborted_) return Result<void>::err(Error{ErrorCode::IoError, "sink aborted"});
        return fs_.writeAtomic(path_, buf_);
    }

    void abort() override {
        aborted_ = true;
        buf_.clear();
    }

private:
    FileSystem& fs_;
    std::string path_;
    std::vector<u8> buf_;
    bool aborted_ = false;
};

bool equalsNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        char ca = a[i], cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca = static_cast<char>(ca - 'A' + 'a');
        if (cb >= 'A' && cb <= 'Z') cb = static_cast<char>(cb - 'A' + 'a');
        if (ca != cb) return false;
    }
    return true;
}

bool endsWithNoCase(std::string_view s, std::string_view suffix) {
    if (s.size() < suffix.size()) return false;
    return equalsNoCase(s.substr(s.size() - suffix.size()), suffix);
}

std::string hex8(u32 v) {
    char buf[9];
    std::snprintf(buf, sizeof buf, "%08x", static_cast<unsigned>(v));
    return std::string(buf);
}

std::string emuBase(const EmuNandPath& emu) { return emu.device + ":" + emu.folder; }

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

struct SharedMapEntry {
    std::array<char, 8> name{};
    std::array<u8, 20> sha1{};
};

Result<std::vector<SharedMapEntry>> loadContentMap(FileSystem& fs, const std::string& mapPath) {
    auto raw = fs.readAll(mapPath, 2u * 1024u * 1024u);
    if (!raw.isOk()) {
        if (raw.error().code == ErrorCode::NotFound) return Result<std::vector<SharedMapEntry>>::ok({});
        return Result<std::vector<SharedMapEntry>>::err(raw.error());
    }
    const auto& d = raw.value();
    if (d.size() % kContentMapEntrySize != 0)
        return Result<std::vector<SharedMapEntry>>::err(Error{ErrorCode::InvalidData, "corrupt content.map"});
    std::vector<SharedMapEntry> entries;
    entries.reserve(d.size() / kContentMapEntrySize);
    for (std::size_t i = 0; i < d.size(); i += kContentMapEntrySize) {
        SharedMapEntry e;
        std::memcpy(e.name.data(), d.data() + i, 8);
        std::memcpy(e.sha1.data(), d.data() + i + 8, 20);
        entries.push_back(e);
    }
    return Result<std::vector<SharedMapEntry>>::ok(std::move(entries));
}

Result<void> saveContentMap(FileSystem& fs, const std::string& mapPath, const std::vector<SharedMapEntry>& entries) {
    std::vector<u8> raw(entries.size() * kContentMapEntrySize);
    for (std::size_t i = 0; i < entries.size(); ++i) {
        std::memcpy(raw.data() + i * kContentMapEntrySize, entries[i].name.data(), 8);
        std::memcpy(raw.data() + i * kContentMapEntrySize + 8, entries[i].sha1.data(), 20);
    }
    return fs.writeAtomic(mapPath, raw);
}

u32 parseHex8OrZero(const std::array<char, 8>& name) {
    u32 v = 0;
    for (char c : name) {
        v <<= 4;
        if (c >= '0' && c <= '9') v |= static_cast<u32>(c - '0');
        else if (c >= 'a' && c <= 'f') v |= static_cast<u32>(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') v |= static_cast<u32>(c - 'A' + 10);
        else return 0;
    }
    return v;
}

// Appends a Title ID -> UID mapping to `<emu>/sys/uid.sys` if the file exists and does not already contain `titleId`.
Result<void> ensureUidEntry(FileSystem& fs, const std::string& base, u64 titleId) {
    const std::string uidPath = base + "/sys/uid.sys";
    auto raw = fs.readAll(uidPath, 256u * 1024u);
    if (!raw.isOk()) {
        if (raw.error().code == ErrorCode::NotFound) return Result<void>::ok();
        return Result<void>::err(raw.error());
    }
    std::vector<u8> data = std::move(raw.value());
    if (data.size() % kUidEntrySize != 0) return Result<void>::ok();

    u32 maxUid = kFirstUserUid - 1u;
    for (std::size_t i = 0; i < data.size(); i += kUidEntrySize) {
        const u64 tid = (u64{data[i]} << 56) | (u64{data[i + 1]} << 48) | (u64{data[i + 2]} << 40) |
                        (u64{data[i + 3]} << 32) | (u64{data[i + 4]} << 24) | (u64{data[i + 5]} << 16) |
                        (u64{data[i + 6]} << 8) | u64{data[i + 7]};
        if (tid == titleId) return Result<void>::ok();
        const u32 uid = (u32{data[i + 8]} << 24) | (u32{data[i + 9]} << 16) | (u32{data[i + 10]} << 8) | u32{data[i + 11]};
        if (uid > maxUid) maxUid = uid;
    }

    const u32 newUid = maxUid + 1u;
    u8 rec[kUidEntrySize] = {
        static_cast<u8>(titleId >> 56), static_cast<u8>(titleId >> 48), static_cast<u8>(titleId >> 40),
        static_cast<u8>(titleId >> 32), static_cast<u8>(titleId >> 24), static_cast<u8>(titleId >> 16),
        static_cast<u8>(titleId >> 8),  static_cast<u8>(titleId),
        static_cast<u8>(newUid >> 24),  static_cast<u8>(newUid >> 16),  static_cast<u8>(newUid >> 8),
        static_cast<u8>(newUid),
    };
    data.insert(data.end(), rec, rec + kUidEntrySize);
    return fs.writeAtomic(uidPath, data);
}

void removeFilesInDir(FileSystem& fs, const std::string& dir) {
    auto entries = fs.list(dir);
    if (!entries.isOk()) return;
    for (const DirEntry& e : entries.value()) {
        const std::string child = joinPath(dir, e.name);
        if (e.isDir) removeFilesInDir(fs, child);
        else (void)fs.removeFile(child);
    }
}

}  // namespace

WadSinkFactory makeMemoryWadSinkFactory(FileSystem& fs) {
    return [&fs](std::string_view finalPath) -> Result<std::unique_ptr<WadFileSink>> {
        return Result<std::unique_ptr<WadFileSink>>::ok(std::make_unique<MemWadFileSink>(fs, std::string(finalPath)));
    };
}

std::vector<WadFileEntry> scanWadFiles(FileSystem& fs, std::span<const std::string> deviceRoots) {
    std::vector<WadFileEntry> out;
    for (const std::string& root : deviceRoots) {
        auto top = fs.list(root);
        if (!top.isOk()) continue;
        for (const DirEntry& d : top.value()) {
            if (!d.isDir || !equalsNoCase(d.name, "wad")) continue;
            const std::string wadDir = joinPath(root, d.name);
            auto files = fs.list(wadDir);
            if (!files.isOk()) continue;
            for (const DirEntry& f : files.value()) {
                if (f.isDir || f.size == 0 || !endsWithNoCase(f.name, ".wad")) continue;
                out.push_back(WadFileEntry{joinPath(wadDir, f.name), f.name, f.size});
            }
        }
    }
    std::sort(out.begin(), out.end(), [](const WadFileEntry& a, const WadFileEntry& b) { return a.path < b.path; });
    return out;
}

Result<WadSummary> installWadToEmuNand(FileSystem& fs, const EmuNandPath& emu, std::string_view wadPath,
                                       const TitleKeyDecrypt& decrypt, const WadSafetyContext& safety,
                                       const WadSinkFactory& sinkFactory, BannerLang lang,
                                       const WadProgressFn& progress) {
    auto summaryRes = inspectWad(fs, wadPath);
    if (!summaryRes.isOk()) return Result<WadSummary>::err(summaryRes.error());
    WadSummary wad = std::move(summaryRes.value());

    WadSafetyContext emuSafety = safety;
    emuSafety.target = WadTarget::EmuNand;
    const WadSafetyDecision decision = evaluateWadInstall(wad, emuSafety);
    if (decision.verdict != WadSafetyVerdict::Allow)
        return Result<WadSummary>::err(Error{ErrorCode::Unsupported, wadBlockReasonName(decision.reason)});

    if (!decrypt) return Result<WadSummary>::err(Error{ErrorCode::Unsupported, "no title key decryptor"});
    const std::optional<AesBlock> titleKey = decrypt(wad.ticketKey);
    if (!titleKey) return Result<WadSummary>::err(Error{ErrorCode::IoError, "ES title key decrypt failed"});

    const WadSinkFactory makeSink = sinkFactory ? sinkFactory : makeMemoryWadSinkFactory(fs);

    const std::string base = emuBase(emu);
    const std::string hi = hex8(static_cast<u32>(wad.tmd.titleId >> 32));
    const std::string lo = hex8(static_cast<u32>(wad.tmd.titleId & 0xFFFFFFFFu));
    const std::string ticketDir = base + "/ticket/" + hi;
    const std::string titleDir = base + "/title/" + hi + "/" + lo;
    const std::string contentDir = titleDir + "/content";
    const std::string dataDir = titleDir + "/data";
    const std::string sharedDir = base + "/shared1";
    const std::string mapPath = sharedDir + "/content.map";

    if (auto r = fs.makeDirs(ticketDir); !r.isOk()) return Result<WadSummary>::err(r.error());
    if (auto r = fs.makeDirs(contentDir); !r.isOk()) return Result<WadSummary>::err(r.error());
    if (auto r = fs.makeDirs(dataDir); !r.isOk()) return Result<WadSummary>::err(r.error());

    bool hasShared = false;
    for (const WadContentEntry& c : wad.contents)
        if (c.isShared()) hasShared = true;

    std::vector<SharedMapEntry> sharedMap;
    bool sharedMapDirty = false;
    if (hasShared) {
        if (auto r = fs.makeDirs(sharedDir); !r.isOk()) return Result<WadSummary>::err(r.error());
        auto m = loadContentMap(fs, mapPath);
        if (!m.isOk()) return Result<WadSummary>::err(m.error());
        sharedMap = std::move(m.value());
    }

    std::vector<std::string> createdFiles;
    auto rollback = [&]() {
        for (const std::string& p : createdFiles) (void)fs.removeFile(p);
    };

    u64 doneBytes = 0;
    std::vector<u8> imetBuf;
    const bool wantImet = isChannelTitle(wad.tmd.titleId);

    for (const WadContentEntry& c : wad.contents) {
        std::string targetPath;
        bool writeFile = true;
        bool isNewShared = false;
        std::array<char, 8> newSharedName{};

        if (c.isShared()) {
            const auto it = std::find_if(sharedMap.begin(), sharedMap.end(),
                                         [&](const SharedMapEntry& e) { return e.sha1 == c.tmd.sha1; });
            if (it != sharedMap.end()) {
                const std::string existing = sharedDir + "/" + std::string(it->name.data(), 8) + ".app";
                // Verify the shared content already exists on disk; if missing, recreate it.
                u8 probe[1];
                auto pr = fs.read(existing, 0, probe);
                if (pr.isOk() && pr.value() > 0) {
                    writeFile = false;
                } else {
                    targetPath = existing;
                }
            } else {
                u32 nextId = 0;
                for (const SharedMapEntry& e : sharedMap) {
                    const u32 id = parseHex8OrZero(e.name);
                    if (id >= nextId) nextId = id + 1u;
                }
                const std::string idStr = hex8(nextId);
                std::memcpy(newSharedName.data(), idStr.data(), 8);
                targetPath = sharedDir + "/" + idStr + ".app";
                isNewShared = true;
            }
        } else {
            targetPath = contentDir + "/" + hex8(c.tmd.id) + ".app";
        }

        std::unique_ptr<WadFileSink> sink;
        if (writeFile) {
            auto s = makeSink(targetPath);
            if (!s.isOk()) {
                rollback();
                return Result<WadSummary>::err(s.error());
            }
            sink = std::move(s.value());
        }

        const bool captureImet = wantImet && c.tmd.index == 0;
        if (captureImet) imetBuf.clear();

        auto onChunk = [&](std::span<const u8> plain) -> Result<void> {
            if (captureImet && imetBuf.size() < kImetReadBytes) {
                const std::size_t take = std::min(plain.size(), kImetReadBytes - imetBuf.size());
                imetBuf.insert(imetBuf.end(), plain.begin(), plain.begin() + static_cast<std::ptrdiff_t>(take));
            }
            if (sink) return sink->writeChunk(plain);
            return Result<void>::ok();
        };

        if (auto r = decryptAndVerifyWadContent(fs, wadPath, c, *titleKey, onChunk, &doneBytes, wad.totalContentBytes,
                                                progress);
            !r.isOk()) {
            if (sink) sink->abort();
            rollback();
            return Result<WadSummary>::err(r.error());
        }

        if (sink) {
            if (auto r = sink->finish(); !r.isOk()) {
                sink->abort();
                rollback();
                return Result<WadSummary>::err(r.error());
            }
            createdFiles.push_back(targetPath);
        }

        if (isNewShared) {
            sharedMap.push_back(SharedMapEntry{newSharedName, c.tmd.sha1});
            sharedMapDirty = true;
        }
    }

    if (sharedMapDirty) {
        if (auto r = saveContentMap(fs, mapPath, sharedMap); !r.isOk()) {
            rollback();
            return Result<WadSummary>::err(r.error());
        }
    }

    // Write raw TMD and Ticket from the WAD.
    std::vector<u8> tmdBytes(wad.header.tmdSize);
    if (auto r = readExact(fs, wadPath, wad.offsets.tmd, tmdBytes); !r.isOk()) {
        rollback();
        return Result<WadSummary>::err(r.error());
    }
    const std::string tmdPath = contentDir + "/title.tmd";
    if (auto r = fs.writeAtomic(tmdPath, tmdBytes); !r.isOk()) {
        rollback();
        return Result<WadSummary>::err(r.error());
    }
    createdFiles.push_back(tmdPath);

    std::vector<u8> ticketBytes(wad.header.ticketSize);
    if (auto r = readExact(fs, wadPath, wad.offsets.ticket, ticketBytes); !r.isOk()) {
        rollback();
        return Result<WadSummary>::err(r.error());
    }
    const std::string tikPath = ticketDir + "/" + lo + ".tik";
    if (auto r = fs.writeAtomic(tikPath, ticketBytes); !r.isOk()) {
        rollback();
        return Result<WadSummary>::err(r.error());
    }

    if (auto r = ensureUidEntry(fs, base, wad.tmd.titleId); !r.isOk()) {
        return Result<WadSummary>::err(r.error());
    }

    if (wantImet && !imetBuf.empty()) wad.displayName = imetChannelName(imetBuf, lang);
    if (progress) progress(wad.totalContentBytes, wad.totalContentBytes, "done");
    return Result<WadSummary>::ok(std::move(wad));
}

Result<void> uninstallTitleFromEmuNand(FileSystem& fs, const EmuNandPath& emu, u64 titleId,
                                       const WadSafetyContext& safety, bool removeSaves) {
    WadSafetyContext emuSafety = safety;
    emuSafety.target = WadTarget::EmuNand;
    const WadSafetyDecision decision = evaluateWadUninstall(titleId, emuSafety);
    if (decision.verdict != WadSafetyVerdict::Allow)
        return Result<void>::err(Error{ErrorCode::Unsupported, wadBlockReasonName(decision.reason)});

    const std::string base = emuBase(emu);
    const std::string hi = hex8(static_cast<u32>(titleId >> 32));
    const std::string lo = hex8(static_cast<u32>(titleId & 0xFFFFFFFFu));
    const std::string tikPath = base + "/ticket/" + hi + "/" + lo + ".tik";
    const std::string contentDir = base + "/title/" + hi + "/" + lo + "/content";
    const std::string dataDir = base + "/title/" + hi + "/" + lo + "/data";

    if (auto r = fs.removeFile(tikPath); !r.isOk()) return r;
    removeFilesInDir(fs, contentDir);
    if (removeSaves) removeFilesInDir(fs, dataDir);
    return Result<void>::ok();
}

std::vector<EmuTitle> listEmuNandManageableTitles(FileSystem& fs, const EmuNandPath& emu, BannerLang lang) {
    // Channels (00010001) use scanEmuNand to pick up IMET names; also add Game Channels (00010004) and DLC (00010005).
    std::vector<EmuTitle> out = scanEmuNand(fs, emu, lang);
    const std::string base = emuBase(emu);
    constexpr const char* kExtraGroups[] = {"00010004", "00010005"};
    for (const char* grp : kExtraGroups) {
        const std::string grpDir = base + "/title/" + grp;
        auto subs = fs.list(grpDir);
        if (!subs.isOk()) continue;
        for (const DirEntry& sub : subs.value()) {
            if (!sub.isDir || sub.name.size() != 8) continue;
            const auto tid = parseTitleIdHex(std::string(grp) + sub.name);
            if (!tid) continue;
            const std::string tmdPath = grpDir + "/" + sub.name + "/content/title.tmd";
            auto raw = fs.readAll(tmdPath, 256u * 1024u);
            if (!raw.isOk()) continue;
            auto tmd = parseTmd(raw.value());
            if (!tmd.isOk()) continue;
            EmuTitle t;
            t.titleId = *tid;
            t.name = formatTitleIdSplit(*tid);
            if (auto c0 = contentIdForIndex(tmd.value(), 0)) {
                t.content0 = *c0;
                t.content0Path = grpDir + "/" + sub.name + "/content/" + hex8(*c0) + ".app";
            }
            out.push_back(std::move(t));
        }
    }
    return out;
}

}  // namespace nl

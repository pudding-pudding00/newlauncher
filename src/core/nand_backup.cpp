#include "core/nand_backup.hpp"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace nl {

namespace {

constexpr int kMaxNandDepth = 16;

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

bool isSafeExternalDevice(std::string_view dev) {
    if (equalsNoCase(dev, "sd") || equalsNoCase(dev, "usb")) return true;
    if (dev.size() == 4 && equalsNoCase(dev.substr(0, 3), "usb") && dev[3] >= '2' && dev[3] <= '9') return true;
    return false;
}

struct PendingFile {
    std::string src;
    std::string dst;
    u64 size = 0;
};

void collectNandTree(FileSystem& fs, const std::string& nandDir, const std::string& dstDir, int depth,
                     std::vector<std::string>& dirs, std::vector<PendingFile>& files, u64& totalBytes,
                     u32& skipped) {
    if (depth > kMaxNandDepth) return;
    auto list = fs.list(nandDir);
    if (!list.isOk()) {
        ++skipped;
        return;
    }
    for (const DirEntry& e : list.value()) {
        if (e.name.empty() || e.name == "." || e.name == "..") continue;
        // Skip volatile /tmp directory at NAND root.
        if (depth == 0 && e.isDir && e.name == "tmp") continue;

        const std::string srcChild =
            (nandDir == "nand:/" || nandDir == "nand:") ? ("nand:/" + e.name) : (nandDir + "/" + e.name);
        const std::string dstChild = joinPath(dstDir, e.name);
        if (e.isDir) {
            dirs.push_back(dstChild);
            collectNandTree(fs, srcChild, dstChild, depth + 1, dirs, files, totalBytes, skipped);
        } else {
            files.push_back(PendingFile{srcChild, dstChild, e.size});
            totalBytes += e.size;
        }
    }
}

Result<u64> copyStreamingFile(FileSystem& fs, const std::string& src, const std::string& dst, u64 expectedSize,
                              const WadSinkFactory& makeSink, u64& doneBytes, u64 totalBytes,
                              const WadProgressFn& progress) {
    auto sinkRes = makeSink(dst);
    if (!sinkRes.isOk()) return Result<u64>::err(sinkRes.error());
    auto sink = std::move(sinkRes.value());

    std::vector<u8> buf(kWadChunkBytes);
    u64 offset = 0;
    while (true) {
        auto rd = fs.read(src, offset, buf);
        if (!rd.isOk()) {
            sink->abort();
            return Result<u64>::err(rd.error());
        }
        const std::size_t got = rd.value();
        if (got == 0) break;
        if (auto wr = sink->writeChunk(std::span<const u8>(buf.data(), got)); !wr.isOk()) {
            sink->abort();
            return Result<u64>::err(wr.error());
        }
        offset += got;
        doneBytes += got;
        if (progress) progress(std::min(doneBytes, totalBytes), totalBytes, "backup");
        if (expectedSize > 0 && offset >= expectedSize && got < buf.size()) break;
    }

    if (auto fin = sink->finish(); !fin.isOk()) {
        sink->abort();
        return Result<u64>::err(fin.error());
    }
    return Result<u64>::ok(offset);
}

}  // namespace

bool isNandBackupDestAllowed(std::string_view dest) {
    if (dest.empty() || dest.size() > 160) return false;
    if (dest.find('\\') != std::string_view::npos) return false;
    for (char c : dest) {
        if (static_cast<unsigned char>(c) < 0x20u || c == 0x7F) return false;
    }
    const std::size_t colon = dest.find(":/");
    if (colon == std::string_view::npos || colon == 0) return false;
    if (!isSafeExternalDevice(dest.substr(0, colon))) return false;
    std::string_view rest = dest.substr(colon + 2);
    while (!rest.empty() && rest.back() == '/') rest.remove_suffix(1);
    if (rest.empty()) return false;  // must be a subfolder, never the device root
    while (!rest.empty()) {
        const std::size_t slash = rest.find('/');
        const std::string_view part = rest.substr(0, slash);
        if (part.empty() || part == "." || part == "..") return false;
        rest = (slash == std::string_view::npos) ? std::string_view{} : rest.substr(slash + 1);
    }
    return true;
}

Result<NandBackupStats> backupNandToFolder(FileSystem& fs, std::string_view destDir, const WadSinkFactory& sinkFactory,
                                           const WadProgressFn& progress) {
    if (!isNandBackupDestAllowed(destDir))
        return Result<NandBackupStats>::err(Error{ErrorCode::Unsupported, "invalid backup destination"});

    std::string dst(destDir);
    while (!dst.empty() && dst.back() == '/') dst.pop_back();

    if (auto r = fs.makeDirs(dst); !r.isOk()) return Result<NandBackupStats>::err(r.error());

    // Verify nand:/ (real Wii ISFS) or nand: (in-memory FileSystem) is readable.
    std::string nandRoot = "nand:/";
    auto rootList = fs.list(nandRoot);
    if (!rootList.isOk() || rootList.value().empty()) {
        auto alt = fs.list("nand:");
        if (alt.isOk() && !alt.value().empty()) {
            nandRoot = "nand:";
            rootList = std::move(alt);
        }
    }
    if (!rootList.isOk()) return Result<NandBackupStats>::err(rootList.error());

    std::vector<std::string> dirs;
    std::vector<PendingFile> files;
    u64 totalBytes = 0;
    u32 skipped = 0;
    collectNandTree(fs, nandRoot, dst, 0, dirs, files, totalBytes, skipped);

    NandBackupStats stats;
    stats.destDir = dst;
    stats.filesSkipped = skipped;

    for (const std::string& d : dirs) {
        if (auto r = fs.makeDirs(d); !r.isOk()) return Result<NandBackupStats>::err(r.error());
        ++stats.dirsCreated;
    }

    const WadSinkFactory makeSink = sinkFactory ? sinkFactory : makeMemoryWadSinkFactory(fs);
    u64 doneBytes = 0;
    for (const PendingFile& f : files) {
        auto copied = copyStreamingFile(fs, f.src, f.dst, f.size, makeSink, doneBytes, totalBytes, progress);
        if (copied.isOk()) {
            ++stats.filesCopied;
            stats.bytesCopied += copied.value();
        } else {
            ++stats.filesSkipped;
        }
    }

    char manifest[256];
    std::snprintf(manifest, sizeof manifest,
                  "type=isfs_nand_backup\nfiles_copied=%u\nfiles_skipped=%u\ndirs_created=%u\nbytes_copied=%llu\n",
                  static_cast<unsigned>(stats.filesCopied), static_cast<unsigned>(stats.filesSkipped),
                  static_cast<unsigned>(stats.dirsCreated), static_cast<unsigned long long>(stats.bytesCopied));
    const std::string_view mview(manifest);
    (void)fs.writeAtomic(joinPath(dst, "backup_manifest.txt"),
                         std::span<const u8>(reinterpret_cast<const u8*>(mview.data()), mview.size()));

    if (progress) progress(totalBytes, totalBytes, "done");
    return Result<NandBackupStats>::ok(std::move(stats));
}

}  // namespace nl

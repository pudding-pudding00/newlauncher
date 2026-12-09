#include "core/homebrew_apps.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <unordered_set>

#include "core/dol.hpp"
#include "core/elf.hpp"
#include "core/launch_args.hpp"
#include "core/launch_layout.hpp"

namespace nl {

namespace {

constexpr std::size_t kMaxMetaXmlBytes = 64 * 1024;
constexpr std::size_t kMaxElfBytes = 12 * 1024 * 1024;

std::string toLowerAscii(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<char>(std::tolower(c)));
    return out;
}

bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

std::string trimWhitespace(std::string_view s) {
    std::size_t a = 0;
    while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    std::size_t b = s.size();
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return std::string(s.substr(a, b - a));
}

std::string decodeXmlEntities(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] != '&') {
            out.push_back(s[i]);
            continue;
        }
        const std::size_t semi = s.find(';', i + 1);
        if (semi == std::string_view::npos || semi - i > 10) {
            out.push_back(s[i]);
            continue;
        }
        const std::string_view ent = s.substr(i + 1, semi - i - 1);
        if (ent == "amp") {
            out.push_back('&');
            i = semi;
        } else if (ent == "lt") {
            out.push_back('<');
            i = semi;
        } else if (ent == "gt") {
            out.push_back('>');
            i = semi;
        } else if (ent == "quot") {
            out.push_back('"');
            i = semi;
        } else if (ent == "apos") {
            out.push_back('\'');
            i = semi;
        } else if (ent.size() >= 2 && ent[0] == '#') {
            unsigned val = 0;
            bool ok = true;
            if (ent[1] == 'x' || ent[1] == 'X') {
                if (ent.size() < 3) ok = false;
                for (std::size_t k = 2; ok && k < ent.size(); ++k) {
                    const char c = ent[k];
                    if (c >= '0' && c <= '9') val = val * 16 + static_cast<unsigned>(c - '0');
                    else if (c >= 'a' && c <= 'f') val = val * 16 + static_cast<unsigned>(c - 'a' + 10);
                    else if (c >= 'A' && c <= 'F') val = val * 16 + static_cast<unsigned>(c - 'A' + 10);
                    else ok = false;
                }
            } else {
                for (std::size_t k = 1; ok && k < ent.size(); ++k) {
                    const char c = ent[k];
                    if (c >= '0' && c <= '9') val = val * 10 + static_cast<unsigned>(c - '0');
                    else ok = false;
                }
            }
            if (ok && val >= 0x20 && val <= 0x7E) {
                out.push_back(static_cast<char>(val));
                i = semi;
            } else {
                out.push_back(s[i]);
            }
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

std::string stripCdata(std::string_view s) {
    constexpr std::string_view kOpen = "<![CDATA[";
    constexpr std::string_view kClose = "]]>";
    if (s.size() >= kOpen.size() + kClose.size() && s.substr(0, kOpen.size()) == kOpen &&
        s.substr(s.size() - kClose.size()) == kClose) {
        return std::string(s.substr(kOpen.size(), s.size() - kOpen.size() - kClose.size()));
    }
    return decodeXmlEntities(s);
}

// Extracts the inner text of the first <tag>...</tag> element (case-insensitive tag match).
std::string extractTag(std::string_view xml, std::string_view tag) {
    const std::string lowerXml = toLowerAscii(xml);
    const std::string openNeedle = "<" + toLowerAscii(tag);
    const std::string closeNeedle = "</" + toLowerAscii(tag) + ">";

    std::size_t pos = 0;
    while (pos < lowerXml.size()) {
        const std::size_t start = lowerXml.find(openNeedle, pos);
        if (start == std::string::npos) return {};
        const std::size_t afterName = start + openNeedle.size();
        if (afterName >= lowerXml.size()) return {};
        const char next = lowerXml[afterName];
        if (next != '>' && !std::isspace(static_cast<unsigned char>(next)) && next != '/') {
            pos = afterName;
            continue;
        }
        const std::size_t openEnd = lowerXml.find('>', afterName);
        if (openEnd == std::string::npos) return {};
        if (openEnd > start && lowerXml[openEnd - 1] == '/') return {};  // self-closing
        const std::size_t closeStart = lowerXml.find(closeNeedle, openEnd + 1);
        if (closeStart == std::string::npos) return {};
        return trimWhitespace(stripCdata(trimWhitespace(xml.substr(openEnd + 1, closeStart - openEnd - 1))));
    }
    return {};
}

std::vector<std::string> extractArguments(std::string_view xml) {
    std::vector<std::string> out;
    const std::string lowerXml = toLowerAscii(xml);
    const std::size_t argsOpen = lowerXml.find("<arguments>");
    if (argsOpen == std::string::npos) return out;
    const std::size_t argsClose = lowerXml.find("</arguments>", argsOpen + 11);
    if (argsClose == std::string::npos) return out;

    const std::string_view block = xml.substr(argsOpen + 11, argsClose - (argsOpen + 11));
    const std::string lowerBlock = toLowerAscii(block);
    std::size_t pos = 0;
    while (pos < lowerBlock.size()) {
        const std::size_t start = lowerBlock.find("<arg", pos);
        if (start == std::string::npos) break;
        const std::size_t afterName = start + 4;
        if (afterName >= lowerBlock.size()) break;
        const char next = lowerBlock[afterName];
        if (next != '>' && !std::isspace(static_cast<unsigned char>(next)) && next != '/') {
            pos = afterName;
            continue;
        }
        const std::size_t openEnd = lowerBlock.find('>', afterName);
        if (openEnd == std::string::npos) break;
        if (lowerBlock[openEnd - 1] == '/') {
            pos = openEnd + 1;
            continue;
        }
        const std::size_t closeStart = lowerBlock.find("</arg>", openEnd + 1);
        if (closeStart == std::string::npos) break;
        std::string arg = trimWhitespace(stripCdata(trimWhitespace(block.substr(openEnd + 1, closeStart - openEnd - 1))));
        if (!arg.empty()) out.push_back(std::move(arg));
        pos = closeStart + 6;
    }
    return out;
}

bool isSelfFolder(std::string_view dirName) {
    return equalsIgnoreCase(dirName, "rivo") || equalsIgnoreCase(dirName, "newlauncher");
}

std::string normalizeRoot(std::string_view root) {
    std::string r(root);
    while (!r.empty() && r.back() == '/') r.pop_back();
    return r;
}

}  // namespace

HomebrewMeta parseHomebrewMetaXml(std::string_view xml) {
    HomebrewMeta m;
    m.name = extractTag(xml, "name");
    m.coder = extractTag(xml, "coder");
    m.version = extractTag(xml, "version");
    m.shortDescription = extractTag(xml, "short_description");
    m.longDescription = extractTag(xml, "long_description");
    m.arguments = extractArguments(xml);
    return m;
}

std::vector<HomebrewApp> scanHomebrewApps(FileSystem& fs, std::span<const std::string_view> roots,
                                          std::string_view selfDolPath) {
    std::vector<HomebrewApp> apps;
    std::unordered_set<std::string> seenDirs;

    for (std::string_view rawRoot : roots) {
        const std::string root = normalizeRoot(rawRoot);
        if (root.empty()) continue;
        const std::string appsDir = joinPath(root, "apps");
        auto listed = fs.list(appsDir);
        if (!listed.isOk()) continue;

        for (const DirEntry& dir : listed.value()) {
            if (!dir.isDir || dir.name.empty() || dir.name[0] == '.') continue;
            if (isSelfFolder(dir.name)) continue;

            const std::string key = toLowerAscii(dir.name);
            if (seenDirs.count(key) != 0) continue;

            const std::string appDir = joinPath(appsDir, dir.name);
            auto files = fs.list(appDir);
            if (!files.isOk()) continue;

            std::string dolFile;
            std::string elfFile;
            std::string metaFile;
            for (const DirEntry& f : files.value()) {
                if (f.isDir) continue;
                if (equalsIgnoreCase(f.name, "boot.dol")) dolFile = f.name;
                else if (equalsIgnoreCase(f.name, "boot.elf")) elfFile = f.name;
                else if (equalsIgnoreCase(f.name, "meta.xml")) metaFile = f.name;
            }

            if (dolFile.empty() && elfFile.empty()) continue;

            const bool isElf = dolFile.empty();
            const std::string execPath = joinPath(appDir, isElf ? elfFile : dolFile);
            if (!selfDolPath.empty() && equalsIgnoreCase(execPath, selfDolPath)) continue;

            HomebrewApp app;
            app.dirName = dir.name;
            app.device = root;
            app.dolPath = execPath;
            app.isElf = isElf;

            if (!metaFile.empty()) {
                auto xmlBytes = fs.readAll(joinPath(appDir, metaFile), kMaxMetaXmlBytes);
                if (xmlBytes.isOk() && !xmlBytes.value().empty()) {
                    const std::string_view xml(reinterpret_cast<const char*>(xmlBytes.value().data()),
                                               xmlBytes.value().size());
                    HomebrewMeta meta = parseHomebrewMetaXml(xml);
                    app.name = std::move(meta.name);
                    app.coder = std::move(meta.coder);
                    app.version = std::move(meta.version);
                    app.shortDescription = std::move(meta.shortDescription);
                    app.longDescription = std::move(meta.longDescription);
                    app.arguments = std::move(meta.arguments);
                }
            }
            if (app.name.empty()) app.name = app.dirName;

            seenDirs.insert(key);
            apps.push_back(std::move(app));
        }
    }

    std::sort(apps.begin(), apps.end(), [](const HomebrewApp& a, const HomebrewApp& b) {
        const std::string la = toLowerAscii(a.name);
        const std::string lb = toLowerAscii(b.name);
        if (la != lb) return la < lb;
        return toLowerAscii(a.dirName) < toLowerAscii(b.dirName);
    });
    return apps;
}

Result<HomebrewLaunch> planHomebrewLaunch(FileSystem& fs, const HomebrewApp& app) {
    HomebrewLaunch out;
    out.plan.dolPath = app.dolPath;
    out.plan.args.push_back(app.dolPath);
    for (const std::string& a : app.arguments) out.plan.args.push_back(a);

    auto argv = packArgvBlock(out.plan.args, kArgsAddr);
    if (!argv.isOk()) return Result<HomebrewLaunch>::err(argv.error());
    out.plan.argvBlock = std::move(argv.value());

    if (app.isElf) {
        auto elfBytes = fs.readAll(app.dolPath, kMaxElfBytes);
        if (!elfBytes.isOk()) return Result<HomebrewLaunch>::err(elfBytes.error());
        auto conv = elfToDol(elfBytes.value(), kMaxDolBytes);
        if (!conv.isOk()) return Result<HomebrewLaunch>::err(conv.error());
        out.plan.dolSize = static_cast<u32>(conv.value().size());
        out.convertedDol = std::move(conv.value());
        return Result<HomebrewLaunch>::ok(std::move(out));
    }

    const auto sizeOpt = fileSize(fs, app.dolPath);
    if (!sizeOpt) return Result<HomebrewLaunch>::err(Error{ErrorCode::NotFound, app.dolPath});
    const u64 sz = *sizeOpt;
    if (sz < kDolHeaderBytes || sz > kMaxDolBytes)
        return Result<HomebrewLaunch>::err(Error{ErrorCode::InvalidData, app.dolPath});

    std::array<u8, kDolHeaderBytes> head{};
    auto rd = fs.read(app.dolPath, 0, head);
    if (!rd.isOk() || rd.value() < kDolHeaderBytes)
        return Result<HomebrewLaunch>::err(Error{ErrorCode::InvalidData, app.dolPath});
    auto hdr = parseDol(head, sz);
    if (!hdr.isOk()) return Result<HomebrewLaunch>::err(hdr.error());

    out.plan.dolSize = static_cast<u32>(sz);
    return Result<HomebrewLaunch>::ok(std::move(out));
}

namespace {

constexpr int kMaxUninstallDepth = 16;

bool isSafeDirName(std::string_view name) {
    if (name.empty() || name == "." || name == "..") return false;
    for (char c : name) {
        if (c == '/' || c == '\\' || c == ':' || static_cast<unsigned char>(c) < 0x20) return false;
    }
    return true;
}

Result<void> removeDirRecursive(FileSystem& fs, const std::string& dir, int depth) {
    if (depth > kMaxUninstallDepth) return Result<void>::err(Error{ErrorCode::InvalidData, "too deep"});
    auto listed = fs.list(dir);
    if (!listed.isOk()) {
        if (listed.error().code == ErrorCode::NotFound) return Result<void>::ok();
        return Result<void>::err(listed.error());
    }
    for (const DirEntry& e : listed.value()) {
        const std::string child = joinPath(dir, e.name);
        if (e.isDir) {
            if (auto r = removeDirRecursive(fs, child, depth + 1); !r.isOk()) return r;
        } else {
            if (auto r = fs.removeFile(child); !r.isOk()) return r;
        }
    }
    return fs.removeFile(dir);
}

}  // namespace

Result<void> uninstallHomebrewApp(FileSystem& fs, const HomebrewApp& app) {
    const std::string root = normalizeRoot(app.device);
    if (root.empty() || !isSafeDirName(app.dirName) || isSelfFolder(app.dirName)) {
        return Result<void>::err(Error{ErrorCode::InvalidData, "invalid app path"});
    }
    const std::string appDir = joinPath(joinPath(root, "apps"), app.dirName);
    auto check = fs.list(appDir);
    if (!check.isOk()) return Result<void>::err(check.error());
    return removeDirRecursive(fs, appDir, 0);
}

}  // namespace nl

#include "core/remote_proto.hpp"

#include "core/launch_args.hpp"

#include <array>
#include <charconv>

namespace nl {

namespace {

using R = Result<RemoteRequest>;

R bad(std::string why) { return R::err({ErrorCode::InvalidData, std::move(why)}); }

char lower(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c; }

bool equalsNoCase(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i)
        if (lower(a[i]) != lower(b[i])) return false;
    return true;
}

// Nächstes durch Leerzeichen getrenntes Wort; rest zeigt danach hinter die Leerzeichen.
std::string_view nextWord(std::string_view& rest) {
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    const std::size_t sp = rest.find(' ');
    const std::string_view w = rest.substr(0, sp);
    rest = sp == std::string_view::npos ? std::string_view{} : rest.substr(sp + 1);
    while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
    return w;
}

template <typename T>
bool parseNum(std::string_view s, T& out, int base = 10) {
    if (s.empty()) return false;
    const auto [p, ec] = std::from_chars(s.data(), s.data() + s.size(), out, base);
    return ec == std::errc{} && p == s.data() + s.size();
}

struct ButtonName {
    std::string_view name;
    u64 bit;
};

constexpr std::array<ButtonName, 19> kButtons{{
    {"up", RawButtons::DUp}, {"down", RawButtons::DDown}, {"left", RawButtons::DLeft}, {"right", RawButtons::DRight},
    {"a", RawButtons::A}, {"b", RawButtons::B}, {"minus", RawButtons::Minus}, {"plus", RawButtons::Plus},
    {"one", RawButtons::One}, {"two", RawButtons::Two}, {"home", RawButtons::HomeBtn},
    {"gc_a", RawButtons::GcA}, {"gc_b", RawButtons::GcB}, {"gc_x", RawButtons::GcX}, {"gc_y", RawButtons::GcY},
    {"gc_l", RawButtons::GcL}, {"gc_r", RawButtons::GcR}, {"gc_z", RawButtons::GcZ}, {"gc_start", RawButtons::GcStart},
}};

bool startsWith(std::string_view s, std::string_view prefix) {
    return s.size() >= prefix.size() && s.substr(0, prefix.size()) == prefix;
}

bool endsWithNoCase(std::string_view s, std::string_view suffix) {
    if (s.size() < suffix.size()) return false;
    return equalsNoCase(s.substr(s.size() - suffix.size()), suffix);
}

bool isSafeExternalDevice(std::string_view dev) {
    if (equalsNoCase(dev, "sd") || equalsNoCase(dev, "usb")) return true;
    if (dev.size() == 4 && equalsNoCase(dev.substr(0, 3), "usb") && dev[3] >= '2' && dev[3] <= '9') return true;
    return false;
}

bool parseWadTargetWord(std::string_view word, WadTarget& out) {
    if (equalsNoCase(word, "emunand") || equalsNoCase(word, "emu")) {
        out = WadTarget::EmuNand;
        return true;
    }
    if (equalsNoCase(word, "sysnand") || equalsNoCase(word, "nand") || equalsNoCase(word, "sys")) {
        out = WadTarget::SysNand;
        return true;
    }
    return false;
}

// Datei direkt oder tiefer unter dir/ (mit Dateinamen), ohne Pfadtricks.
bool fileUnder(std::string_view path, std::string_view dir) {
    if (dir.empty() || !startsWith(path, dir)) return false;
    std::string_view rest = path.substr(dir.size());
    if (rest.empty() || rest.front() != '/') return false;
    rest.remove_prefix(1);
    if (rest.empty() || rest.back() == '/') return false;
    while (!rest.empty()) {
        const std::size_t slash = rest.find('/');
        const std::string_view part = rest.substr(0, slash);
        if (part.empty() || part == "." || part == "..") return false;
        rest = slash == std::string_view::npos ? std::string_view{} : rest.substr(slash + 1);
    }
    return true;
}

}  // namespace

std::optional<u64> parseRemoteButtons(std::string_view names) {
    if (names.empty()) return std::nullopt;
    u64 bits = 0;
    while (true) {
        const std::size_t comma = names.find(',');
        const std::string_view name = names.substr(0, comma);
        bool known = false;
        for (const ButtonName& b : kButtons) {
            if (equalsNoCase(name, b.name)) {
                bits |= b.bit;
                known = true;
                break;
            }
        }
        if (!known) return std::nullopt;
        if (comma == std::string_view::npos) break;
        names.remove_prefix(comma + 1);
    }
    return bits;
}

R parseRemoteLine(std::string_view line) {
    while (!line.empty() && (line.back() == '\r' || line.back() == '\n' || line.back() == ' ')) line.remove_suffix(1);
    if (line.size() > kRemoteMaxLine) return bad("Zeile zu lang");
    std::string_view rest = line;
    const std::string_view verb = nextWord(rest);
    RemoteRequest q;
    struct Simple {
        std::string_view name;
        RemoteCmd cmd;
    };
    constexpr Simple kSimple[] = {{"HELLO", RemoteCmd::Hello},       {"LOG", RemoteCmd::Log},
                                  {"SHOT", RemoteCmd::Shot},         {"STATE", RemoteCmd::State},
                                  {"GAMES", RemoteCmd::Games},       {"RESTART", RemoteCmd::Restart},
                                  {"EXIT", RemoteCmd::Exit},         {"WAD_FILES", RemoteCmd::WadFiles},
                                  {"WAD_STATUS", RemoteCmd::WadStatus}};
    for (const Simple& s : kSimple) {
        if (equalsNoCase(verb, s.name)) {
            q.cmd = s.cmd;
            return R::ok(std::move(q));
        }
    }
    if (equalsNoCase(verb, "KEY")) {
        q.cmd = RemoteCmd::Key;
        const auto buttons = parseRemoteButtons(nextWord(rest));
        if (!buttons) return bad("unbekannte Taste");
        q.buttons = *buttons;
        q.frames = kRemoteDefaultKeyFrames;
        if (const std::string_view f = nextWord(rest); !f.empty()) {
            if (!parseNum(f, q.frames) || q.frames == 0 || q.frames > kRemoteMaxKeyFrames) return bad("Frames 1-600");
        }
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "LAUNCH")) {
        if (rest.empty()) return bad("Spielschlüssel fehlt");
        q.cmd = RemoteCmd::Launch;
        q.text = std::string(rest);
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "PUT")) {
        q.cmd = RemoteCmd::Put;
        if (!parseNum(nextWord(rest), q.size) || q.size == 0 || q.size > kRemoteMaxPut) return bad("Größe 1-16 MiB");
        if (!parseNum(nextWord(rest), q.crc, 16)) return bad("CRC32 (hex) fehlt");
        if (rest.empty()) return bad("Pfad fehlt");
        q.text = std::string(rest);
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "WAD_PUT")) {
        q.cmd = RemoteCmd::WadPut;
        if (!parseNum(nextWord(rest), q.size) || q.size == 0 || q.size > kRemoteMaxWadPut)
            return bad("WAD size must be 1..64 MiB");
        if (!parseNum(nextWord(rest), q.crc, 16)) return bad("CRC32 (hex) missing");
        if (rest.empty()) return bad("path missing");
        q.text = std::string(rest);
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "WAD_INSPECT")) {
        if (rest.empty()) return bad("path missing");
        q.cmd = RemoteCmd::WadInspect;
        q.text = std::string(rest);
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "WAD_TITLES")) {
        q.cmd = RemoteCmd::WadTitles;
        if (!parseWadTargetWord(nextWord(rest), q.wadTarget)) return bad("target must be emunand or sysnand");
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "WAD_INSTALL")) {
        q.cmd = RemoteCmd::WadInstall;
        if (!parseWadTargetWord(nextWord(rest), q.wadTarget)) return bad("target must be emunand or sysnand");
        std::string_view probe = rest;
        const std::string_view maybeFlag = nextWord(probe);
        if (equalsNoCase(maybeFlag, "FORCE_CIOS") || equalsNoCase(maybeFlag, "--force-cios")) {
            q.forceCios = true;
            rest = probe;
        }
        if (rest.empty()) return bad("path missing");
        q.text = std::string(rest);
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "WAD_UNINSTALL")) {
        q.cmd = RemoteCmd::WadUninstall;
        if (!parseWadTargetWord(nextWord(rest), q.wadTarget)) return bad("target must be emunand or sysnand");
        const std::string_view tid = nextWord(rest);
        if (tid.size() != 16) return bad("title ID must be 16 hex chars");
        for (char c : tid) {
            const bool hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            if (!hex) return bad("title ID must be 16 hex chars");
        }
        q.text = std::string(tid);
        if (const std::string_view flag = nextWord(rest); !flag.empty()) {
            if (equalsNoCase(flag, "FORCE_CIOS") || equalsNoCase(flag, "--force-cios")) q.forceCios = true;
            else return bad("unknown option");
        }
        return R::ok(std::move(q));
    }
    if (equalsNoCase(verb, "NAND_BACKUP")) {
        q.cmd = RemoteCmd::NandBackup;
        q.text = std::string(rest);  // optional destination folder; empty = auto timestamped folder on SD
        return R::ok(std::move(q));
    }
    return bad("unbekannter Befehl");
}

bool remotePutAllowed(std::string_view path, std::string_view dataRoot) {
    if (path.find('\\') != std::string_view::npos) return false;
    const std::size_t colon = path.find(":/");
    if (colon == std::string_view::npos || colon == 0) return false;
    const std::string appDir = std::string(path.substr(0, colon)) + ":/apps/newlauncher";
    return fileUnder(path, appDir) || fileUnder(path, dataRoot);
}

bool remoteWadPutAllowed(std::string_view path, std::string_view dataRoot) {
    if (path.find('\\') != std::string_view::npos) return false;
    for (char c : path) {
        if (static_cast<unsigned char>(c) < 0x20u || c == 0x7F) return false;
    }
    if (!endsWithNoCase(path, ".wad")) return false;
    const std::size_t colon = path.find(":/");
    if (colon == std::string_view::npos || colon == 0) return false;
    const std::string_view dev = path.substr(0, colon);
    if (!isSafeExternalDevice(dev)) return false;
    const std::string wadDir = std::string(dev) + ":/wad";
    const std::string dataWadDir = dataRoot.empty() ? std::string() : (std::string(dataRoot) + "/wad");
    return fileUnder(path, wadDir) || (!dataWadDir.empty() && fileUnder(path, dataWadDir));
}

std::string remoteReplyHeader(bool ok, std::size_t length, std::string_view info) {
    std::string out = ok ? "OK " : "ERR ";
    out += std::to_string(length);
    if (!info.empty()) {
        out += ' ';
        for (char c : info) out += (c == '\n' || c == '\r') ? ' ' : c;
    }
    out += '\n';
    return out;
}

bool hasRemoteFlag(int argc, const char* const* argv) {
    return hasArgFlag(argc, argv, "--remote");
}

}  // namespace nl

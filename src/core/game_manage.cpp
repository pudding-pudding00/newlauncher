#include "core/game_manage.hpp"

#include "core/index_file.hpp"

namespace nl {

namespace {
bool endsWithNoCase(std::string_view s, std::string_view suffix) {
    if (s.size() < suffix.size()) return false;
    for (std::size_t i = 0; i < suffix.size(); ++i) {
        char c = s[s.size() - suffix.size() + i];
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        if (c != suffix[i]) return false;
    }
    return true;
}

bool fileExists(FileSystem& fs, std::string_view path) {
    u8 probe[1];
    return fs.read(path, 0, probe).isOk();
}
}  // namespace

int pickRandomIndex(int count, int avoid, u64 seed) {
    if (count <= 0) return -1;
    if (count == 1) return 0;
    // SplitMix64 step for uniform distribution even with sequential/timestamp seeds.
    u64 z = seed + 0x9E3779B97F4A7C15ull;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    z = z ^ (z >> 31);
    if (avoid >= 0 && avoid < count) {
        int idx = static_cast<int>(z % static_cast<u64>(count - 1));
        if (idx >= avoid) ++idx;
        return idx;
    }
    return static_cast<int>(z % static_cast<u64>(count));
}

bool canDeleteGame(const Game& g) {
    if ((g.flags & kFlagDisc) != 0) return false;
    if (g.console == Console::Channel) return false;
    if (g.device == kNoDevice) return false;
    if (g.path == nullptr || g.path[0] == '\0') return false;
    const std::string_view path(g.path);
    if (path.rfind("wbfs:", 0) == 0 || path.rfind("slot:", 0) == 0) return false;
    if (path.find("..") != std::string_view::npos) return false;
    return true;
}

std::vector<std::string> collectGameDeletePaths(FileSystem& fs, std::string_view deviceRoot, const Game& g) {
    std::vector<std::string> out;
    if (!canDeleteGame(g) || deviceRoot.empty()) return out;
    std::string root(deviceRoot);
    if (root.back() == '/') root.pop_back();
    if (root.back() != ':') root += ':';
    const std::string mainPath = joinPath(root, g.path);
    out.push_back(mainPath);

    if (endsWithNoCase(mainPath, ".wbfs")) {
        const std::string stem = mainPath.substr(0, mainPath.size() - 1);
        for (char d = '1'; d <= '9'; ++d) {
            std::string part = stem + d;
            if (!fileExists(fs, part)) break;
            out.push_back(std::move(part));
        }
    } else if (g.console == Console::Gc && (g.flags & kFlagSecondDisc) != 0) {
        const std::size_t slash = mainPath.rfind('/');
        if (slash != std::string::npos) {
            std::string disc2 = mainPath.substr(0, slash + 1) + "disc2.iso";
            if (fileExists(fs, disc2)) out.push_back(std::move(disc2));
        }
    }
    return out;
}

Result<int> deleteGameFiles(FileSystem& fs, std::string_view deviceRoot, const Game& g) {
    if (!canDeleteGame(g)) return Result<int>::err(Error{ErrorCode::Unsupported, "cannot delete game"});
    const std::vector<std::string> paths = collectGameDeletePaths(fs, deviceRoot, g);
    int removed = 0;
    for (const std::string& p : paths) {
        auto r = fs.removeFile(p);
        if (!r.isOk()) return Result<int>::err(r.error());
        ++removed;
    }
    return Result<int>::ok(removed);
}

}  // namespace nl

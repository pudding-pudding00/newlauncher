#include "core/hidden_games.hpp"

#include "core/ini.hpp"

namespace nl {

namespace {
bool validKey(std::string_view key) {
    return !key.empty() && key.find_first_of("\r\n") == std::string_view::npos && trim(key) == key &&
           key.front() != ';' && key.front() != '#' && key.front() != '[';
}
}  // namespace

HiddenGames HiddenGames::fromText(std::string_view text) {
    HiddenGames out;
    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t nl = text.find('\n', pos);
        const std::size_t end = nl == std::string_view::npos ? text.size() : nl;
        std::string_view line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        const std::string_view key = trim(line);
        if (validKey(key)) out.keys_.emplace(key);
        if (nl == std::string_view::npos) break;
        pos = nl + 1;
    }
    return out;
}

std::string HiddenGames::toText() const {
    std::string out = "; hidden games\n";
    for (const std::string& k : keys_) {
        out += k;
        out += '\n';
    }
    return out;
}

bool HiddenGames::isHidden(std::string_view key) const {
    return !key.empty() && keys_.find(key) != keys_.end();
}

bool HiddenGames::setHidden(std::string_view key, bool hidden) {
    if (!validKey(key)) return false;
    if (hidden) {
        keys_.emplace(key);
    } else {
        auto it = keys_.find(key);
        if (it != keys_.end()) keys_.erase(it);
    }
    return true;
}

bool HiddenGames::toggle(std::string_view key) {
    const bool next = !isHidden(key);
    setHidden(key, next);
    return isHidden(key);
}

}  // namespace nl

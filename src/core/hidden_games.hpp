#pragma once
// Hidden games list (<data>/hidden.ini): one game key per line, comments starting with ';' or '#' ignored.

#include <set>
#include <string>
#include <string_view>

namespace nl {

class HiddenGames {
public:
    static HiddenGames fromText(std::string_view text);
    std::string toText() const;

    bool isHidden(std::string_view key) const;
    bool setHidden(std::string_view key, bool hidden);
    bool toggle(std::string_view key);  // returns new hidden state
    std::size_t size() const { return keys_.size(); }
    bool empty() const { return keys_.empty(); }

private:
    std::set<std::string, std::less<>> keys_;
};

}  // namespace nl

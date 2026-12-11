#pragma once
// Game management helpers: deterministic random picker and safe deletion of file-based games.

#include <string>
#include <string_view>
#include <vector>

#include "core/fs.hpp"
#include "core/game.hpp"
#include "core/result.hpp"
#include "core/types.hpp"

namespace nl {

// Picks a pseudo-random index in [0, count) from seed, avoiding `avoid` when count > 1.
// Returns -1 when count <= 0.
int pickRandomIndex(int count, int avoid, u64 seed);

// True if the game is backed by removable file(s) on SD/USB (never optical discs, channels, or WBFS partitions).
bool canDeleteGame(const Game& g);

// Returns full paths of files to delete for `g` rooted at `deviceRoot` (e.g. "usb:" or "sd:").
// Includes split WBFS siblings (.wbf1..wbf9) and GC disc2.iso if present.
std::vector<std::string> collectGameDeletePaths(FileSystem& fs, std::string_view deviceRoot, const Game& g);

// Deletes all files returned by collectGameDeletePaths; returns number of removed files or error.
Result<int> deleteGameFiles(FileSystem& fs, std::string_view deviceRoot, const Game& g);

}  // namespace nl

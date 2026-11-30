#pragma once
// Chainloader (Spec 9, M3): legt Ziel-DOL, argv-Block und App-Booter in den reservierten MEM2-Bereich
// (launch_layout.hpp), meldet den Launcher ab und springt in den Booter.

#include <span>

#include "core/fs.hpp"
#include "core/launch_plan.hpp"
#include "core/result.hpp"

namespace nl::launch {

// Liest plan.dolPath vollständig nach kDolBufferAddr; InvalidData, wenn weniger als plan.dolSize kam.
Result<void> loadDolToBuffer(FileSystem& fs, const LaunchPlan& plan);

// A DOL that is already in memory (wiiload) into kDolBufferAddr for chainload(). Same limit as loadDolToBuffer
// (kMaxDolBytes), so a DOL that passed checkDolImage(dol, kMaxDolBytes) before the teardown always fits.
Result<void> loadDolImageToBuffer(std::span<const u8> dol);

// Vorher: loadDolToBuffer erfolgreich, Laufwerke ausgehängt, Video schwarz. Kehrt nie zurück.
[[noreturn]] void chainload(const LaunchPlan& plan);

}  // namespace nl::launch

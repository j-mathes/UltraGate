// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <cstdint>
#include <vector>

#include "Randomizer.h"

namespace ug
{
/** Mutate (PLAN_generators.md section 4): new sounds made from the sounds that are already in the library, the way Massive XL's Mutator borrows from the
    presets around it. The Randomizer invents values; Mutate takes whole modules (and patterns) from other presets, so what it makes is made of settings
    that someone chose. Like the Randomizer it has no UI and no JUCE objects, uses the same modules and locks, and every random number is a hash of the seed,
    so a result can be made again (see randomUnit).

    The options are the Randomizer's: `modules` (a module that is not included is locked and stays exactly as it is), `amount` (DIVERGENCE: how likely a module
    is to be replaced, and how much of a pattern changes), `patterns` / `selectedPatternOnly` and `seed`. The styles only decide which presets are sources, which is
    the caller's job: the engine is given the list. */

enum class MutateMethod
{
    swap,        // MODULE SWAP: every module that is replaced comes from a preset of its own (a different one for each module)
    crossover    // CROSSOVER: one partner preset; every module that is replaced comes from it
};

/** Where the sources come from. The engine does not use it; the processor builds the list of sources from it. */
enum class MutateScope { bank, library };

struct MutateSettings
{
    MutateMethod method = MutateMethod::swap;
    MutateScope scope = MutateScope::library;
    int partner = -1;      // CROSSOVER: the index of the partner in the list of sources; -1 (or a source that is the same sound) lets the seed choose
};

/** What a call did, for the status line and the tests. */
struct MutateReport
{
    uint32_t modules = 0;  // the modules whose values changed (a bit for each, see moduleBit); the pattern module when any cell changed
    int partner = -1;      // the source CROSSOVER took the modules from (-1 for MODULE SWAP, or when nothing was taken)
    int usable = 0;        // how many sources were a different sound from the current one
};

/** The parameters a module owns, which MODULE SWAP and CROSSOVER copy together: the types and switches come with the values. The pattern module owns none
    (its cells are changed by the pattern mutation). The same table is what the tests check "locked" against. */
const std::vector<int>& moduleParameters (int module);

/** Mutates the sound. `sources` are the other presets' values (already in the new format). Returns `current` unchanged when there is nothing to take
    (no source that is a different sound, DIVERGENCE 0 or no module included). `options.seed` must not be 0. */
RandomizerValues mutate (const RandomizerValues& current, const RandomizerContext& context, const std::vector<RandomizerValues>& sources,
                         const RandomizerOptions& options, const MutateSettings& settings, MutateReport* report = nullptr);

/** The name of the undo step: "Mutate", "Mutate pattern", "Mutate sound" (no pattern) or "Mutate effects" (only effect modules). */
const char* mutateUndoName (const RandomizerOptions& options) noexcept;
} // namespace ug

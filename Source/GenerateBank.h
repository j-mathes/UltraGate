// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <vector>

#include <juce_core/juce_core.h>

#include "PresetLibrary.h"
#include "Mutator.h"
#include "Randomizer.h"

namespace ug
{
/** GENERATE BANK (PLAN_generators.md 3.5): N variations of the current sound, made by the Randomizer or (0.40.0) by Mutate, written as presets into a bank. */
struct GenerateRequest
{
    juce::String prefix;            // the name prefix: "Rubber" gives Rubber-01, Rubber-02, ...
    int count = 8;                  // 1 to kMaxGenerate
    juce::String bank;              // the new bank's name (made, with a numbered name if it is taken), or the existing bank to add to
    bool newBank = true;
    uint64_t startSeed = 0;         // the first preset's seed (the next ones follow: seed + 1, ...); 0: a new one is made
    RandomizerOptions options;      // the modules, amount, styles, ... (its own seed is not used)
    bool mutate = false;            // make the presets with Mutate (from the other presets of the library) instead of the Randomizer
    MutateSettings mutateSettings;  // the method and the scope; the partner is chosen by each preset's seed
};

/** What the batch starts from. */
struct GenerateSource
{
    RandomizerValues values {};     // the sound as it is now
    RandomizerContext context;      // the time signature and the selected pattern
    juce::String presetName;        // the loaded preset's name, if any (for the description)
    PresetMeta meta;                // its category and tags, if any
    juce::String author;            // the default author (SETTINGS)
    PresetRef loaded;               // the loaded preset (never a Mutate source), invalid if none
    MacroLayer macroLayer;          // the macro names and assignments of the sound: every preset of the batch keeps them (the macro values are in `values`)
    juce::String scopeBank;         // the bank Mutate's bank scope means: the loaded preset's, or the host program bank
};

/** The presets Mutate may take from. */
struct MutateSources
{
    std::vector<RandomizerValues> values;
    std::vector<PresetRef> refs;
};

/** The presets of the library (or of `bankScope`) of the chosen categories (`styles`, a bit for each; none: all), except the loaded one. */
MutateSources collectMutateSources (const PresetRef& loaded, const juce::String& bankScope, MutateScope scope, uint32_t styles);

/** LEARN FROM MY LIBRARY: the profiles learned from the user's own presets, a category at a time (see `learnProfiles`). Reads the whole library. */
LearnedProfiles learnProfilesFromLibrary();

/** "Learned from: Drums 21, Bass 10. Other categories have fewer than 8 presets and keep the built-in ranges." for the panel. */
juce::String describeLearned (const LearnedProfiles& learned);

struct GenerateResult
{
    bool ok = false;
    juce::String error;             // what is wrong, for the user
    juce::String bank;              // the bank the presets went into
    int written = 0;
    uint64_t startSeed = 0;         // the seed of the first preset
    juce::String firstName, lastName;
};

namespace generate
{
constexpr int kMaxCount = 128;      // the host sees 128 programs

/** How many digits the numbers of a series have: two, or three from 100. */
int numberWidth (int highestNumber) noexcept;
/** The prefix as a name part: cleaned like a preset name and shortened so that "<prefix>-<number>" fits in 48 characters. Empty if nothing is left. */
juce::String cleanPrefix (const juce::String& prefix, int width);
/** "Rubber-07": the prefix, a dash and the number with `width` digits. */
juce::String presetName (const juce::String& cleanedPrefix, int number, int width);
/** The highest number among names of the form "<prefix>-<digits>" (case does not matter); 0 if there is none. */
int highestNumber (const juce::String& cleanedPrefix, const juce::StringArray& names);
/** A bank name that is free: `name`, or "name (2)", "name (3)", ... */
juce::String freeBankName (const juce::String& name);
/** One line about what a batch will do (the modules, amount, reach and styles), for the form. With `mutate` it describes a Mutate batch. */
juce::String describeOptions (const RandomizerOptions& options, const MutateSettings* mutate = nullptr);
}

/** Makes the presets. Never overwrites a preset (a name that is taken is skipped), and does not change the source. */
GenerateResult generateBank (const GenerateRequest& request, const GenerateSource& source);
} // namespace ug

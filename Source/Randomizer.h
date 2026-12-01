// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "ParameterSpec.h"

namespace ug
{
/** The Randomizer: new values for chosen parts of a sound (PLAN_generators.md). It keeps the module types and changes their values, inside the
    bands of a profile (a style), with a seed so that a result can be made again. No UI and no JUCE objects: it works on the 374 normalised
    values, so it is the same in the plug-in, in a batch and in the tests.

    Every random number is a hash of (seed, module, what it is for), not a draw from a running generator, so a result for one module does not
    depend on which other modules are included, and the same seed gives the same result on every machine. */

using RandomizerValues = std::array<float, kNumParams>;

// --- the modules ----------------------------------------------------------------------------------------------------------------------
enum RandomModule : int
{
    rmGate = 0,       // attack, decay, shuffle
    rmPattern,        // the steps and ties of the chosen patterns, inside their length
    rmPatternMode,    // Selected / 1>2 / 3>4 / 1>4 (and "disable auto switching" to match)
    rmRouting,        // Normal / Passthru
    rmTiming,         // the step size and the feel
    rmLevels,         // the gate gain and the two channel gains
    rmFirstChannel    // then five modules for channel 1 and five for channel 2
};

enum RandomChannelModule : int { rcDelay = 0, rcFilter, rcMod, rcEq, rcChannel, rcCount };

constexpr int randomModule (int channel, int part) noexcept   { return rmFirstChannel + channel * rcCount + part; }
constexpr int kNumRandomModules = rmFirstChannel + 2 * rcCount;
constexpr uint32_t moduleBit (int module) noexcept             { return 1u << module; }

constexpr uint32_t kAllRandomModules = (1u << kNumRandomModules) - 1u;
/** What is randomized unless the user says otherwise: everything except the routing, the timing and the levels. */
constexpr uint32_t kDefaultRandomModules = kAllRandomModules & ~(moduleBit (rmRouting) | moduleBit (rmTiming) | moduleBit (rmLevels));

// --- styles (the preset categories, in the order of PresetLibrary::categories()) ----------------------------------------------------------
enum class Style : int
{
    gates = 0, delay, filter, modulation, chains, drums, bass, synths, guitars, keys, vocals, fx, random, other,
    classic   // no category chosen
};
constexpr int kNumStyles = 14;   // the categories; `classic` is not one of them

enum class Reach { typical, wide };
enum class Combine { mix, pickOne, widen };

struct RandomizerOptions
{
    uint32_t modules = kDefaultRandomModules;   // the modules that are randomized (the others are locked)
    bool changeTypes = false;                   // also the filter and mod type, the delay sync mode and multiplier, the LFO sync mode and the effect on / off switches
    float amount = 1.0f;                        // 0: nothing changes, 1: fresh values; a choice changes with this probability
    Reach reach = Reach::typical;
    uint32_t styles = 0;                        // bit n = Style n; none = classic
    Combine combine = Combine::mix;             // how several styles are combined
    uint32_t patterns = 0;                      // bit n = pattern n + 1: which patterns are randomized, unless selectedPatternOnly
    bool selectedPatternOnly = true;
    float density = -1.0f;                      // the chance that a step is on, 0 to 1; -1 = from the profile
    float accent = 0.5f;                        // 0 to 1: how much steps on a beat of the time signature are likelier than the others
    float ties = -1.0f;                         // the chance that a step is tied, 0 to 1; -1 = from the profile
    bool euclidean = false;                     // spread the steps evenly (with a random rotation) instead of by chance
    bool learn = false;                         // LEARN FROM MY LIBRARY: a chosen style uses the profile learned from the user's own presets of that category (when it has enough)
    uint64_t seed = 0;                          // 0 is not a seed: the caller makes one

    bool operator== (const RandomizerOptions& o) const noexcept
    {
        return modules == o.modules && changeTypes == o.changeTypes && amount == o.amount && reach == o.reach && styles == o.styles
            && combine == o.combine && patterns == o.patterns && selectedPatternOnly == o.selectedPatternOnly && density == o.density
            && accent == o.accent && ties == o.ties && euclidean == o.euclidean && learn == o.learn && seed == o.seed;
    }
    bool operator!= (const RandomizerOptions& o) const noexcept { return ! (*this == o); }
};

struct LearnedProfiles;

/** What the Randomizer needs to know about the moment. */
struct RandomizerContext
{
    double barQuarters = 4.0;     // the bar of the time signature, in quarter notes
    int denominator = 4;          // the beat is 4 / denominator quarter notes
    int selectedPattern = 1;      // 1 to 4
    const LearnedProfiles* learned = nullptr;   // the profiles learned from the library (used when `options.learn` is on); the caller keeps them alive
};

// --- profiles -----------------------------------------------------------------------------------------------------------------------------
struct Band
{
    float lo = 0.0f, hi = 1.0f;
    float skew = 1.0f;   // a value is lo + (hi - lo) * u^skew: above 1 favours the low end
};

enum BandSlot : int
{
    bsAttack = 0, bsDecay, bsShuffle, bsDelayTime, bsFeedback, bsDelayLevel, bsCutoff, bsReso, bsFilterLfo,
    bsModRate, bsModDepth, bsModWidth, bsBass, bsMid, bsTreble, bsDrive, bsPan, bsLfoPan, bsLfoRate,
    bsDensity, bsTieChance, kNumBandSlots
};

enum ChanceSlot : int
{
    csShuffle = 0, csDelaySynced, csLfoSynced, csOnDelay, csOnFilter, csOnMod, csOnEq, csChain, kNumChanceSlots
};

struct Profile
{
    std::array<Band, kNumBandSlots> band {};
    std::array<float, kNumChanceSlots> chance {};
};

/** The built-in profile of a style. Classic (and Other) is the typical range of the reference programs. */
Profile profileFor (Style style);

/** LEARN FROM MY LIBRARY: a profile for each category, learned from the user's own presets of it, like the reference scan made the built-in ones: every band is the
    10th to 90th percentile of what the presets hold (an effect's settings only count where that effect is on), and every chance is how often the presets do it.
    A category with fewer than `kMinPresets` presets keeps the built-in profile (`has` says which are learned). */
struct LearnedProfiles
{
    static constexpr int kMinPresets = 8;       // presets of a category needed to learn from them
    std::array<Profile, kNumStyles> profile {};
    std::array<int, kNumStyles> presets {};     // how many presets each category had

    bool has (Style style) const noexcept
    {
        const int i = static_cast<int> (style);
        return i >= 0 && i < kNumStyles && presets[static_cast<size_t> (i)] >= kMinPresets;
    }
};

/** The profile that these presets (all of one category) make, where `base` is kept for what they do not show enough of (fewer than 4 samples). */
Profile learnProfile (const std::vector<RandomizerValues>& presets, const Profile& base);

/** Learns every category that has enough presets; `byStyle` holds the presets of each category. */
LearnedProfiles learnProfiles (const std::array<std::vector<RandomizerValues>, kNumStyles>& byStyle);

/** The profile of these options: one style as it is, or several combined, widened for a wide reach, and with the safety caps applied. A style uses its learned
    profile when `options.learn` is on and `learned` has one for it. */
Profile resolveProfile (const RandomizerOptions& options, const LearnedProfiles* learned = nullptr);

/** The style a result with these options follows: none chosen is Classic; one is that one; with PICK ONE the one the seed picks; otherwise
    (MIX, WIDEN) the first of the chosen styles. It is what a generated preset's category comes from. */
Style primaryStyle (const RandomizerOptions& options);

/** Safety limits that hold whatever the profile and the reach: the delay feedback, the filter resonance and the drive; the range of a level. */
constexpr float kMaxFeedback = 0.7f, kMaxResonance = 0.8f, kMaxDrive = 0.2f, kMinLevel = 0.4f, kMaxLevel = 0.8f;

// --- the Randomizer ------------------------------------------------------------------------------------------------------------------------
/** New values for the included modules; everything else is returned as it is. `options.seed` must not be 0. */
RandomizerValues randomize (const RandomizerValues& current, const RandomizerContext& context, const RandomizerOptions& options);

/** The name of the undo step: "Randomize", "Randomize pattern", "Randomize sound" (no pattern) or "Randomize effects" (only effect modules). */
const char* randomizeUndoName (const RandomizerOptions& options) noexcept;

/** A stateless random number in [0, 1) from a seed and a key (the same everywhere). */
double randomUnit (uint64_t seed, uint64_t key) noexcept;
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "Randomizer.h"

#include <algorithm>
#include <cmath>

#include "PatternLayout.h"

namespace ug
{
namespace
{
    uint64_t mix64 (uint64_t x) noexcept
    {
        x += 0x9E3779B97F4A7C15ull;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        return x ^ (x >> 31);
    }

    float clamp01 (float v) noexcept { return std::min (1.0f, std::max (0.0f, v)); }

    float draw (const Band& band, double u) noexcept
    {
        return clamp01 (band.lo + (band.hi - band.lo) * static_cast<float> (std::pow (u, static_cast<double> (band.skew))));
    }

    Band B (float lo, float hi, float skew = 1.0f) noexcept { return { lo, hi, skew }; }

    // --- the profiles ---------------------------------------------------------------------------------------------------------------
    // Classic is the typical range (10th to 90th percentile, rounded) of the reference programs; the styles start from it
    // and change what each category is for (PLAN_generators.md 3.1a).
    Profile classicProfile()
    {
        Profile p;
        p.band[bsAttack]     = B (0.0f, 0.10f, 2.5f);
        p.band[bsDecay]      = B (0.20f, 0.45f);
        p.band[bsShuffle]    = B (0.02f, 0.22f);
        p.band[bsDelayTime]  = B (0.05f, 0.60f);
        p.band[bsFeedback]   = B (0.20f, 0.60f);
        p.band[bsDelayLevel] = B (0.15f, 0.50f);
        p.band[bsCutoff]     = B (0.15f, 0.70f);
        p.band[bsReso]       = B (0.0f, 0.75f);
        p.band[bsFilterLfo]  = B (0.0f, 0.30f);
        p.band[bsModRate]    = B (0.10f, 0.60f);
        p.band[bsModDepth]   = B (0.15f, 0.70f);
        p.band[bsModWidth]   = B (0.40f, 0.90f);
        p.band[bsBass]       = B (0.0f, 0.50f);
        p.band[bsMid]        = B (0.30f, 0.50f);
        p.band[bsTreble]     = B (0.50f, 0.60f);
        p.band[bsDrive]      = B (0.0f, 0.10f, 2.0f);
        p.band[bsPan]        = B (0.20f, 0.80f);
        p.band[bsLfoPan]     = B (0.0f, 0.25f, 1.5f);
        p.band[bsLfoRate]    = B (0.10f, 0.60f);
        p.band[bsDensity]    = B (0.40f, 0.60f);
        p.band[bsTieChance]  = B (0.0f, 0.15f);

        p.chance[csShuffle]     = 0.75f;
        p.chance[csDelaySynced] = 0.95f;
        p.chance[csLfoSynced]   = 0.85f;
        p.chance[csOnDelay]     = 0.98f;
        p.chance[csOnFilter]    = 0.80f;
        p.chance[csOnMod]       = 0.85f;
        p.chance[csOnEq]        = 0.55f;
        p.chance[csChain]       = 0.70f;
        return p;
    }

    void effectsOn (Profile& p, float delay, float filter, float mod, float eq) noexcept
    {
        p.chance[csOnDelay] = delay;
        p.chance[csOnFilter] = filter;
        p.chance[csOnMod] = mod;
        p.chance[csOnEq] = eq;
    }

    float maxOf (float a, float b) noexcept { return a > b ? a : b; }
    float minOf (float a, float b) noexcept { return a < b ? a : b; }
}

Profile profileFor (Style style)
{
    auto p = classicProfile();

    switch (style)
    {
        case Style::gates:
            p.band[bsDecay] = B (0.12f, 0.35f);
            p.band[bsDensity] = B (0.45f, 0.65f);
            p.band[bsTieChance] = B (0.0f, 0.05f);
            p.chance[csShuffle] = 0.5f;
            p.chance[csChain] = 0.5f;
            effectsOn (p, 0.6f, 0.4f, 0.3f, 0.3f);
            break;

        case Style::delay:
            p.band[bsFeedback] = B (0.30f, 0.70f);
            p.band[bsDelayLevel] = B (0.30f, 0.60f);
            p.chance[csDelaySynced] = 1.0f;
            effectsOn (p, 1.0f, 0.5f, 0.5f, 0.4f);
            break;

        case Style::filter:
            p.band[bsCutoff] = B (0.10f, 0.85f);
            p.band[bsReso] = B (0.20f, 0.80f);
            p.band[bsFilterLfo] = B (0.10f, 0.50f);
            effectsOn (p, 0.7f, 1.0f, 0.5f, 0.4f);
            break;

        case Style::modulation:
            p.band[bsModRate] = B (0.10f, 0.70f);
            p.band[bsModDepth] = B (0.30f, 0.80f);
            p.band[bsModWidth] = B (0.50f, 1.0f);
            effectsOn (p, 0.7f, 0.6f, 1.0f, 0.4f);
            break;

        case Style::chains:
            p.chance[csChain] = 1.0f;
            p.band[bsDensity] = B (0.40f, 0.60f);
            break;

        case Style::drums:
            p.band[bsDensity] = B (0.25f, 0.62f);
            p.band[bsTieChance] = B (0.0f, 0.03f);
            p.band[bsDecay] = B (0.15f, 0.35f);
            p.chance[csShuffle] = 0.8f;
            p.chance[csChain] = 0.77f;
            effectsOn (p, 0.96f, 0.79f, 0.85f, 0.6f);
            break;

        case Style::bass:
            p.band[bsDensity] = B (0.30f, 0.55f);
            p.band[bsTieChance] = B (0.0f, 0.0f);
            p.band[bsDecay] = B (0.20f, 0.30f);
            p.band[bsCutoff] = B (0.12f, 0.50f);
            p.band[bsShuffle] = B (0.0f, 0.05f);
            p.band[bsPan] = B (0.40f, 0.60f);
            p.band[bsLfoPan] = B (0.0f, 0.10f, 1.5f);
            p.chance[csShuffle] = 0.3f;
            p.chance[csChain] = 0.5f;
            effectsOn (p, 1.0f, 1.0f, 0.35f, 0.3f);
            break;

        case Style::synths:
            p.band[bsDensity] = B (0.45f, 0.70f);
            p.band[bsTieChance] = B (0.0f, 0.25f);
            p.band[bsDecay] = B (0.20f, 0.46f);
            p.chance[csChain] = 0.75f;
            effectsOn (p, 1.0f, 0.77f, 0.82f, 0.5f);
            break;

        case Style::guitars:
            p.band[bsDensity] = B (0.40f, 0.65f);
            p.band[bsTieChance] = B (0.0f, 0.15f);
            p.band[bsModDepth] = B (0.40f, 0.80f);
            p.band[bsBass] = B (0.0f, 0.70f);
            p.chance[csChain] = 0.45f;
            effectsOn (p, 0.95f, 0.8f, 0.85f, 0.45f);
            break;

        case Style::keys:
            p.band[bsDensity] = B (0.35f, 0.60f);
            p.band[bsTieChance] = B (0.05f, 0.30f);
            p.band[bsDecay] = B (0.25f, 0.50f);
            p.chance[csChain] = 0.5f;
            effectsOn (p, 0.9f, 0.7f, 0.8f, 0.5f);
            break;

        case Style::vocals:
            p.band[bsDensity] = B (0.35f, 0.60f);
            p.band[bsDecay] = B (0.20f, 0.40f);
            p.band[bsCutoff] = B (0.25f, 0.75f);
            effectsOn (p, 0.9f, 0.6f, 0.7f, 0.5f);
            break;

        case Style::fx:
            p.band[bsAttack] = B (0.0f, 0.30f, 2.0f);
            p.band[bsDecay] = B (0.15f, 0.70f);
            p.band[bsFeedback] = B (0.25f, 0.70f);
            p.band[bsReso] = B (0.10f, 0.80f);
            p.band[bsFilterLfo] = B (0.0f, 0.50f);
            p.band[bsModDepth] = B (0.20f, 0.80f);
            p.band[bsDrive] = B (0.0f, 0.20f);
            p.band[bsDensity] = B (0.30f, 0.70f);
            p.band[bsTieChance] = B (0.0f, 0.30f);
            effectsOn (p, 0.9f, 0.9f, 0.9f, 0.9f);
            break;

        case Style::random:
            p.band[bsAttack] = B (0.0f, 0.40f, 2.0f);
            p.band[bsDecay] = B (0.10f, 0.80f);
            p.band[bsShuffle] = B (0.0f, 0.40f);
            p.band[bsFeedback] = B (0.10f, 0.70f);
            p.band[bsDelayLevel] = B (0.10f, 0.60f);
            p.band[bsCutoff] = B (0.10f, 0.90f);
            p.band[bsReso] = B (0.0f, 0.80f);
            p.band[bsModDepth] = B (0.10f, 0.80f);
            p.band[bsDensity] = B (0.20f, 0.80f);
            p.band[bsTieChance] = B (0.0f, 0.30f);
            p.chance[csShuffle] = 0.5f;
            p.chance[csChain] = 0.5f;
            effectsOn (p, 0.8f, 0.7f, 0.7f, 0.6f);
            break;

        case Style::other:
        case Style::classic:
            break;
    }

    return p;
}

namespace
{
    // the 10th and 90th percentile of the samples (linear between neighbours), as a band; `base` when there are too few samples to say
    Band bandOf (std::vector<float> samples, const Band& base)
    {
        if (samples.size() < 4)
            return base;

        std::sort (samples.begin(), samples.end());
        const auto at = [&samples] (double q)
        {
            const double position = q * static_cast<double> (samples.size() - 1);
            const auto lower = static_cast<size_t> (position);
            const auto upper = std::min (samples.size() - 1, lower + 1);
            return samples[lower] + (samples[upper] - samples[lower]) * static_cast<float> (position - static_cast<double> (lower));
        };

        Band band = base;   // the shape (skew) stays
        band.lo = clamp01 (at (0.10));
        band.hi = clamp01 (at (0.90));

        if (band.hi - band.lo < 0.02f)   // presets that all hold the same value still leave a little room
        {
            band.lo = clamp01 (band.lo - 0.01f);
            band.hi = clamp01 (std::max (band.hi + 0.01f, band.lo + 0.02f));
        }

        return band;
    }

    // how often something happens, kept away from 0 and 1 so that a few presets do not make it certain; `base` when nothing was seen
    float chanceOf (int hits, int total, float base) noexcept
    {
        return total <= 0 ? base : std::min (0.98f, std::max (0.05f, static_cast<float> (hits) / static_cast<float> (total)));
    }
}

namespace
{
/** What is seen in the presets that are learned from: the values of each band's setting, and how often each thing is done. */
struct Observations
{
    std::array<std::vector<float>, kNumBandSlots> samples;
    std::array<int, kNumChanceSlots> hits {}, total {};

    void add (BandSlot slot, float value) { samples[static_cast<size_t> (slot)].push_back (value); }
    void count (ChanceSlot slot, bool yes) { ++total[static_cast<size_t> (slot)]; hits[static_cast<size_t> (slot)] += yes ? 1 : 0; }
};

/** The gate's settings, and whether the pattern chain is used. */
void observeGate (Observations& seen, const RandomizerValues& v)
{
    const auto get = [&v] (int index) { return v[static_cast<size_t> (index)]; };

    seen.add (bsAttack, get (idx::attack));
    seen.add (bsDecay, get (idx::decay));
    seen.count (csShuffle, get (idx::shuffle) > 0.01f);
    if (get (idx::shuffle) > 0.01f)
        seen.add (bsShuffle, get (idx::shuffle));

    seen.count (csChain, get (idx::patternMode) > 0.1f);
}

/** One channel: which effects are on, and the settings of the ones that are (an effect that is off says nothing about how its settings are chosen). */
void observeChannel (Observations& seen, const RandomizerValues& v, int c)
{
    const auto get = [&v] (int index) { return v[static_cast<size_t> (index)]; };
    const auto slot = [c] (int offset) { return idx::chain (c, offset); };
    const auto on = [&] (int fx) { return get (idx::fxOn (c, fx)) > 0.5f; };

    seen.count (csOnDelay, on (idx::fxDelay));
    seen.count (csOnFilter, on (idx::fxFilter));
    seen.count (csOnMod, on (idx::fxMod));
    seen.count (csOnEq, on (idx::fxEq));

    if (on (idx::fxDelay))
    {
        const bool synced = get (slot (idx::delayMode)) < 0.5f;
        seen.count (csDelaySynced, synced);
        if (! synced)
            seen.add (bsDelayTime, get (slot (idx::delayTime)));
        seen.add (bsFeedback, get (slot (idx::delayFeedback)));
        seen.add (bsDelayLevel, get (slot (idx::delayVolume)));
    }

    if (on (idx::fxFilter))
    {
        seen.add (bsCutoff, get (slot (idx::filterCutoff)));
        seen.add (bsReso, get (slot (idx::filterReso)));
        seen.add (bsFilterLfo, get (slot (idx::filterLfo)));
    }

    if (on (idx::fxMod))
    {
        seen.add (bsModRate, get (slot (idx::modRate)));
        seen.add (bsModDepth, get (slot (idx::modDepth)));
        seen.add (bsModWidth, get (slot (idx::modWidth)));
    }

    if (on (idx::fxEq))
    {
        seen.add (bsBass, get (slot (idx::eqBass)));
        seen.add (bsMid, get (slot (idx::eqMid)));
        seen.add (bsTreble, get (slot (idx::eqTreble)));
        seen.add (bsDrive, get (slot (idx::eqDrive)));
    }

    seen.add (bsPan, get (slot (idx::chanPan)));
    seen.add (bsLfoPan, get (slot (idx::chanLfoPan)));

    const bool lfoSynced = get (slot (idx::chanLfoMode)) < 0.5f;
    seen.count (csLfoSynced, lfoSynced);
    if (! lfoSynced)
        seen.add (bsLfoRate, get (slot (idx::chanLfoRate)));
}

/** The patterns, as they are in a bar of 4/4: the density of the steps, and how many of them are tied. */
void observePatterns (Observations& seen, const RandomizerValues& v)
{
    const auto get = [&v] (int index) { return v[static_cast<size_t> (index)]; };

    const bool autoLength = get (idx::lengthMode) < 0.5f;
    const double stepQuarters = stepLengthInQuarters (decodeStepSize (get (idx::stepSize)), decodeStepFeel (get (idx::stepFeel)));
    const auto layout = computePatternLayout (autoLength, decodePatternLength (get (idx::patternLength)), stepQuarters, 4.0, get (idx::barFit) > 0.5f);
    const int n = std::max (1, std::min (kMaxSteps, layout.steps));

    for (int p = 1; p <= kNumPatterns; ++p)
    {
        int on = 0, tied = 0;
        for (int i = 1; i <= n; ++i)
            if (get (idx::patternStep (p, i)) > 0.5f)
            {
                ++on;
                tied += get (idx::patternTie (p, i)) > 0.5f ? 1 : 0;
            }

        if (on == 0)   // an empty pattern is a pattern that was not made
            continue;

        seen.add (bsDensity, static_cast<float> (on) / static_cast<float> (n));
        seen.add (bsTieChance, static_cast<float> (tied) / static_cast<float> (on));
    }
}
}

Profile learnProfile (const std::vector<RandomizerValues>& presets, const Profile& base)
{
    Observations seen;

    for (const auto& v : presets)
    {
        observeGate (seen, v);

        for (int c = 0; c < 2; ++c)
            observeChannel (seen, v, c);

        observePatterns (seen, v);
    }

    Profile p = base;

    for (size_t b = 0; b < static_cast<size_t> (kNumBandSlots); ++b)
        p.band[b] = bandOf (seen.samples[b], base.band[b]);

    for (size_t c = 0; c < static_cast<size_t> (kNumChanceSlots); ++c)
        p.chance[c] = chanceOf (seen.hits[c], seen.total[c], base.chance[c]);

    return p;
}

LearnedProfiles learnProfiles (const std::array<std::vector<RandomizerValues>, kNumStyles>& byStyle)
{
    LearnedProfiles out;

    for (int s = 0; s < kNumStyles; ++s)
    {
        const auto& presets = byStyle[static_cast<size_t> (s)];
        const auto style = static_cast<Style> (s);
        out.presets[static_cast<size_t> (s)] = static_cast<int> (presets.size());
        out.profile[static_cast<size_t> (s)] = static_cast<int> (presets.size()) >= LearnedProfiles::kMinPresets ? learnProfile (presets, profileFor (style)) : profileFor (style);
    }

    return out;
}

double randomUnit (uint64_t seed, uint64_t key) noexcept
{
    return static_cast<double> (mix64 (seed ^ mix64 (key + 0x51ED270Bull)) >> 11) * (1.0 / 9007199254740992.0);
}

Style primaryStyle (const RandomizerOptions& o)
{
    int count = 0, first = -1, picked = -1;
    std::array<int, kNumStyles> chosen {};

    for (int s = 0; s < kNumStyles; ++s)
        if (((o.styles >> s) & 1u) != 0u)
        {
            if (first < 0)
                first = s;
            chosen[static_cast<size_t> (count++)] = s;
        }

    if (count == 0)
        return Style::classic;

    if (count > 1 && o.combine == Combine::pickOne)   // the same pick as resolveProfile
        picked = chosen[static_cast<size_t> (std::min (count - 1, static_cast<int> (randomUnit (o.seed, 900200) * count)))];

    return static_cast<Style> (picked >= 0 ? picked : first);
}

Profile resolveProfile (const RandomizerOptions& o, const LearnedProfiles* learned)
{
    std::array<Style, kNumStyles> chosen {};
    int count = 0;

    for (int s = 0; s < kNumStyles; ++s)
        if (((o.styles >> s) & 1u) != 0u)
            chosen[static_cast<size_t> (count++)] = static_cast<Style> (s);

    const auto of = [&] (int i)
    {
        const auto style = chosen[static_cast<size_t> (i)];
        return o.learn && learned != nullptr && learned->has (style) ? learned->profile[static_cast<size_t> (style)] : profileFor (style);
    };
    const auto pickIndex = [&o, count] (uint64_t key) { return std::min (count - 1, static_cast<int> (randomUnit (o.seed, key) * count)); };

    Profile p;

    if (count == 0)
    {
        p = profileFor (Style::classic);
    }
    else if (count == 1)
    {
        p = of (0);
    }
    else if (o.combine == Combine::pickOne)
    {
        p = of (pickIndex (900200));
    }
    else if (o.combine == Combine::mix)
    {
        for (int b = 0; b < kNumBandSlots; ++b)
            p.band[static_cast<size_t> (b)] = of (pickIndex (900000 + static_cast<uint64_t> (b))).band[static_cast<size_t> (b)];

        for (int c = 0; c < kNumChanceSlots; ++c)
            p.chance[static_cast<size_t> (c)] = of (pickIndex (900100 + static_cast<uint64_t> (c))).chance[static_cast<size_t> (c)];
    }
    else   // widen: the lowest and highest bound of every band, the average of every chance
    {
        p = of (0);
        for (int i = 1; i < count; ++i)
        {
            const auto q = of (i);
            for (size_t b = 0; b < static_cast<size_t> (kNumBandSlots); ++b)
            {
                p.band[b].lo = minOf (p.band[b].lo, q.band[b].lo);
                p.band[b].hi = maxOf (p.band[b].hi, q.band[b].hi);
                p.band[b].skew = (p.band[b].skew * static_cast<float> (i) + q.band[b].skew) / static_cast<float> (i + 1);
            }
            for (size_t c = 0; c < static_cast<size_t> (kNumChanceSlots); ++c)
                p.chance[c] = (p.chance[c] * static_cast<float> (i) + q.chance[c]) / static_cast<float> (i + 1);
        }
    }

    if (o.reach == Reach::wide)
    {
        for (auto& band : p.band)
        {
            const float w = maxOf (band.hi - band.lo, 0.1f);
            band.lo = clamp01 (band.lo - 0.8f * w);
            band.hi = clamp01 (band.hi + 0.8f * w);
        }

        for (auto& c : p.chance)
            c += (0.5f - c) * 0.3f;
    }

    // the limits that hold whatever the style and the reach
    p.band[bsFeedback].hi = minOf (p.band[bsFeedback].hi, kMaxFeedback);
    p.band[bsFeedback].lo = minOf (p.band[bsFeedback].lo, p.band[bsFeedback].hi);
    p.band[bsReso].hi = minOf (p.band[bsReso].hi, kMaxResonance);
    p.band[bsReso].lo = minOf (p.band[bsReso].lo, p.band[bsReso].hi);
    p.band[bsDrive].hi = minOf (p.band[bsDrive].hi, kMaxDrive);
    p.band[bsDrive].lo = minOf (p.band[bsDrive].lo, p.band[bsDrive].hi);
    p.band[bsDecay].hi = minOf (p.band[bsDecay].hi, 0.9f);
    p.band[bsDecay].lo = minOf (p.band[bsDecay].lo, p.band[bsDecay].hi);
    return p;
}

const char* randomizeUndoName (const RandomizerOptions& o) noexcept
{
    constexpr uint32_t channelModules = kAllRandomModules & ~((1u << rmFirstChannel) - 1u);
    const bool pattern = (o.modules & moduleBit (rmPattern)) != 0u;

    if ((o.modules & ~channelModules) == 0u)
        return "Randomize effects";

    if (pattern && (o.modules & ~moduleBit (rmPattern)) == 0u)
        return "Randomize pattern";

    return pattern ? "Randomize" : "Randomize sound";
}

// ---------------------------------------------------------------------------------------------------------------------------------------
RandomizerValues randomize (const RandomizerValues& current, const RandomizerContext& context, const RandomizerOptions& o)
{
    auto v = current;
    const auto at = [&v] (int index) -> float& { return v[static_cast<size_t> (index)]; };
    const auto was = [&current] (int index) { return current[static_cast<size_t> (index)]; };

    const uint64_t seed = o.seed;
    const auto profile = resolveProfile (o, context.learned);
    const float amount = clamp01 (o.amount);

    const auto included = [&o] (int module) { return (o.modules & moduleBit (module)) != 0u; };
    const auto unit = [seed] (int module, int k) { return randomUnit (seed, static_cast<uint64_t> (module) * 4096u + static_cast<uint64_t> (k)); };

    // a continuous value moves towards the fresh one by `amount`; a choice is replaced with the probability `amount`
    const auto moveTo = [&] (int index, float fresh) { at (index) = clamp01 (at (index) + (fresh - at (index)) * amount); };
    const auto replaces = [&] (int module, int k) { return unit (module, k) < static_cast<double> (amount); };
    const auto chance = [&] (ChanceSlot slot) { return static_cast<double> (profile.chance[static_cast<size_t> (slot)]); };
    const auto band = [&] (BandSlot slot) -> const Band& { return profile.band[static_cast<size_t> (slot)]; };

    // --- the gate -------------------------------------------------------------------------------------------------------------------
    if (included (rmGate))
    {
        moveTo (idx::attack, draw (band (bsAttack), unit (rmGate, 0)));
        moveTo (idx::decay, draw (band (bsDecay), unit (rmGate, 1)));
        moveTo (idx::shuffle, unit (rmGate, 2) < chance (csShuffle) ? draw (band (bsShuffle), unit (rmGate, 3)) : 0.0f);
    }

    if (included (rmPatternMode))
    {
        const bool chain = unit (rmPatternMode, 0) < chance (csChain);
        const int which = std::min (2, static_cast<int> (unit (rmPatternMode, 1) * 3.0));
        static constexpr float codes[3] = { 0.25f, 0.5f, 0.75f };

        if (replaces (rmPatternMode, 2))
        {
            at (idx::patternMode) = chain ? codes[which] : 0.0f;
            at (idx::disableAutoSwitch) = chain ? 0.0f : 1.0f;   // the chain modes need automatic switching
        }
    }

    if (included (rmRouting) && replaces (rmRouting, 0))
        at (idx::routing) = unit (rmRouting, 1) < 0.7 ? 0.25f : 0.5f;

    if (included (rmTiming))
    {
        const double a = unit (rmTiming, 0), b = unit (rmTiming, 1);
        if (replaces (rmTiming, 2))
            at (idx::stepSize) = a < 0.2 ? encodeStepSize (StepSize::eighth) : (a < 0.8 ? encodeStepSize (StepSize::sixteenth) : encodeStepSize (StepSize::thirtySecond));
        if (replaces (rmTiming, 3))
            at (idx::stepFeel) = encodeStepFeel (b < 0.8 ? StepFeel::straight : (b < 0.95 ? StepFeel::triplet : StepFeel::dotted));
    }

    if (included (rmLevels))
    {
        const Band level = B (kMinLevel, kMaxLevel);
        moveTo (idx::gateGain, draw (level, unit (rmLevels, 0)));
        moveTo (idx::chain (0, idx::chanGain), draw (level, unit (rmLevels, 1)));
        moveTo (idx::chain (1, idx::chanGain), draw (level, unit (rmLevels, 2)));
    }

    // --- the effect modules of both channels -----------------------------------------------------------------------------------------
    static constexpr float timeCodes[4] = { 0.25f, 0.5f, 0.75f, 1.0f };

    for (int c = 0; c < 2; ++c)
    {
        const auto slot = [c] (int offset) { return idx::chain (c, offset); };

        const int mDelay = randomModule (c, rcDelay), mFilter = randomModule (c, rcFilter), mMod = randomModule (c, rcMod),
                  mEq = randomModule (c, rcEq), mChan = randomModule (c, rcChannel);

        const auto setOn = [&] (int module, int fx, ChanceSlot slotOn)
        {
            if (o.changeTypes && replaces (module, 20))
                at (idx::fxOn (c, fx)) = unit (module, 21) < chance (slotOn) ? 1.0f : 0.0f;
        };

        if (included (mDelay))
        {
            bool modeChanged = false;

            if (o.changeTypes)
            {
                if (replaces (mDelay, 0))
                {
                    const float newMode = unit (mDelay, 1) < chance (csDelaySynced) ? 0.0f : 1.0f;
                    modeChanged = (newMode > 0.5f) != (was (slot (idx::delayMode)) > 0.5f);
                    at (slot (idx::delayMode)) = newMode;
                }

                if (replaces (mDelay, 2))
                {
                    const double u = unit (mDelay, 3);
                    at (slot (idx::syncFactor)) = u < 0.5 ? 0.25f : (u < 0.7 ? 0.375f : (u < 0.9 ? 0.5f : 0.75f));
                }
            }

            setOn (mDelay, idx::fxDelay, csOnDelay);

            const bool synced = at (slot (idx::delayMode)) < 0.5f;
            if (synced)
            {
                if (modeChanged || replaces (mDelay, 4))
                    at (slot (idx::delayTime)) = timeCodes[std::min (3, static_cast<int> (unit (mDelay, 5) * 4.0))];
            }
            else if (modeChanged)
            {
                at (slot (idx::delayTime)) = draw (band (bsDelayTime), unit (mDelay, 6));
            }
            else
            {
                moveTo (slot (idx::delayTime), draw (band (bsDelayTime), unit (mDelay, 6)));
            }

            moveTo (slot (idx::delayFeedback), draw (band (bsFeedback), unit (mDelay, 7)));
            moveTo (slot (idx::delayVolume), draw (band (bsDelayLevel), unit (mDelay, 8)));
        }

        if (included (mFilter))
        {
            if (o.changeTypes && replaces (mFilter, 0))
            {
                const double u = unit (mFilter, 1);
                at (slot (idx::filterType)) = u < 0.45 ? 0.25f : (u < 0.65 ? 0.5f : 0.75f);
            }

            setOn (mFilter, idx::fxFilter, csOnFilter);
            moveTo (slot (idx::filterCutoff), draw (band (bsCutoff), unit (mFilter, 2)));
            moveTo (slot (idx::filterReso), draw (band (bsReso), unit (mFilter, 3)));
            moveTo (slot (idx::filterLfo), draw (band (bsFilterLfo), unit (mFilter, 4)));
        }

        if (included (mMod))
        {
            if (o.changeTypes && replaces (mMod, 0))
            {
                const double u = unit (mMod, 1);
                at (slot (idx::modType)) = u < 0.4 ? 0.25f : (u < 0.7 ? 0.5f : 0.75f);
            }

            setOn (mMod, idx::fxMod, csOnMod);
            moveTo (slot (idx::modRate), draw (band (bsModRate), unit (mMod, 2)));
            moveTo (slot (idx::modDepth), draw (band (bsModDepth), unit (mMod, 3)));
            moveTo (slot (idx::modWidth), draw (band (bsModWidth), unit (mMod, 4)));
        }

        if (included (mEq))
        {
            setOn (mEq, idx::fxEq, csOnEq);
            moveTo (slot (idx::eqBass), draw (band (bsBass), unit (mEq, 2)));
            moveTo (slot (idx::eqMid), draw (band (bsMid), unit (mEq, 3)));
            moveTo (slot (idx::eqTreble), draw (band (bsTreble), unit (mEq, 4)));
            moveTo (slot (idx::eqDrive), draw (band (bsDrive), unit (mEq, 5)));
        }

        if (included (mChan))
        {
            bool modeChanged = false;

            if (o.changeTypes && replaces (mChan, 0))
            {
                const float newMode = unit (mChan, 1) < chance (csLfoSynced) ? 0.0f : 1.0f;
                modeChanged = (newMode > 0.5f) != (was (slot (idx::chanLfoMode)) > 0.5f);
                at (slot (idx::chanLfoMode)) = newMode;
            }

            moveTo (slot (idx::chanPan), draw (band (bsPan), unit (mChan, 2)));
            moveTo (slot (idx::chanLfoPan), draw (band (bsLfoPan), unit (mChan, 3)));

            if (at (slot (idx::chanLfoMode)) < 0.5f)
            {
                if (modeChanged || replaces (mChan, 4))
                    at (slot (idx::chanLfoRate)) = timeCodes[std::min (3, static_cast<int> (unit (mChan, 5) * 4.0))];
            }
            else if (modeChanged)
            {
                at (slot (idx::chanLfoRate)) = draw (band (bsLfoRate), unit (mChan, 6));
            }
            else
            {
                moveTo (slot (idx::chanLfoRate), draw (band (bsLfoRate), unit (mChan, 6)));
            }
        }

        // a channel that had an effect on keeps at least one on
        if (o.changeTypes)
        {
            bool hadOne = false, hasOne = false;
            for (int fx = 0; fx < 4; ++fx)
            {
                hadOne = hadOne || was (idx::fxOn (c, fx)) > 0.5f;
                hasOne = hasOne || at (idx::fxOn (c, fx)) > 0.5f;
            }

            if (hadOne && ! hasOne)   // put back what was on (only an included module can have switched one off)
                for (int fx = 0; fx < 4; ++fx)
                    if (was (idx::fxOn (c, fx)) > 0.5f)
                        at (idx::fxOn (c, fx)) = 1.0f;
        }
    }

    // --- the patterns -----------------------------------------------------------------------------------------------------------------
    if (included (rmPattern))
    {
        const bool autoLength = at (idx::lengthMode) < 0.5f;
        const int length = decodePatternLength (at (idx::patternLength));
        const double stepQuarters = stepLengthInQuarters (decodeStepSize (at (idx::stepSize)), decodeStepFeel (at (idx::stepFeel)));
        const auto layout = computePatternLayout (autoLength, length, stepQuarters, context.barQuarters, at (idx::barFit) > 0.5f);
        const int n = std::max (1, std::min (kMaxSteps, layout.steps));
        const double beatQuarters = 4.0 / static_cast<double> (std::max (1, context.denominator));

        for (int p = 1; p <= kNumPatterns; ++p)
        {
            const bool chosen = o.selectedPatternOnly ? p == std::max (1, std::min (kNumPatterns, context.selectedPattern))
                                                      : ((o.patterns >> (p - 1)) & 1u) != 0u;
            if (! chosen)
                continue;

            // one draw per cell, so a pattern does not depend on the others
            const auto cellUnit = [&unit, p] (int k) { return unit (rmPattern, p * 128 + k); };

            const float density = o.density >= 0.0f ? clamp01 (o.density) : draw (band (bsDensity), cellUnit (97));
            const float ties = o.ties >= 0.0f ? clamp01 (o.ties) : draw (band (bsTieChance), cellUnit (98));
            const int pulses = std::max (1, std::min (n, static_cast<int> (std::lround (static_cast<double> (density) * n))));
            const int rotation = std::min (n - 1, static_cast<int> (cellUnit (96) * n));

            std::array<bool, kMaxSteps> stepOn {}, tieOn {};
            int on = 0;

            for (int i = 0; i < n; ++i)
            {
                bool s;
                if (o.euclidean)
                {
                    s = ((i + rotation) % n) * pulses % n < pulses;
                }
                else
                {
                    // steps on a beat (and, less, on half a beat) are likelier when ACCENT is up
                    const double position = static_cast<double> (i) * stepQuarters;
                    const double inBeat = std::fmod (position, beatQuarters);
                    const double weight = inBeat < 1.0e-6 ? 1.0 : (std::abs (inBeat - beatQuarters * 0.5) < 1.0e-6 ? 0.6 : 0.3);
                    const double scale = 1.0 + static_cast<double> (clamp01 (o.accent)) * (weight - 0.45) * 1.5;
                    s = cellUnit (i) < std::max (0.03, std::min (0.97, static_cast<double> (density) * scale));
                }

                stepOn[static_cast<size_t> (i)] = s;
                tieOn[static_cast<size_t> (i)] = s && cellUnit (32 + i) < static_cast<double> (ties);
                on += s ? 1 : 0;
            }

            if (on == 0)   // never a silent pattern
                stepOn[static_cast<size_t> (std::min (n - 1, static_cast<int> (cellUnit (99) * n)))] = true;

            for (int i = 0; i < n; ++i)
            {
                if (cellUnit (64 + i) < static_cast<double> (amount))
                {
                    at (idx::patternStep (p, i + 1)) = stepOn[static_cast<size_t> (i)] ? 1.0f : 0.0f;
                    at (idx::patternTie (p, i + 1)) = tieOn[static_cast<size_t> (i)] ? 1.0f : 0.0f;
                }
            }

            bool any = false;
            for (int i = 1; i <= n; ++i)
                any = any || at (idx::patternStep (p, i)) > 0.5f;

            if (! any)   // (with an amount below 1 the kept cells can all be off)
                at (idx::patternStep (p, 1 + std::min (n - 1, static_cast<int> (cellUnit (99) * n)))) = 1.0f;
        }
    }

    return v;
}
} // namespace ug

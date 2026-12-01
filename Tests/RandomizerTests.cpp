// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
using ug::RandomizerContext;
using ug::RandomizerOptions;
using ug::RandomizerValues;

// ---- the Randomizer (0.36.0) ------------------------------------------------------------------------------------------------------
/** The indexes of the parameters that differ. */
std::set<int> changed (const ug::RandomizerValues& a, const ug::RandomizerValues& b)
{
    std::set<int> indexes;
    for (int i = 0; i < ug::kNumParams; ++i)
        if (a[static_cast<size_t> (i)] != b[static_cast<size_t> (i)])
            indexes.insert (i);
    return indexes;
}

// stateless and repeatable: the same seed is the same result, another seed another one, and a number belongs to its key only
void testRandomizerRepeatable (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    const auto a = randomize (base, ctx, opt);
    CHECK (a == randomize (base, ctx, opt) && a != base);
    auto other = opt;
    other.seed = 12346;
    CHECK (randomize (base, ctx, other) != a);
    CHECK (randomUnit (7, 3) == randomUnit (7, 3) && randomUnit (7, 3) != randomUnit (7, 4) && randomUnit (7, 3) != randomUnit (8, 3));

    bool inRange = true;
    double sum = 0.0;
    for (int k = 0; k < 4000; ++k)
    {
        const double u = randomUnit (99, static_cast<uint64_t> (k));
        inRange = inRange && u >= 0.0 && u < 1.0;
        sum += u;
    }
    CHECK (inRange && std::abs (sum / 4000.0 - 0.5) < 0.03);

    // golden values: a change of the engine changes what a seed means, so it must be noticed (and these updated on purpose)
    const auto g = [&a] (int i) { return a[static_cast<size_t> (i)]; };
    uint32_t steps = 0;
    for (int n = 1; n <= 16; ++n)
        steps |= g (idx::patternStep (1, n)) > 0.5f ? 1u << (n - 1) : 0u;
    CHECK (std::abs (g (idx::attack) - 0.02754f) < 1.0e-4f && std::abs (g (idx::decay) - 0.41212f) < 1.0e-4f
           && std::abs (g (idx::shuffle) - 0.09993f) < 1.0e-4f && std::abs (g (idx::chain (0, idx::filterCutoff)) - 0.50977f) < 1.0e-4f
           && std::abs (g (idx::chain (1, idx::delayFeedback)) - 0.59332f) < 1.0e-4f && g (idx::patternMode) == 0.75f && steps == 60251u);
}

// the modules: each changes only its own parameters, and nothing changes with no module or with AMOUNT 0
void testRandomizerModules (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    std::map<int, std::set<int>> own;
    own[rmGate] = { 42, 43, 44 };
    own[rmPatternMode] = { 47, 49 };
    own[rmRouting] = { 46 };
    own[rmTiming] = { 113, 114 };
    own[rmLevels] = { 45, 77, 107 };
    for (int c = 0; c < 2; ++c)
    {
        const int b = c == 0 ? 60 : 90, fx = c == 0 ? 50 : 55;
        own[randomModule (c, rcDelay)]   = { b, b + 1, b + 2, b + 3, b + 4, fx };
        own[randomModule (c, rcFilter)]  = { b + 5, b + 6, b + 7, b + 8, fx + 1 };
        own[randomModule (c, rcMod)]     = { b + 9, b + 10, b + 11, b + 12, fx + 2 };
        own[randomModule (c, rcEq)]      = { b + 13, b + 14, b + 15, b + 16, fx + 3 };
        own[randomModule (c, rcChannel)] = { b + 18, b + 19, b + 20, b + 21 };
    }

    for (const auto& [module, indexes] : own)
    {
        bool inside = true, anything = false;
        for (uint64_t seed = 1; seed <= 150; ++seed)
        {
            auto o = opt;
            o.modules = moduleBit (module);
            o.changeTypes = true;
            o.seed = seed;
            const auto moved = changed (base, randomize (base, ctx, o));
            anything = anything || ! moved.empty();
            for (const int i : moved)
                inside = inside && indexes.count (i) == 1;
        }
        if (! (inside && anything))
            std::cout << "  module " << module << " inside " << inside << " anything " << anything << "\n";
        CHECK (inside && anything);
    }

    auto none = opt;
    none.modules = 0;
    CHECK (randomize (base, ctx, none) == base);
    auto zero = opt;
    zero.amount = 0.0f;
    zero.changeTypes = true;
    CHECK (randomize (base, ctx, zero) == base);

    // a lock does not move the others: the result for a module is the same whatever else is included
    auto all = opt;
    all.modules = kAllRandomModules;
    auto few = opt;
    few.modules = moduleBit (rmGate) | moduleBit (randomModule (1, rcFilter));
    const auto everything = randomize (base, ctx, all), some = randomize (base, ctx, few);
    bool same = true;
    for (const int i : { 42, 43, 44, 96, 97, 98 })
        same = same && everything[static_cast<size_t> (i)] == some[static_cast<size_t> (i)];
    CHECK (same);

    // AMOUNT in between: fewer values move than at 100 %
    auto half = opt;
    half.amount = 0.5f;
    CHECK (changed (base, randomize (base, ctx, half)).size() <= changed (base, randomize (base, ctx, all)).size());
}

// the types stay unless CHANGE TYPES is on, and a channel that had an effect keeps one
void testRandomizerTypes (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    bool kept = true, moved = false, effectsKept = true;
    for (uint64_t seed = 1; seed <= 300; ++seed)
    {
        auto o = opt;
        o.modules = kAllRandomModules;
        o.seed = seed;
        const auto r = randomize (base, ctx, o);

        for (int c = 0; c < 2; ++c)
        {
            const int b = c == 0 ? 60 : 90, fx = c == 0 ? 50 : 55;
            for (const int i : { b, b + 1, b + 5, b + 9, b + 20, fx, fx + 1, fx + 2, fx + 3 })
                kept = kept && r[static_cast<size_t> (i)] == base[static_cast<size_t> (i)];
        }

        o.changeTypes = true;
        const auto t = randomize (base, ctx, o);
        moved = moved || changed (base, t).count (65) + changed (base, t).count (69) + changed (base, t).count (61) > 0;

        for (int c = 0; c < 2; ++c)
        {
            bool had = false, has = false;
            for (int f = 0; f < 4; ++f)
            {
                had = had || base[static_cast<size_t> (idx::fxOn (c, f))] > 0.5f;
                has = has || t[static_cast<size_t> (idx::fxOn (c, f))] > 0.5f;
            }
            effectsKept = effectsKept && (! had || has);
        }
    }
    CHECK (kept && moved && effectsKept);
}

// ranges: TYPICAL stays inside the bands of the reference scan, and nothing leaves the safety limits, in either reach
void testRandomizerRanges (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    bool typical = true, caps = true, levels = true;
    for (uint64_t seed = 1; seed <= 2000; ++seed)
    {
        auto o = opt;
        o.modules = kAllRandomModules;
        o.seed = seed;
        const auto r = randomize (base, ctx, o);
        const auto v = [&r] (int i) { return r[static_cast<size_t> (i)]; };

        typical = typical && v (idx::attack) <= 0.1001f && v (idx::decay) >= 0.1999f && v (idx::decay) <= 0.4501f && v (idx::shuffle) <= 0.2201f
                  && v (60 + 3) >= 0.1999f && v (60 + 3) <= 0.6001f && v (60 + 16) <= 0.1001f && v (60 + 6) >= 0.1499f && v (60 + 6) <= 0.7001f;
        levels = levels && v (45) >= 0.3999f && v (45) <= 0.8001f && v (77) >= 0.3999f && v (107) <= 0.8001f;

        auto w = o;
        w.reach = Reach::wide;
        const auto x = randomize (base, ctx, w);
        for (const int c : { 0, 1 })
        {
            const int b = c == 0 ? 60 : 90;
            caps = caps && x[static_cast<size_t> (b + 3)] <= kMaxFeedback + 1.0e-6f && x[static_cast<size_t> (b + 7)] <= kMaxResonance + 1.0e-6f
                   && x[static_cast<size_t> (b + 16)] <= kMaxDrive + 1.0e-6f;
        }
        caps = caps && x[static_cast<size_t> (idx::decay)] <= 0.9001f;

        for (const auto value : x)
            caps = caps && value >= 0.0f && value <= 1.0f;
    }
    CHECK (typical && caps && levels);
}

// the pattern: inside its length for any time signature and length, never silent, ties only on steps, the other patterns left alone
void testRandomizerPattern (RandomizerValues& base, RandomizerOptions& opt)
{
    using namespace ug;

    struct Layout { const char* name; double bar; int denominator; bool free; int length; int expectedSteps; };
    const Layout layouts[] = { { "4/4 AUTO", 4.0, 4, false, 16, 16 }, { "3/4 AUTO", 3.0, 4, false, 16, 12 }, { "7/8 AUTO", 3.5, 8, false, 16, 14 },
                               { "FREE 5", 4.0, 4, true, 5, 5 }, { "FREE 32", 4.0, 4, true, 32, 32 }, { "FREE 1", 4.0, 4, true, 1, 1 } };

    for (const auto& l : layouts)
    {
        auto start = base;
        start[static_cast<size_t> (idx::lengthMode)] = l.free ? 1.0f : 0.0f;
        start[static_cast<size_t> (idx::patternLength)] = encodePatternLength (l.length);
        RandomizerContext c;
        c.barQuarters = l.bar;
        c.denominator = l.denominator;

        bool inside = true, silent = false, tiesOk = true, otherPatterns = true;
        for (uint64_t seed = 1; seed <= 120; ++seed)
        {
            auto o = opt;
            o.modules = moduleBit (rmPattern);
            o.seed = seed;
            const auto r = randomize (start, c, o);

            int on = 0;
            for (int n = 1; n <= kMaxSteps; ++n)
            {
                const bool stepIsOn = r[static_cast<size_t> (idx::patternStep (1, n))] > 0.5f;
                const bool tieIsOn = r[static_cast<size_t> (idx::patternTie (1, n))] > 0.5f;
                if (n <= l.expectedSteps)
                {
                    on += stepIsOn ? 1 : 0;
                    tiesOk = tiesOk && (! tieIsOn || stepIsOn);
                }
                else
                {
                    inside = inside && r[static_cast<size_t> (idx::patternStep (1, n))] == start[static_cast<size_t> (idx::patternStep (1, n))]
                             && r[static_cast<size_t> (idx::patternTie (1, n))] == start[static_cast<size_t> (idx::patternTie (1, n))];
                }
            }
            silent = silent || on == 0;

            for (const int i : changed (start, r))
                otherPatterns = otherPatterns && i >= idx::patternStep (1, 1) && i < idx::patternStep (2, 1);
        }
        std::cout << (inside && ! silent && tiesOk && otherPatterns ? "" : std::string ("  pattern check failed for ") + l.name + "\n");
        CHECK (inside && ! silent && tiesOk && otherPatterns);
    }

    // which patterns: the selected one, or the chosen ones
    RandomizerContext three;
    three.selectedPattern = 3;
    auto o = opt;
    o.modules = moduleBit (rmPattern);
    bool selected = true, chosen = true;
    for (const int i : changed (base, randomize (base, three, o)))
        selected = selected && i >= idx::patternStep (3, 1) && i < idx::patternStep (4, 1);
    o.selectedPatternOnly = false;
    o.patterns = 0b0011;
    bool one = false, two = false;
    for (uint64_t seed = 1; seed <= 20; ++seed)
    {
        o.seed = seed;
        for (const int i : changed (base, randomize (base, three, o)))
        {
            chosen = chosen && i >= idx::patternStep (1, 1) && i < idx::patternStep (3, 1);
            one = one || i < idx::patternStep (2, 1);
            two = two || i >= idx::patternStep (2, 1);
        }
    }
    CHECK (selected && chosen && one && two);
}

// EUCLIDEAN spreads exactly round (density x steps) steps; ACCENT favours the beats; the options are used
void testRandomizerEuclideanAndAccent (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    bool exact = true;
    std::set<uint32_t> rotations;
    auto start = base;
    for (int n = 1; n <= kMaxSteps; ++n)
    {
        start[static_cast<size_t> (idx::patternStep (1, n))] = 0.0f;
        start[static_cast<size_t> (idx::patternTie (1, n))] = 0.0f;
    }

    for (uint64_t seed = 1; seed <= 60; ++seed)
    {
        auto o = opt;
        o.modules = moduleBit (rmPattern);
        o.euclidean = true;
        o.density = 0.5f;
        o.ties = 0.0f;
        o.seed = seed;
        const auto r = randomize (start, ctx, o);
        uint32_t mask = 0;
        for (int n = 1; n <= 16; ++n)
            mask |= r[static_cast<size_t> (idx::patternStep (1, n))] > 0.5f ? 1u << (n - 1) : 0u;
        exact = exact && std::bitset<32> (mask).count() == 8u;
        rotations.insert (mask);
    }
    CHECK (exact && rotations.size() > 1);

    const auto beatShare = [&] (float accent)
    {
        double onBeat = 0.0, other = 0.0;
        for (uint64_t seed = 1; seed <= 400; ++seed)
        {
            auto o = opt;
            o.modules = moduleBit (rmPattern);
            o.density = 0.4f;
            o.ties = 0.0f;
            o.accent = accent;
            o.seed = seed;
            const auto r = randomize (start, ctx, o);
            for (int n = 1; n <= 16; ++n)
                (((n - 1) % 4) == 0 ? onBeat : other) += r[static_cast<size_t> (idx::patternStep (1, n))] > 0.5f ? 1.0 : 0.0;
        }
        return (onBeat / 4.0) / (other / 12.0);   // chance on a beat relative to the others
    };
    CHECK (beatShare (1.0f) > 1.5 && beatShare (0.0f) < 1.25);
}

// styles: the order of the categories, the profiles, and how several are combined
void testRandomizerStyles (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    const auto& categories = PresetLibrary::categories();
    CHECK (categories.size() == kNumStyles && categories[static_cast<int> (Style::bass)] == "Bass" && categories[static_cast<int> (Style::drums)] == "Drums"
           && categories[static_cast<int> (Style::gates)] == "Gates" && categories[static_cast<int> (Style::other)] == "Other"
           && categories[static_cast<int> (Style::fx)] == "FX");

    const auto bass = profileFor (Style::bass), drums = profileFor (Style::drums), classic = profileFor (Style::classic);
    CHECK (bass.band[bsTieChance].hi == 0.0f && drums.band[bsDensity].hi > bass.band[bsDensity].hi && classic.band[bsDecay].lo == 0.2f);

    bool noTies = true;
    for (uint64_t seed = 1; seed <= 200; ++seed)
    {
        auto o = opt;
        o.modules = moduleBit (rmPattern);
        o.styles = 1u << static_cast<int> (Style::bass);
        o.seed = seed;
        const auto r = randomize (base, ctx, o);
        for (int n = 1; n <= 16; ++n)
            noTies = noTies && (r[static_cast<size_t> (idx::patternTie (1, n))] < 0.5f || base[static_cast<size_t> (idx::patternTie (1, n))] > 0.5f);
    }
    CHECK (noTies);

    const auto sameBand = [] (const Band& a, const Band& b) { return a.lo == b.lo && a.hi == b.hi && a.skew == b.skew; };
    auto mixed = opt;
    mixed.styles = (1u << static_cast<int> (Style::bass)) | (1u << static_cast<int> (Style::drums));

    bool eachSlot = true, sawBoth = false, wholeProfile = true, sawBass = false, sawDrums = false, hull = true;
    for (uint64_t seed = 1; seed <= 200; ++seed)
    {
        mixed.seed = seed;
        mixed.combine = Combine::mix;
        const auto p = resolveProfile (mixed);
        int fromBass = 0, fromDrums = 0;
        for (size_t s = 0; s < static_cast<size_t> (kNumBandSlots); ++s)
        {
            const bool b = sameBand (p.band[s], bass.band[s]), d = sameBand (p.band[s], drums.band[s]);
            eachSlot = eachSlot && (b || d);
            fromBass += b && ! d ? 1 : 0;
            fromDrums += d && ! b ? 1 : 0;
        }
        sawBoth = sawBoth || (fromBass > 0 && fromDrums > 0);

        mixed.combine = Combine::pickOne;
        const auto q = resolveProfile (mixed);
        bool isBass = true, isDrums = true;
        for (size_t s = 0; s < static_cast<size_t> (kNumBandSlots); ++s)
        {
            isBass = isBass && sameBand (q.band[s], bass.band[s]);
            isDrums = isDrums && sameBand (q.band[s], drums.band[s]);
        }
        wholeProfile = wholeProfile && (isBass || isDrums);
        sawBass = sawBass || isBass;
        sawDrums = sawDrums || isDrums;

        mixed.combine = Combine::widen;
        const auto w = resolveProfile (mixed);
        for (size_t s = 0; s < static_cast<size_t> (kNumBandSlots); ++s)
            hull = hull && w.band[s].lo <= std::min (bass.band[s].lo, drums.band[s].lo) + 1.0e-6f
                        && w.band[s].hi >= std::max (std::min (bass.band[s].hi, 0.7f), std::min (drums.band[s].hi, 0.7f)) - 1.0e-6f;
    }
    CHECK (eachSlot && sawBoth && wholeProfile && sawBass && sawDrums && hull);
}

// LEARN FROM MY LIBRARY (0.40.0): the profile of a category from the user's own presets of it
void testRandomizerLearn (RandomizerValues& base, const RandomizerContext& ctx, RandomizerOptions& opt)
{
    using namespace ug;

    const auto defaults = [] { RandomizerValues v {}; for (int i = 0; i < kNumParams; ++i) v[static_cast<size_t> (i)] = defaultValue (i); return v; };
    const auto sameBand = [] (const Band& a, const Band& b) { return a.lo == b.lo && a.hi == b.hi && a.skew == b.skew; };

    // twelve presets with a long decay, a high cutoff on channel 1 (and a filter that is off on channel 2), a shuffle, and steps 1, 5, 9 and 13 (a quarter of the 16)
    std::vector<RandomizerValues> presets;
    for (int i = 0; i < 12; ++i)
    {
        auto v = defaults();
        const auto set = [&v] (int index, float value) { v[static_cast<size_t> (index)] = value; };
        set (idx::decay, 0.60f + 0.01f * static_cast<float> (i));
        set (idx::shuffle, 0.10f);
        set (idx::fxOn (0, idx::fxFilter), 1.0f);
        set (idx::chain (0, idx::filterCutoff), 0.80f + 0.01f * static_cast<float> (i));
        set (idx::fxOn (1, idx::fxFilter), 0.0f);
        set (idx::fxOn (0, idx::fxDelay), 0.0f);
        set (idx::fxOn (1, idx::fxDelay), 0.0f);
        set (idx::chain (1, idx::filterCutoff), 0.01f);

        for (int p = 1; p <= kNumPatterns; ++p)
            for (int n = 1; n <= kMaxSteps; ++n)
            {
                set (idx::patternStep (p, n), (n - 1) % 4 == 0 && n <= 16 ? 1.0f : 0.0f);
                set (idx::patternTie (p, n), 0.0f);
            }

        presets.push_back (v);
    }

    const auto gates = profileFor (Style::gates);
    const auto learned = learnProfile (presets, gates);
    CHECK (learned.band[bsDecay].lo >= 0.60f && learned.band[bsDecay].lo <= 0.63f && learned.band[bsDecay].hi >= 0.68f && learned.band[bsDecay].hi <= 0.71f);
    CHECK (learned.band[bsCutoff].lo >= 0.80f && learned.band[bsCutoff].hi <= 0.92f);   // the filter that is off does not count
    CHECK (std::abs (learned.band[bsDensity].lo - 0.25f) < 0.02f && std::abs (learned.band[bsDensity].hi - 0.25f) < 0.02f && learned.band[bsTieChance].hi < 0.03f);
    CHECK (learned.band[bsDecay].skew == gates.band[bsDecay].skew && learned.chance[csShuffle] == 0.98f);
    CHECK (sameBand (learned.band[bsFeedback], gates.band[bsFeedback]));   // no delay is on in these presets: nothing to learn, the built-in band stays
    CHECK (sameBand (learnProfile ({ presets[0] }, gates).band[bsDecay], gates.band[bsDecay]));   // one preset says too little

    // a category learns from 8 presets, not from 7; the profile is used only with LEARN on and a context that has it
    {
        std::array<std::vector<RandomizerValues>, kNumStyles> byStyle;
        byStyle[static_cast<size_t> (Style::gates)] = presets;
        byStyle[static_cast<size_t> (Style::drums)].assign (presets.begin(), presets.begin() + 7);
        byStyle[static_cast<size_t> (Style::bass)].assign (presets.begin(), presets.begin() + 8);
        const auto lp = learnProfiles (byStyle);
        CHECK (lp.has (Style::gates) && lp.has (Style::bass) && ! lp.has (Style::drums) && ! lp.has (Style::keys) && ! lp.has (Style::classic));
        CHECK (lp.presets[static_cast<size_t> (Style::gates)] == 12 && lp.presets[static_cast<size_t> (Style::drums)] == 7);
        CHECK (sameBand (lp.profile[static_cast<size_t> (Style::drums)].band[bsDecay], profileFor (Style::drums).band[bsDecay]));   // too few: the built-in one

        auto o = opt;
        o.modules = moduleBit (rmGate);
        o.amount = 1.0f;
        o.styles = 1u << static_cast<int> (Style::gates);
        auto learnCtx = ctx;
        learnCtx.learned = &lp;
        const auto& band = lp.profile[static_cast<size_t> (Style::gates)].band[bsDecay];

        bool inLearned = true, inBuiltIn = true, noContext = true, off = true;
        for (uint64_t seed = 1; seed <= 100; ++seed)
        {
            o.seed = seed;
            o.learn = true;
            const float learnedDecay = randomize (base, learnCtx, o)[static_cast<size_t> (idx::decay)];
            inLearned = inLearned && learnedDecay >= band.lo - 1.0e-5f && learnedDecay <= band.hi + 1.0e-5f;
            noContext = noContext && randomize (base, ctx, o)[static_cast<size_t> (idx::decay)] <= gates.band[bsDecay].hi + 1.0e-5f;   // nothing to learn from: built-in
            o.learn = false;
            off = off && randomize (base, learnCtx, o)[static_cast<size_t> (idx::decay)] <= gates.band[bsDecay].hi + 1.0e-5f;

            o.learn = true;
            o.styles = 1u << static_cast<int> (Style::drums);   // 7 presets: not learned, so the built-in drums ranges
            inBuiltIn = inBuiltIn && randomize (base, learnCtx, o)[static_cast<size_t> (idx::decay)] <= profileFor (Style::drums).band[bsDecay].hi + 1.0e-5f;
            o.styles = 1u << static_cast<int> (Style::gates);
        }

        CHECK (band.lo >= 0.6f && inLearned && noContext && off && inBuiltIn);

        // with none chosen the classic ranges apply, learned or not
        o.styles = 0;
        o.learn = true;
        o.seed = 5;
        CHECK (randomize (base, learnCtx, o) == randomize (base, ctx, o));
    }
}

// the name of the undo step
void testRandomizerUndoName ()
{
    using namespace ug;

    RandomizerOptions o;
    CHECK (std::string (randomizeUndoName (o)) == "Randomize");
    o.modules = moduleBit (rmPattern);
    CHECK (std::string (randomizeUndoName (o)) == "Randomize pattern");
    o.modules = moduleBit (rmGate) | moduleBit (randomModule (0, rcFilter));
    CHECK (std::string (randomizeUndoName (o)) == "Randomize sound");
    o.modules = moduleBit (randomModule (0, rcFilter)) | moduleBit (randomModule (1, rcEq));
    CHECK (std::string (randomizeUndoName (o)) == "Randomize effects");
}

void testRandomizerEngine (const TestEnv&)
{
    using namespace ug;

    RandomizerValues base {};
    for (int i = 0; i < kNumParams; ++i)
        base[static_cast<size_t> (i)] = defaultValue (i);

    const RandomizerContext ctx;   // 4/4, pattern 1
    RandomizerOptions opt;
    opt.seed = 12345;

    testRandomizerRepeatable (base, ctx, opt);

    testRandomizerModules (base, ctx, opt);

    testRandomizerTypes (base, ctx, opt);

    testRandomizerRanges (base, ctx, opt);

    testRandomizerPattern (base, opt);

    testRandomizerEuclideanAndAccent (base, ctx, opt);

    testRandomizerStyles (base, ctx, opt);

    testRandomizerLearn (base, ctx, opt);

    testRandomizerUndoName ();
}

// ---- the Randomizer in the plug-in: one undo step, the preset stays, and the settings are kept (0.36.0) --------------------------------
void testRandomizerInPlugin (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    CHECK (proc.loadPreset ({ "Starter", "Tight Chop" }));
    const auto preset = proc.getActivePreset();
    const auto snapshot = [&proc]
    {
        std::array<float, ug::kNumParams> values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = getParam (proc, i);
        return values;
    };
    const auto before = snapshot();
    const auto steps = proc.undoHistory.getUndoNames().size();
    const auto tempo = proc.getTransportClock().getTempo();

    ug::RandomizerOptions o;
    o.seed = 777;
    CHECK (proc.randomize (o) == 777u);
    const auto after = snapshot();
    CHECK (after != before && proc.undoHistory.getUndoNames().size() == steps + 1 && proc.undoHistory.getUndoNames()[0] == "Randomize");
    CHECK (proc.getActivePreset() == preset && proc.isProgramModified());
    CHECK (proc.getTransportClock().getTempo() == tempo && proc.getTransportClock().getNumerator() == 4);

    // the same seed on the same sound is the same result
    CHECK (proc.undoHistory.undo() && snapshot() == before && ! proc.isProgramModified() && proc.getActivePreset() == preset);
    CHECK (proc.randomize (o) == 777u && snapshot() == after);
    CHECK (proc.undoHistory.undo() && proc.undoHistory.redo() && snapshot() == after);

    // a seed is made when there is none, nothing happens with no module included, and a pattern-only run is named so
    CHECK (proc.undoHistory.undo());
    ug::RandomizerOptions fresh;
    const auto s1 = proc.randomize (fresh), s2 = proc.randomize (fresh);
    CHECK (s1 != 0u && s2 != 0u && s1 != s2);
    const auto count = proc.undoHistory.getUndoNames().size();
    ug::RandomizerOptions locked;
    locked.modules = 0;
    locked.seed = 5;
    CHECK (proc.randomize (locked) == 5u && proc.undoHistory.getUndoNames().size() == count);
    ug::RandomizerOptions patternOnly;
    patternOnly.modules = ug::moduleBit (ug::rmPattern);
    patternOnly.seed = 9;
    proc.randomize (patternOnly);
    CHECK (proc.undoHistory.getUndoNames()[0] == "Randomize pattern");
}

// ---- Mutate: the engine (0.39.0) ---------------------------------------------------------------------------------------------------
void testMutateEngine (const TestEnv&)
{
    using namespace ug;

    RandomizerValues base {};
    for (int i = 0; i < kNumParams; ++i)
        base[static_cast<size_t> (i)] = defaultValue (i);

    const RandomizerContext ctx;   // 4/4, pattern 1

    // the sources: the presets of a real bank (the generated Essentials bank), and a sound of ours that is not one of them
    std::vector<RandomizerValues> library;
    {
        const auto file = juce::File (__FILE__).getParentDirectory().getParentDirectory().getChildFile ("generated").getChildFile ("UltraGate Essentials.ugbank");
        PresetLibrary::Bundle bundle;
        CHECK (PresetLibrary::parseBundle (file.loadFileAsString(), bundle));
        for (const auto& preset : bundle.presets)
            library.push_back (preset.values);
    }
    CHECK (library.size() == 127);

    RandomizerOptions made;
    made.seed = 4242;
    made.changeTypes = true;
    const auto current = randomize (base, ctx, made);

    // which module owns a parameter (-1: none; a pattern cell belongs to the pattern module)
    std::array<int, kNumParams> owner {};
    owner.fill (-1);
    bool disjoint = true, inRange = true;
    for (int m = 0; m < kNumRandomModules; ++m)
        for (const int p : moduleParameters (m))
        {
            inRange = inRange && p >= 0 && p < kNumParams;
            if (p >= 0 && p < kNumParams)
            {
                disjoint = disjoint && owner[static_cast<size_t> (p)] < 0;
                owner[static_cast<size_t> (p)] = m;
            }
        }
    for (int i = kFirstCellParam; i < kNumParams; ++i)
        owner[static_cast<size_t> (i)] = rmPattern;

    CHECK (disjoint && inRange && moduleParameters (rmPattern).empty() && moduleParameters (-1).empty() && moduleParameters (kNumRandomModules).empty());
    bool allHave = true;
    for (int m = 0; m < kNumRandomModules; ++m)
        allHave = allHave && (m == rmPattern || ! moduleParameters (m).empty());
    CHECK (allHave);

    // the table is complete: everything the Randomizer can change belongs to a module
    bool complete = true;
    for (uint64_t seed = 1; seed <= 60; ++seed)
    {
        RandomizerOptions all;
        all.modules = kAllRandomModules;
        all.changeTypes = true;
        all.patterns = 0b1111u;
        all.selectedPatternOnly = false;
        all.seed = seed;
        const auto result = randomize (base, ctx, all);
        for (int i = 0; i < kNumParams; ++i)
            complete = complete && (result[static_cast<size_t> (i)] == base[static_cast<size_t> (i)] || owner[static_cast<size_t> (i)] >= 0);
    }
    CHECK (complete);

    const auto moduleEquals = [&] (const RandomizerValues& a, const RandomizerValues& b, int m, bool withSwitches)
    {
        for (const int p : moduleParameters (m))
        {
            const bool isSwitch = p == idx::fxOn (0, 0) || p == idx::fxOn (0, 1) || p == idx::fxOn (0, 2) || p == idx::fxOn (0, 3)
                               || p == idx::fxOn (1, 0) || p == idx::fxOn (1, 1) || p == idx::fxOn (1, 2) || p == idx::fxOn (1, 3);
            if ((withSwitches || ! isSwitch) && a[static_cast<size_t> (p)] != b[static_cast<size_t> (p)])
                return false;
        }
        return true;
    };

    // locked modules stay exactly as they are; only what is included changes, and the report says what changed
    {
        bool lockedOk = true, reportOk = true, effectsKept = true, differs = false;
        for (uint64_t seed = 1; seed <= 200; ++seed)
        {
            RandomizerOptions o;
            o.modules = static_cast<uint32_t> (randomUnit (seed, 5) * static_cast<double> (1u << kNumRandomModules)) & kAllRandomModules;
            o.amount = 0.2f + 0.2f * static_cast<float> (seed % 5);
            o.seed = seed;
            MutateSettings s;
            s.method = seed % 2 == 0 ? MutateMethod::crossover : MutateMethod::swap;
            MutateReport report;
            const auto result = mutate (current, ctx, library, o, s, &report);

            uint32_t changed = 0;
            for (int i = 0; i < kNumParams; ++i)
            {
                if (result[static_cast<size_t> (i)] == current[static_cast<size_t> (i)])
                    continue;

                const int m = owner[static_cast<size_t> (i)];
                lockedOk = lockedOk && m >= 0 && (o.modules & moduleBit (m)) != 0u;
                if (m == rmPattern)   // only the selected pattern (pattern 1)
                    lockedOk = lockedOk && (i - kFirstCellParam) / kPatternBlock == 0;
                if (m >= 0)
                    changed |= moduleBit (m);
            }

            reportOk = reportOk && report.modules == changed && (report.modules & ~o.modules) == 0u && report.usable == 127;
            differs = differs || result != current;

            for (int c = 0; c < 2; ++c)
            {
                bool had = false, has = false;
                for (int fx = 0; fx < 4; ++fx)
                {
                    had = had || current[static_cast<size_t> (idx::fxOn (c, fx))] > 0.5f;
                    has = has || result[static_cast<size_t> (idx::fxOn (c, fx))] > 0.5f;
                }
                effectsKept = effectsKept && (! had || has);
            }
        }
        CHECK (lockedOk && reportOk && effectsKept && differs);
    }

    // MODULE SWAP: a module that changed has exactly the values of the same module of some source, and the modules come from different sources
    {
        bool fromSources = true, several = false;
        int changedSeeds = 0;
        for (uint64_t seed = 1; seed <= 120; ++seed)
        {
            RandomizerOptions o;
            o.modules = kDefaultRandomModules & ~moduleBit (rmPattern);
            o.amount = 0.9f;
            o.seed = seed;
            MutateReport report;
            const auto result = mutate (current, ctx, library, o, {}, &report);
            CHECK (report.partner == -1);
            changedSeeds += result != current ? 1 : 0;

            std::set<size_t> donors;
            for (int m = 0; m < kNumRandomModules; ++m)
            {
                if ((report.modules & moduleBit (m)) == 0u)
                    continue;

                bool found = false;
                for (size_t i = 0; i < library.size(); ++i)
                    if (moduleEquals (result, library[i], m, false))
                    {
                        found = true;
                        donors.insert (i);
                    }
                fromSources = fromSources && found;
            }
            several = several || donors.size() > 3;
        }
        CHECK (fromSources && several && changedSeeds == 120);
    }

    // CROSSOVER: every module that changed comes from one partner; a given partner is used, a partner that is the same sound is not
    {
        bool onePartner = true, givenUsed = true, fallback = true;
        for (uint64_t seed = 1; seed <= 120; ++seed)
        {
            RandomizerOptions o;
            o.modules = kDefaultRandomModules & ~moduleBit (rmPattern);
            o.amount = 0.8f;
            o.seed = seed;
            MutateSettings s;
            s.method = MutateMethod::crossover;

            MutateReport chosen;
            const auto result = mutate (current, ctx, library, o, s, &chosen);
            onePartner = onePartner && chosen.partner >= 0 && chosen.partner < 127;
            for (int m = 0; m < kNumRandomModules && onePartner; ++m)
                if ((chosen.modules & moduleBit (m)) != 0u)
                    onePartner = moduleEquals (result, library[static_cast<size_t> (chosen.partner)], m, false);

            s.partner = 10;
            MutateReport given;
            const auto withPartner = mutate (current, ctx, library, o, s, &given);
            givenUsed = givenUsed && given.partner == 10 && withPartner != current;
            for (int m = 0; m < kNumRandomModules; ++m)
                if ((given.modules & moduleBit (m)) != 0u)
                    givenUsed = givenUsed && moduleEquals (withPartner, library[10], m, false);

            auto withCopy = library;
            withCopy.push_back (current);   // a source that is the current sound has nothing to give
            s.partner = 127;
            MutateReport copy;
            mutate (current, ctx, withCopy, o, s, &copy);
            fallback = fallback && copy.partner >= 0 && copy.partner != 127 && copy.usable == 127;
        }
        CHECK (onePartner && givenUsed && fallback);

        // DIVERGENCE 1 takes every included module from the partner
        RandomizerOptions all;
        all.modules = kDefaultRandomModules & ~moduleBit (rmPattern);
        all.amount = 1.0f;
        all.seed = 3;
        MutateSettings s;
        s.method = MutateMethod::crossover;
        s.partner = 20;
        const auto result = mutate (current, ctx, library, all, s);
        bool every = true;
        for (int m = 0; m < kNumRandomModules; ++m)
            if ((all.modules & moduleBit (m)) != 0u)
                every = every && moduleEquals (result, library[20], m, false);
        CHECK (every);
    }

    // DIVERGENCE 0, nothing included and no source that is a different sound change nothing; a low DIVERGENCE still changes something
    {
        RandomizerOptions o;
        o.seed = 7;
        o.amount = 0.0f;
        MutateReport report;
        CHECK (mutate (current, ctx, library, o, {}, &report) == current && report.modules == 0u);

        o.amount = 1.0f;
        o.modules = 0u;
        CHECK (mutate (current, ctx, library, o, {}) == current);

        o.modules = kDefaultRandomModules;
        CHECK (mutate (current, ctx, {}, o, {}, &report) == current && report.usable == 0);
        CHECK (mutate (current, ctx, { current, current }, o, {}, &report) == current && report.usable == 0 && report.modules == 0u);

        int changed = 0;
        for (uint64_t seed = 1; seed <= 100; ++seed)
        {
            RandomizerOptions low;
            low.modules = kDefaultRandomModules & ~moduleBit (rmPattern);
            low.amount = 0.02f;
            low.seed = seed;
            changed += mutate (current, ctx, library, low, {}) != current ? 1 : 0;
        }
        CHECK (changed >= 98);
    }

    // the same seed makes the same result; other seeds make other results; MUTATE and RANDOMIZE do not share choices
    {
        RandomizerOptions o;
        o.amount = 0.6f;
        o.seed = 99;
        CHECK (mutate (current, ctx, library, o, {}) == mutate (current, ctx, library, o, {}));

        std::set<std::vector<float>> distinct;
        for (uint64_t seed = 1; seed <= 60; ++seed)
        {
            o.seed = seed;
            const auto r = mutate (current, ctx, library, o, {});
            distinct.insert (std::vector<float> (r.begin(), r.end()));
        }
        CHECK (distinct.size() >= 55);
    }

    // PATTERN MUTATION: only the chosen patterns, only inside their length, never silent, ties only on steps, and nearly always a change
    {
        bool outside = true, silent = false, tieOnStep = true;
        int changed = 0;

        for (uint64_t seed = 1; seed <= 150; ++seed)
        {
            RandomizerOptions o;
            o.modules = moduleBit (rmPattern);
            o.amount = 0.2f + 0.2f * static_cast<float> (seed % 5);
            o.patterns = 0b1010u;
            o.selectedPatternOnly = false;
            o.seed = seed;
            MutateReport report;
            const auto result = mutate (current, ctx, library, o, {}, &report);
            changed += result != current ? 1 : 0;

            for (int i = 0; i < kNumParams; ++i)
            {
                if (result[static_cast<size_t> (i)] == current[static_cast<size_t> (i)])
                    continue;

                const int pattern = (i - kFirstCellParam) / kPatternBlock + 1;
                const int cell = (i - kFirstCellParam) % kPatternBlock;                  // 0..31 steps, 32..63 ties
                outside = outside && isCellParameter (i) && (pattern == 2 || pattern == 4) && cell % kMaxSteps < 16;   // the 16 steps of 4/4 at 1/16
            }

            for (int p = 2; p <= 4; p += 2)
            {
                int on = 0;
                for (int n = 1; n <= 16; ++n)
                {
                    const bool step = result[static_cast<size_t> (idx::patternStep (p, n))] > 0.5f;
                    on += step ? 1 : 0;
                    tieOnStep = tieOnStep && (step || result[static_cast<size_t> (idx::patternTie (p, n))] < 0.5f || current[static_cast<size_t> (idx::patternTie (p, n))] > 0.5f);
                }
                silent = silent || on == 0;
            }
        }
        CHECK (outside && ! silent && tieOnStep && changed >= 140);

        // a pattern with one step is never made silent
        auto sparse = current;
        for (int n = 1; n <= kMaxSteps; ++n)
        {
            sparse[static_cast<size_t> (idx::patternStep (1, n))] = n == 5 ? 1.0f : 0.0f;
            sparse[static_cast<size_t> (idx::patternTie (1, n))] = 0.0f;
        }
        bool alive = true;
        for (uint64_t seed = 1; seed <= 150; ++seed)
        {
            RandomizerOptions o;
            o.modules = moduleBit (rmPattern);
            o.amount = 1.0f;
            o.seed = seed;
            const auto result = mutate (sparse, ctx, library, o, {});
            int on = 0;
            for (int n = 1; n <= 16; ++n)
                on += result[static_cast<size_t> (idx::patternStep (1, n))] > 0.5f ? 1 : 0;
            alive = alive && on >= 1;
        }
        CHECK (alive);

        // another preset's pattern: only from a preset that means the same rhythm (the same step size, feel and length)
        auto sameRhythm = current, otherRhythm = current;
        for (int n = 1; n <= kMaxSteps; ++n)
        {
            const float on = n <= 16 && n % 2 == 1 ? 1.0f : 0.0f;
            sameRhythm[static_cast<size_t> (idx::patternStep (1, n))] = on;
            sameRhythm[static_cast<size_t> (idx::patternTie (1, n))] = 0.0f;
            otherRhythm[static_cast<size_t> (idx::patternStep (1, n))] = on;
            otherRhythm[static_cast<size_t> (idx::patternTie (1, n))] = 0.0f;
        }
        otherRhythm[static_cast<size_t> (idx::stepSize)] = encodeStepSize (StepSize::eighth);   // the same cells mean another rhythm

        const auto pattern1Of = [] (const RandomizerValues& v)
        {
            std::vector<float> cells;
            for (int n = 1; n <= kMaxSteps; ++n)
            {
                cells.push_back (v[static_cast<size_t> (idx::patternStep (1, n))]);
                cells.push_back (v[static_cast<size_t> (idx::patternTie (1, n))]);
            }
            return cells;
        };

        int taken = 0, takenOther = 0;
        auto sparsePattern = current;
        for (int n = 1; n <= kMaxSteps; ++n)
        {
            sparsePattern[static_cast<size_t> (idx::patternStep (1, n))] = n == 3 ? 1.0f : 0.0f;
            sparsePattern[static_cast<size_t> (idx::patternTie (1, n))] = 0.0f;
        }
        for (uint64_t seed = 1; seed <= 300; ++seed)
        {
            RandomizerOptions o;
            o.modules = moduleBit (rmPattern);
            o.amount = 0.3f;
            o.seed = seed;
            taken += pattern1Of (mutate (sparsePattern, ctx, { sameRhythm }, o, {})) == pattern1Of (sameRhythm) ? 1 : 0;
            takenOther += pattern1Of (mutate (sparsePattern, ctx, { otherRhythm }, o, {})) == pattern1Of (otherRhythm) ? 1 : 0;
        }
        CHECK (taken >= 30 && takenOther == 0);
    }

    // the names of the undo steps
    {
        RandomizerOptions o;
        CHECK (std::string (mutateUndoName (o)) == "Mutate");
        o.modules = moduleBit (rmGate) | moduleBit (randomModule (0, rcDelay));
        CHECK (std::string (mutateUndoName (o)) == "Mutate sound");
        o.modules = moduleBit (rmPattern);
        CHECK (std::string (mutateUndoName (o)) == "Mutate pattern");
        o.modules = moduleBit (randomModule (1, rcFilter)) | moduleBit (randomModule (0, rcEq));
        CHECK (std::string (mutateUndoName (o)) == "Mutate effects");
    }
}

// ---- Mutate in the plug-in: sources from the library, one undo step, the preset stays (0.39.0) -------------------------------------------
void testMutateInPlugin (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    CHECK (proc.loadPreset ({ "Starter", "Tight Chop" }));
    const auto loaded = proc.getActivePreset();
    const auto snapshot = [&proc]
    {
        std::array<float, ug::kNumParams> values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = getParam (proc, i);
        return values;
    };
    const auto before = snapshot();

    // what the library offers: every other preset (of the bank, or of a category) that is a different sound
    const auto offered = [&] (bool bankOnly, const juce::String& category)
    {
        int count = 0;
        for (const auto& bank : ug::PresetLibrary::scan())
            for (const auto& preset : bank.presets)
                if (! (preset.ref == loaded) && preset.values != before && (! bankOnly || bank.name.equalsIgnoreCase (loaded.bank))
                    && (category.isEmpty() || preset.meta.category.equalsIgnoreCase (category)))
                    ++count;
        return count;
    };

    ug::RandomizerOptions o;
    o.seed = 321;
    o.amount = 0.8f;
    const auto steps = proc.undoHistory.getUndoNames().size();
    const auto outcome = proc.mutate (o, {});

    CHECK (outcome.status == UltraGateAudioProcessor::MutateOutcome::Status::done && outcome.seed == 321u && outcome.sources == offered (false, {}) && outcome.sources > 1);
    const auto after = snapshot();
    CHECK (after != before && outcome.modules != 0u && proc.undoHistory.getUndoNames().size() == steps + 1 && proc.undoHistory.getUndoNames()[0] == "Mutate");
    CHECK (proc.getActivePreset() == loaded && proc.isProgramModified());

    // undo, and the same seed makes the same result again
    CHECK (proc.undoHistory.undo() && snapshot() == before && ! proc.isProgramModified());
    CHECK (proc.mutate (o, {}).status == UltraGateAudioProcessor::MutateOutcome::Status::done && snapshot() == after);
    CHECK (proc.undoHistory.undo() && proc.undoHistory.redo() && snapshot() == after);
    CHECK (proc.undoHistory.undo());

    // a seed is made when there is none
    ug::RandomizerOptions fresh;
    const auto a = proc.mutate (fresh, {}), b = proc.mutate (fresh, {});
    CHECK (a.seed != 0u && b.seed != 0u && a.seed != b.seed);
    CHECK (proc.undoHistory.undo() && proc.undoHistory.undo() && snapshot() == before);

    // THIS BANK and the categories limit the sources
    ug::MutateSettings bankOnly;
    bankOnly.scope = ug::MutateScope::bank;
    CHECK (proc.mutate (o, bankOnly).sources == offered (true, {}));
    CHECK (proc.undoHistory.undo());

    juce::String category;   // a category that some preset other than this one has
    for (const auto& bank : ug::PresetLibrary::scan())
        for (const auto& preset : bank.presets)
            if (category.isEmpty() && ! (preset.ref == loaded) && preset.meta.category.isNotEmpty() && ug::PresetLibrary::categories().contains (preset.meta.category))
                category = preset.meta.category;

    if (category.isNotEmpty())
    {
        ug::RandomizerOptions styled = o;
        styled.styles = 1u << ug::PresetLibrary::categories().indexOf (category);
        const auto limited = proc.mutate (styled, {});
        CHECK (limited.sources == offered (false, category) && limited.sources < outcome.sources);
        CHECK (proc.undoHistory.undo());
    }

    juce::String emptyCategory;   // a category that no preset has: nothing to take from, nothing recorded
    for (const auto& name : ug::PresetLibrary::categories())
        if (emptyCategory.isEmpty() && offered (false, name) == 0)
            emptyCategory = name;

    if (emptyCategory.isNotEmpty())
    {
        ug::RandomizerOptions none = o;
        none.styles = 1u << ug::PresetLibrary::categories().indexOf (emptyCategory);
        const auto count = proc.undoHistory.getUndoNames().size();
        CHECK (proc.mutate (none, {}).status == UltraGateAudioProcessor::MutateOutcome::Status::noSources && proc.undoHistory.getUndoNames().size() == count && snapshot() == before);
    }

    // CROSSOVER with a partner: the modules come from it (even when it is not of the chosen category), and its name is reported
    // a partner that has something different to give in the modules that are included
    const auto differsInModules = [&before] (const ug::RandomizerValues& values)
    {
        for (int m = 0; m < ug::kNumRandomModules; ++m)
            if ((ug::kDefaultRandomModules & ug::moduleBit (m)) != 0u && m != ug::rmPattern)
                for (const int p : ug::moduleParameters (m))
                    if (values[static_cast<size_t> (p)] != before[static_cast<size_t> (p)])
                        return true;
        return false;
    };

    ug::PresetRef partner;
    ug::PresetInfo partnerInfo;
    for (const auto& bank : ug::PresetLibrary::scan())
        for (const auto& preset : bank.presets)
            if (! partner.isValid() && ! (preset.ref == loaded) && differsInModules (preset.values))
            {
                partner = preset.ref;
                partnerInfo = preset;
            }

    CHECK (partner.isValid());
    ug::MutateSettings crossover;
    crossover.method = ug::MutateMethod::crossover;
    ug::RandomizerOptions all = o;
    all.modules = ug::kDefaultRandomModules & ~ug::moduleBit (ug::rmPattern);
    all.amount = 1.0f;
    const auto crossed = proc.mutate (all, crossover, &partner);
    CHECK (crossed.status == UltraGateAudioProcessor::MutateOutcome::Status::done && crossed.partner == partner.name);

    bool fromPartner = true;
    for (int m = 0; m < ug::kNumRandomModules; ++m)
        if ((crossed.modules & ug::moduleBit (m)) != 0u)
            for (const int p : ug::moduleParameters (m))
                if (p != ug::idx::fxOn (0, 0) && p != ug::idx::fxOn (0, 1) && p != ug::idx::fxOn (0, 2) && p != ug::idx::fxOn (0, 3)
                    && p != ug::idx::fxOn (1, 0) && p != ug::idx::fxOn (1, 1) && p != ug::idx::fxOn (1, 2) && p != ug::idx::fxOn (1, 3))
                    fromPartner = fromPartner && std::abs (getParam (proc, p) - partnerInfo.values[static_cast<size_t> (p)]) < 1.0e-4f;
    CHECK (fromPartner);
    CHECK (proc.undoHistory.undo());

    ug::RandomizerOptions otherCategory = all;
    otherCategory.styles = 1u << ((ug::PresetLibrary::categories().indexOf (partnerInfo.meta.category) + 1) % ug::kNumStyles);
    const auto elsewhere = proc.mutate (otherCategory, crossover, &partner);
    CHECK (elsewhere.status == UltraGateAudioProcessor::MutateOutcome::Status::done && elsewhere.partner == partner.name);
    CHECK (proc.undoHistory.undo());

    // a bank that holds only the loaded preset has nothing to give (THIS BANK), and nothing is recorded
    ug::PresetMeta meta;
    meta.category = "Other";
    CHECK (ug::PresetLibrary::createBank ("Solo") && ug::PresetLibrary::save ({ "Solo", "Only" }, before, &meta));
    CHECK (proc.loadPreset ({ "Solo", "Only" }));
    const auto count = proc.undoHistory.getUndoNames().size();
    CHECK (proc.mutate (o, bankOnly).status == UltraGateAudioProcessor::MutateOutcome::Status::noSources && proc.undoHistory.getUndoNames().size() == count);
    CHECK (ug::PresetLibrary::deleteBank ("Solo"));
}

// ---- the Randomizer's settings (0.36.0) ----------------------------------------------------------------------------------------------
void testRandomizerSettings (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ug_randomizer_settings_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (file);

    CHECK (ug::Settings::randomizer() == ug::RandomizerOptions() && ! file.loadFileAsString().contains ("Randomizer"));

    ug::RandomizerOptions o;
    o.modules = ug::moduleBit (ug::rmGate) | ug::moduleBit (ug::randomModule (1, ug::rcMod));
    o.changeTypes = true;
    o.amount = 0.4f;
    o.reach = ug::Reach::wide;
    o.styles = (1u << 5) | (1u << 6);
    o.combine = ug::Combine::widen;
    o.patterns = 0b0110;
    o.selectedPatternOnly = false;
    o.density = 0.3f;
    o.accent = 0.9f;
    o.ties = 0.1f;
    o.euclidean = true;
    o.learn = true;
    o.seed = 123;   // not kept
    ug::Settings::setRandomizer (o);
    ug::Settings::setFileOverride (file);   // read back from the file

    auto expected = o;
    expected.seed = 0;
    CHECK (ug::Settings::randomizer() == expected);

    // a damaged file is repaired to valid values
    file.replaceWithText ("<UltraGateSettings><Randomizer modules=\"-1\" amount=\"7\" reach=\"5\" styles=\"-1\" combine=\"9\" patterns=\"99\" density=\"4\" ties=\"-3\" accent=\"nan\"/></UltraGateSettings>");
    ug::Settings::setFileOverride (file);
    const auto repaired = ug::Settings::randomizer();
    CHECK ((repaired.modules & ~ug::kAllRandomModules) == 0u && repaired.amount == 1.0f && repaired.reach == ug::Reach::typical
           && repaired.styles < (1u << ug::kNumStyles) && repaired.patterns <= 15u && repaired.density == 1.0f && repaired.ties == -1.0f
           && repaired.accent >= 0.0f && repaired.accent <= 1.0f && static_cast<int> (repaired.combine) >= 0 && static_cast<int> (repaired.combine) <= 2);

    ug::Settings::setRandomizer ({});
    CHECK (! file.loadFileAsString().contains ("Randomizer"));   // the defaults are not written
    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);
}

// ---- the mode (RANDOMIZE or MUTATE) is kept per user, only when it is not the default; the module list for messages (0.39.0) ------------
void testRandomizerModeSetting (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ug_generator_settings_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (file);

    const auto defaults = ug::Settings::generator();
    CHECK (! defaults.mutate && defaults.method == ug::MutateMethod::swap && defaults.scope == ug::MutateScope::library && ! file.loadFileAsString().contains ("Mutate"));

    ug::Settings::Generator g;
    g.mutate = true;
    g.method = ug::MutateMethod::crossover;
    g.scope = ug::MutateScope::bank;
    ug::Settings::setGenerator (g);
    ug::Settings::setFileOverride (file);   // read back from the file
    const auto back = ug::Settings::generator();
    CHECK (back.mutate && back.method == ug::MutateMethod::crossover && back.scope == ug::MutateScope::bank);

    file.replaceWithText ("<UltraGateSettings><Mutate on=\"7\" method=\"9\" scope=\"-4\"/></UltraGateSettings>");   // a damaged file gives valid values
    ug::Settings::setFileOverride (file);
    const auto repaired = ug::Settings::generator();
    CHECK ((repaired.method == ug::MutateMethod::swap || repaired.method == ug::MutateMethod::crossover) && (repaired.scope == ug::MutateScope::bank || repaired.scope == ug::MutateScope::library));

    ug::Settings::setGenerator ({});
    CHECK (! file.loadFileAsString().contains ("Mutate"));   // the defaults are not written
    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);

    CHECK (ug::describeModules (ug::moduleBit (ug::rmGate) | ug::moduleBit (ug::randomModule (0, ug::rcDelay)) | ug::moduleBit (ug::rmPattern)) == "Envelope, Pattern, Ch1 Delay");
    CHECK (ug::describeModules (0u).isEmpty() && ug::describeModules (ug::kAllRandomModules).endsWith ("and 12 more") && ug::describeModules (ug::kAllRandomModules).startsWith ("Envelope, Pattern, Mode, Routing"));
}

} // namespace

void runRandomizerTests (const TestEnv& env)
{
    testRandomizerEngine (env);
    testRandomizerInPlugin (env);
    testMutateEngine (env);
    testMutateInPlugin (env);
    testRandomizerSettings (env);
    testRandomizerModeSetting (env);
}
} // namespace ugtest

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "Mutator.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "PatternLayout.h"

namespace ug
{
namespace
{
    float clamp01 (float v) noexcept { return std::min (1.0f, std::max (0.0f, v)); }

    // Mutate and the Randomizer must not make the same choices from the same seed.
    constexpr uint64_t kSalt = 0x4D75746174650001ull;

    std::vector<int> buildModuleParameters (int module)
    {
        std::vector<int> list;

        switch (module)
        {
            case rmGate:        list = { idx::attack, idx::decay, idx::shuffle }; break;
            case rmPattern:     break;
            case rmPatternMode: list = { idx::patternMode, idx::disableAutoSwitch }; break;
            case rmRouting:     list = { idx::routing }; break;
            case rmTiming:      list = { idx::stepSize, idx::stepFeel, idx::lengthMode, idx::patternLength, idx::barFit }; break;
            case rmLevels:      list = { idx::gateGain, idx::chain (0, idx::chanGain), idx::chain (1, idx::chanGain) }; break;
            default:
            {
                const int c = (module - rmFirstChannel) / rcCount, part = (module - rmFirstChannel) % rcCount;
                const auto slot = [c] (int offset) { return idx::chain (c, offset); };

                switch (part)
                {
                    case rcDelay:   list = { idx::fxOn (c, idx::fxDelay), slot (idx::syncFactor), slot (idx::delayMode), slot (idx::delayTime),
                                             slot (idx::delayFeedback), slot (idx::delayVolume) }; break;
                    case rcFilter:  list = { idx::fxOn (c, idx::fxFilter), slot (idx::filterType), slot (idx::filterCutoff), slot (idx::filterReso),
                                             slot (idx::filterLfo) }; break;
                    case rcMod:     list = { idx::fxOn (c, idx::fxMod), slot (idx::modType), slot (idx::modRate), slot (idx::modDepth), slot (idx::modWidth) }; break;
                    case rcEq:      list = { idx::fxOn (c, idx::fxEq), slot (idx::eqBass), slot (idx::eqMid), slot (idx::eqTreble), slot (idx::eqDrive) }; break;
                    default:        list = { slot (idx::chanPan), slot (idx::chanLfoPan), slot (idx::chanLfoMode), slot (idx::chanLfoRate) }; break;
                }
                break;
            }
        }

        return list;
    }

    bool sameModule (const RandomizerValues& a, const RandomizerValues& b, int module)
    {
        for (const int p : moduleParameters (module))
            if (a[static_cast<size_t> (p)] != b[static_cast<size_t> (p)])
                return false;

        return true;
    }

    bool sameTiming (const RandomizerValues& a, const RandomizerValues& b)
    {
        return sameModule (a, b, rmTiming);
    }

    /** The same sound: every value but the macros, which are a way to play it and not part of it (a source that differs only in its macros has nothing to give). */
    bool sameSound (const RandomizerValues& a, const RandomizerValues& b)
    {
        for (int i = 0; i < kFirstMacroParam; ++i)
            if (a[static_cast<size_t> (i)] != b[static_cast<size_t> (i)])
                return false;

        return true;
    }
}

const std::vector<int>& moduleParameters (int module)
{
    static const std::array<std::vector<int>, kNumRandomModules> table = []
    {
        std::array<std::vector<int>, kNumRandomModules> t;
        for (int m = 0; m < kNumRandomModules; ++m)
            t[static_cast<size_t> (m)] = buildModuleParameters (m);
        return t;
    }();

    static const std::vector<int> none;
    return module >= 0 && module < kNumRandomModules ? table[static_cast<size_t> (module)] : none;
}

const char* mutateUndoName (const RandomizerOptions& o) noexcept
{
    constexpr uint32_t channelModules = kAllRandomModules & ~((1u << rmFirstChannel) - 1u);
    const bool pattern = (o.modules & moduleBit (rmPattern)) != 0u;

    if ((o.modules & ~channelModules) == 0u)
        return "Mutate effects";

    if (pattern && (o.modules & ~moduleBit (rmPattern)) == 0u)
        return "Mutate pattern";

    return pattern ? "Mutate" : "Mutate sound";
}

namespace
{
/** What one call of mutate works on: the sound being changed, the sources that have something to give, the result so far and the random numbers (each a
    hash of the seed, the module and what it is for). */
struct Mutation
{
    const RandomizerValues& current;
    const std::vector<RandomizerValues>& sources;
    const RandomizerOptions& options;
    std::vector<size_t> usable;       // the sources that are a different sound from `current`
    float divergence = 0.0f;
    RandomizerValues v;               // the result so far

    double unit (int module, int k) const { return randomUnit (options.seed + kSalt, static_cast<uint64_t> (module) * 4096u + static_cast<uint64_t> (k)); }
    size_t pickUsable (double u) const { return usable[std::min (usable.size() - 1, static_cast<size_t> (u * static_cast<double> (usable.size())))]; }
};

/** MODULE SWAP / CROSSOVER: every module that has something different to give is replaced when its roll is under the divergence, by a source of its own
    or (CROSSOVER) by the one partner. At least one module is always replaced when any could be. */
void swapModules (Mutation& m, uint32_t modules, int partner)
{
    struct Candidate { int module; int donor; double roll; };
    std::vector<Candidate> candidates;

    for (int module = 0; module < kNumRandomModules; ++module)
    {
        if ((modules & moduleBit (module)) == 0u || module == rmPattern)
            continue;

        int donor = -1;

        if (partner >= 0)
        {
            if (! sameModule (m.sources[static_cast<size_t> (partner)], m.current, module))
                donor = partner;
        }
        else
        {
            for (int attempt = 0; attempt < 8 && donor < 0; ++attempt)   // a source that has something different to give
            {
                const auto candidate = m.pickUsable (m.unit (module, 10 + attempt));
                if (! sameModule (m.sources[candidate], m.current, module))
                    donor = static_cast<int> (candidate);
            }
        }

        if (donor >= 0)
            candidates.push_back ({ module, donor, m.unit (module, 1) });
    }

    bool any = false;
    for (const auto& c : candidates)
        any = any || c.roll < static_cast<double> (m.divergence);

    if (! any && ! candidates.empty())   // a mutation always changes something: the module that was nearest to being chosen
    {
        const auto nearest = std::min_element (candidates.begin(), candidates.end(), [] (const Candidate& a, const Candidate& b) { return a.roll < b.roll; });
        nearest->roll = -1.0;
    }

    for (const auto& c : candidates)
        if (c.roll < static_cast<double> (m.divergence))
            for (const int p : moduleParameters (c.module))
                m.v[static_cast<size_t> (p)] = m.sources[static_cast<size_t> (c.donor)][static_cast<size_t> (p)];
}

/** A channel that had an effect on keeps at least one on. */
void keepAnEffectOn (Mutation& m)
{
    for (int c = 0; c < 2; ++c)
    {
        bool hadOne = false, hasOne = false;
        for (int fx = 0; fx < 4; ++fx)
        {
            hadOne = hadOne || m.current[static_cast<size_t> (idx::fxOn (c, fx))] > 0.5f;
            hasOne = hasOne || m.v[static_cast<size_t> (idx::fxOn (c, fx))] > 0.5f;
        }

        if (hadOne && ! hasOne)
            for (int fx = 0; fx < 4; ++fx)
                if (m.current[static_cast<size_t> (idx::fxOn (c, fx))] > 0.5f)
                    m.v[static_cast<size_t> (idx::fxOn (c, fx))] = 1.0f;
    }
}

/** The steps and ties of one pattern inside its length, while the pattern is being changed. */
struct PatternBits
{
    std::array<bool, kMaxSteps> steps {}, ties {};
    int n = 1;

    int countOn() const
    {
        int on = 0;
        for (int i = 0; i < n; ++i)
            on += steps[static_cast<size_t> (i)] ? 1 : 0;
        return on;
    }
};

PatternBits readPattern (const RandomizerValues& v, int p, int n)
{
    PatternBits bits;
    bits.n = n;

    for (int i = 0; i < n; ++i)
    {
        bits.steps[static_cast<size_t> (i)] = v[static_cast<size_t> (idx::patternStep (p, i + 1))] > 0.5f;
        bits.ties[static_cast<size_t> (i)] = v[static_cast<size_t> (idx::patternTie (p, i + 1))] > 0.5f;
    }

    return bits;
}

/** The random number for one operation on pattern `p`: `slot` says what it is for. */
double patternKey (const Mutation& m, int p, int op, int slot) { return m.unit (rmPattern, 1000 + p * 400 + op * 40 + slot); }

/** Flips a few steps (the divergence says how many), and now and then a tie. */
void flipSteps (const Mutation& m, PatternBits& bits, int p, int op)
{
    const int n = bits.n;
    const int flips = std::max (1, static_cast<int> (std::lround (static_cast<double> (m.divergence) * 0.35 * n)));
    for (int j = 0; j < flips; ++j)
    {
        const int i = std::min (n - 1, static_cast<int> (patternKey (m, p, op, 2 + j) * n));
        bits.steps[static_cast<size_t> (i)] = ! bits.steps[static_cast<size_t> (i)];
    }

    if (patternKey (m, p, op, 1) < 0.25 && bits.countOn() > 0)   // now and then a tie changes too
    {
        const int i = std::min (n - 1, static_cast<int> (patternKey (m, p, op, 38) * n));
        if (bits.steps[static_cast<size_t> (i)])
            bits.ties[static_cast<size_t> (i)] = ! bits.ties[static_cast<size_t> (i)];
    }
}

/** Moves the whole pattern along by a number of steps. */
void rotateSteps (const Mutation& m, PatternBits& bits, int p, int op)
{
    const int n = bits.n;
    const int by = 1 + std::min (n - 2, static_cast<int> (patternKey (m, p, op, 1) * (n - 1)));
    auto movedSteps = bits.steps, movedTies = bits.ties;
    for (int i = 0; i < n; ++i)
    {
        movedSteps[static_cast<size_t> ((i + by) % n)] = bits.steps[static_cast<size_t> (i)];
        movedTies[static_cast<size_t> ((i + by) % n)] = bits.ties[static_cast<size_t> (i)];
    }
    bits.steps = movedSteps;
    bits.ties = movedTies;
}

/** Half the steps (every second one). */
void thinSteps (PatternBits& bits)
{
    int seen = 0;
    for (int i = 0; i < bits.n; ++i)
        if (bits.steps[static_cast<size_t> (i)] && (seen++ % 2) == 1)
            bits.steps[static_cast<size_t> (i)] = false;
}

/** More steps, mostly next to the ones there are. */
void fillSteps (const Mutation& m, PatternBits& bits, int p, int op)
{
    const int n = bits.n;
    const auto before = bits.steps;
    for (int i = 0; i < n; ++i)
        if (! before[static_cast<size_t> (i)])
        {
            const bool near = before[static_cast<size_t> ((i + n - 1) % n)] || before[static_cast<size_t> ((i + 1) % n)];
            if (patternKey (m, p, op, 1 + (i % 36)) < (near ? 0.5 : 0.15))
                bits.steps[static_cast<size_t> (i)] = true;
        }
}

/** Another preset's pattern: all of its steps and ties are taken over (into the result and into `bits`). */
void takeDonorPattern (Mutation& m, PatternBits& bits, int p, int op, const std::vector<size_t>& donors)
{
    const auto& donor = m.sources[donors[std::min (donors.size() - 1, static_cast<size_t> (patternKey (m, p, op, 1) * static_cast<double> (donors.size())))]];
    for (int k = 1; k <= kMaxSteps; ++k)
    {
        m.v[static_cast<size_t> (idx::patternStep (p, k))] = donor[static_cast<size_t> (idx::patternStep (p, k))];
        m.v[static_cast<size_t> (idx::patternTie (p, k))] = donor[static_cast<size_t> (idx::patternTie (p, k))];
    }

    bits = readPattern (m.v, p, bits.n);
}

/** One operation on a pattern: a flip is the likeliest, then a swap with another preset's pattern, a rotation, a thinning and a filling. */
void changePattern (Mutation& m, PatternBits& bits, int p, int op)
{
    const int n = bits.n;

    // another preset's pattern is only possible where it means the same rhythm (the same step size, feel and length)
    std::vector<size_t> donors;
    for (const size_t i : m.usable)
    {
        if (! sameTiming (m.sources[i], m.v))
            continue;

        for (int k = 1; k <= n; ++k)
            if (m.sources[i][static_cast<size_t> (idx::patternStep (p, k))] > 0.5f)
            {
                donors.push_back (i);
                break;
            }
    }

    const double u = patternKey (m, p, op, 0);
    const double wSwap = donors.empty() ? 0.0 : 0.25, wThin = bits.countOn() >= 4 ? 0.10 : 0.0, wRotate = n > 1 ? 0.15 : 0.0, wFill = 0.10, wFlip = 0.40;
    double pick = u * (wSwap + wThin + wRotate + wFill + wFlip);

    if ((pick -= wFlip) < 0.0)
        flipSteps (m, bits, p, op);
    else if ((pick -= wRotate) < 0.0)
        rotateSteps (m, bits, p, op);
    else if ((pick -= wThin) < 0.0)
        thinSteps (bits);
    else if ((pick -= wFill) < 0.0)
        fillSteps (m, bits, p, op);
    else if (! donors.empty())
        takeDonorPattern (m, bits, p, op, donors);
}

/** PATTERN MUTATION: the chosen patterns change inside their length (more operations the higher the divergence), are never silent, and have ties only on steps. */
void mutatePatterns (Mutation& m, const RandomizerContext& context)
{
    const auto& v = m.v;
    const bool autoLength = v[static_cast<size_t> (idx::lengthMode)] < 0.5f;
    const int length = decodePatternLength (v[static_cast<size_t> (idx::patternLength)]);
    const double stepQuarters = stepLengthInQuarters (decodeStepSize (v[static_cast<size_t> (idx::stepSize)]), decodeStepFeel (v[static_cast<size_t> (idx::stepFeel)]));
    const auto layout = computePatternLayout (autoLength, length, stepQuarters, context.barQuarters, v[static_cast<size_t> (idx::barFit)] > 0.5f);
    const int n = std::max (1, std::min (kMaxSteps, layout.steps));
    const int operations = 1 + (m.divergence > 0.4f ? 1 : 0) + (m.divergence > 0.8f ? 1 : 0);

    for (int p = 1; p <= kNumPatterns; ++p)
    {
        const bool chosen = m.options.selectedPatternOnly ? p == std::max (1, std::min (kNumPatterns, context.selectedPattern))
                                                          : ((m.options.patterns >> (p - 1)) & 1u) != 0u;
        if (! chosen)
            continue;

        auto bits = readPattern (m.v, p, n);

        for (int op = 0; op < operations; ++op)
            changePattern (m, bits, p, op);

        if (bits.countOn() == 0)   // never a silent pattern
            bits.steps[static_cast<size_t> (std::min (n - 1, static_cast<int> (patternKey (m, p, 0, 39) * n)))] = true;

        for (int i = 0; i < n; ++i)
        {
            m.v[static_cast<size_t> (idx::patternStep (p, i + 1))] = bits.steps[static_cast<size_t> (i)] ? 1.0f : 0.0f;
            m.v[static_cast<size_t> (idx::patternTie (p, i + 1))] = bits.steps[static_cast<size_t> (i)] && bits.ties[static_cast<size_t> (i)] ? 1.0f : 0.0f;   // ties sit on steps
        }
    }
}
}

RandomizerValues mutate (const RandomizerValues& current, const RandomizerContext& context, const std::vector<RandomizerValues>& sources,
                         const RandomizerOptions& o, const MutateSettings& s, MutateReport* report)
{
    MutateReport local;
    auto& rep = report != nullptr ? *report : local;
    rep = {};

    const float divergence = clamp01 (o.amount);
    const uint32_t modules = o.modules & kAllRandomModules;

    // the sources that are a different sound from this one (a copy of it has nothing to give)
    std::vector<size_t> usable;
    for (size_t i = 0; i < sources.size(); ++i)
        if (! sameSound (sources[i], current))
            usable.push_back (i);

    rep.usable = static_cast<int> (usable.size());

    if (usable.empty() || divergence <= 0.0f || modules == 0u)
        return current;

    Mutation m { current, sources, o, std::move (usable), divergence, current };

    // CROSSOVER: one partner for every module
    int partner = -1;
    if (s.method == MutateMethod::crossover)
    {
        const bool given = s.partner >= 0 && s.partner < static_cast<int> (sources.size()) && ! sameSound (sources[static_cast<size_t> (s.partner)], current);
        partner = given ? s.partner : static_cast<int> (m.pickUsable (m.unit (kNumRandomModules, 0)));
        rep.partner = partner;
    }

    swapModules (m, modules, partner);
    keepAnEffectOn (m);

    if ((modules & moduleBit (rmPattern)) != 0u)
        mutatePatterns (m, context);

    const auto& v = m.v;

    // what changed, module by module
    for (int module = 0; module < kNumRandomModules; ++module)
        if (module != rmPattern && ! sameModule (v, current, module))
            rep.modules |= moduleBit (module);

    for (int p = 1; p <= kNumPatterns && (rep.modules & moduleBit (rmPattern)) == 0u; ++p)
        for (int k = 1; k <= kMaxSteps; ++k)
            if (v[static_cast<size_t> (idx::patternStep (p, k))] != current[static_cast<size_t> (idx::patternStep (p, k))]
                || v[static_cast<size_t> (idx::patternTie (p, k))] != current[static_cast<size_t> (idx::patternTie (p, k))])
            {
                rep.modules |= moduleBit (rmPattern);
                break;
            }

    return v;
}
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "ModuleSummary.h"

#include <algorithm>

#include "PatternLayout.h"

namespace ug
{
namespace
{
    float at (const RandomizerValues& v, int index) { return v[static_cast<size_t> (index)]; }
}

ModuleSummary describeModule (const RandomizerValues& v, int module)
{
    ModuleSummary s;

    switch (module)
    {
        case rmGate:
            s.name = "Envelope";
            s.state = "A " + juce::String (at (v, idx::attack), 2) + "  D " + juce::String (2.0f * at (v, idx::decay), 2);
            return s;

        case rmPatternMode:
            s.name = "Mode";
            s.state = formatParameterValue (idx::patternMode, at (v, idx::patternMode));
            return s;

        case rmRouting:
            s.name = "Routing";
            s.state = formatParameterValue (idx::routing, at (v, idx::routing));
            return s;

        case rmTiming:
            s.name = "Timing";
            s.state = formatParameterValue (idx::stepSize, at (v, idx::stepSize)) + (at (v, idx::lengthMode) > 0.5f ? " free" : " auto");
            return s;

        case rmLevels:
            s.name = "Levels";
            s.state = "gate " + formatParameterValue (idx::gateGain, at (v, idx::gateGain));
            return s;

        default:
            break;
    }

    if (module < rmFirstChannel || module >= kNumRandomModules)
        return s;

    const int c = (module - rmFirstChannel) / rcCount, part = (module - rmFirstChannel) % rcCount;
    const auto slot = [c] (int offset) { return idx::chain (c, offset); };
    const auto on = [&] (int fx) { return at (v, idx::fxOn (c, fx)) > 0.5f; };

    switch (part)
    {
        case rcDelay:
            s.name = "Delay";
            s.active = on (idx::fxDelay);
            s.state = ! s.active ? juce::String ("off")
                                 : (at (v, slot (idx::delayMode)) < 0.5f ? "sync " + beatLabel (at (v, slot (idx::delayTime))) : juce::String (at (v, slot (idx::delayTime)), 2) + " s");
            break;

        case rcFilter:
            s.name = "Filter";
            s.active = on (idx::fxFilter);
            s.state = s.active ? formatParameterValue (slot (idx::filterType), at (v, slot (idx::filterType))) : juce::String ("off");
            break;

        case rcMod:
            s.name = "Mod";
            s.active = on (idx::fxMod);
            s.state = s.active ? formatParameterValue (slot (idx::modType), at (v, slot (idx::modType))) : juce::String ("off");
            break;

        case rcEq:
            s.name = "EQ";
            s.active = on (idx::fxEq);
            s.state = ! s.active ? juce::String ("off") : (at (v, slot (idx::eqDrive)) > 0.02f ? juce::String ("drive") : juce::String ("on"));
            break;

        default:
            s.name = "LFO";
            s.state = at (v, slot (idx::chanLfoMode)) < 0.5f ? barsLabel (at (v, slot (idx::chanLfoRate))) : juce::String ("free");
            break;
    }

    return s;
}

ModuleSummary describePattern (const RandomizerValues& v, const RandomizerContext& context, int pattern)
{
    const bool autoLength = at (v, idx::lengthMode) < 0.5f;
    const int length = decodePatternLength (at (v, idx::patternLength));
    const double stepQuarters = stepLengthInQuarters (decodeStepSize (at (v, idx::stepSize)), decodeStepFeel (at (v, idx::stepFeel)));
    const auto layout = computePatternLayout (autoLength, length, stepQuarters, context.barQuarters, at (v, idx::barFit) > 0.5f);
    const int n = std::max (1, std::min (kMaxSteps, layout.steps));

    int on = 0;
    for (int i = 1; i <= n; ++i)
        on += at (v, idx::patternStep (pattern, i)) > 0.5f ? 1 : 0;

    ModuleSummary s;
    s.name = "Pattern " + juce::String (pattern);
    s.state = juce::String (on) + (on == 1 ? " step" : " steps");
    return s;
}

juce::String describeModules (uint32_t modules)
{
    static const char* const general[rmFirstChannel] = { "Envelope", "Pattern", "Mode", "Routing", "Timing", "Levels" };
    static const char* const parts[rcCount] = { "Delay", "Filter", "Mod", "EQ", "LFO" };

    juce::StringArray names;
    for (int m = 0; m < kNumRandomModules; ++m)
        if ((modules & moduleBit (m)) != 0u)
            names.add (m < rmFirstChannel ? juce::String (general[m])
                                          : "Ch" + juce::String ((m - rmFirstChannel) / rcCount + 1) + " " + parts[(m - rmFirstChannel) % rcCount]);

    if (names.size() <= 4)
        return names.joinIntoString (", ");

    const int more = names.size() - 4;
    names.removeRange (4, more);
    return names.joinIntoString (", ") + " and " + juce::String (more) + " more";
}
} // namespace ug

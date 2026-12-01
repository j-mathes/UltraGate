// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "UndoWording.h"

#include <cmath>

namespace ug
{
namespace
{
    const juce::String kArrow { juce::CharPointer_UTF8 (" \xE2\x86\x92 ") };

    bool isModeParameter (int index) noexcept
    {
        int chain = 0, offset = 0;
        return chainOf (index, chain, offset) && (offset == idx::delayMode || offset == idx::chanLfoMode);
    }

    /** "Ch1 Delay On" reads better as "Channel 1 Delay"; the switch is already shown by its On/Off value. */
    juce::String historyName (int index)
    {
        if (index == idx::disableAutoSwitch)
            return "Auto pattern switching";

        auto name = parameterName (index);

        for (int chain = 1; chain <= 2; ++chain)
            if (name.startsWith ("Ch" + juce::String (chain) + " "))
                name = "Channel " + juce::String (chain) + name.substring (3);   // "Ch1 Delay Time" -> "Channel 1 Delay Time"

        for (int c = 0; c < 2; ++c)
            for (int fx = 0; fx < 4; ++fx)
                if (index == idx::fxOn (c, fx))
                    return name.upToLastOccurrenceOf (" On", false, false);

        return name;
    }
}

juce::String describeParameterChange (int index, float oldValue, float newValue, const ValueTextFn& valueText)
{
    // "disable auto switching" is shown from the AUTO button's point of view: lit = on
    const bool inverted = index == idx::disableAutoSwitch;
    const auto textFor = [&] (float v) { return valueText (index, inverted ? 1.0f - v : v); };

    const auto before = textFor (oldValue);
    const auto after = textFor (newValue);
    const auto name = historyName (index);

    return before == after ? name + ": " + after : name + ": " + before + kArrow + after;
}

juce::String describeChange (const std::array<float, kNumParams>& before, const std::array<float, kNumParams>& after,
                             const ValueTextFn& valueText, const juce::String& fallback)
{
    std::array<int, kNumParams> changed {};
    int count = 0;

    for (int i = 0; i < kNumParams; ++i)
        if (std::abs (before[static_cast<size_t> (i)] - after[static_cast<size_t> (i)]) > 1.0e-6f)
            changed[static_cast<size_t> (count++)] = i;

    const auto describe = [&] (int i)
    {
        return describeParameterChange (i, before[static_cast<size_t> (i)], after[static_cast<size_t> (i)], valueText);
    };

    // Switching a sync mode also resets the time / rate: the mode is what the user asked for.
    for (int n = 0; n < count; ++n)
        if (isModeParameter (changed[static_cast<size_t> (n)]))
            return describe (changed[static_cast<size_t> (n)]);

    for (int n = 0; n < count; ++n)
        if (changed[static_cast<size_t> (n)] == idx::activePattern)
            return "Select pattern " + juce::String (decodePatternNumber (after[static_cast<size_t> (idx::activePattern)]));

    if (count == 1)
        return describe (changed[0]);

    return fallback.isNotEmpty() ? fallback : juce::String ("Change settings");
}
} // namespace ug

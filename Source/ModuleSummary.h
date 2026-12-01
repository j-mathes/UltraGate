// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_core/juce_core.h>

#include "Randomizer.h"

namespace ug
{
/** A short description of what a module holds now, for the slots of the RANDOMIZER panel ("Delay  1/2", "Filter  Band-pass", "Pattern 1  9 steps").
    It only reads the 374 values, so it is the same wherever the values come from. */
struct ModuleSummary
{
    juce::String name;    // "Delay", "Filter", "Envelope", ...
    juce::String state;   // what it is now: "1/2", "Band-pass", "off", "A 0.10 D 0.70", ...
    bool active = true;   // false for an effect that is switched off (its slot is drawn dim)
};

/** `module` is one of the RandomModule values except rmPattern (patterns have their own, below). */
ModuleSummary describeModule (const RandomizerValues& values, int module);

/** Pattern 1 to 4: how many steps are on inside its length ("9 steps"). */
ModuleSummary describePattern (const RandomizerValues& values, const RandomizerContext& context, int pattern);

/** The modules of a mask as a list for a message: "Envelope, Ch1 Delay, Pattern" (the first four, then "and 3 more"). */
juce::String describeModules (uint32_t modules);
} // namespace ug

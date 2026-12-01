// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <functional>

#include <juce_core/juce_core.h>

#include "ParameterSpec.h"

namespace ug
{
// The wording of the undo list: what an edit is called.

/** Text of a parameter value, as shown to the user (normally AudioProcessorParameter::getText). */
using ValueTextFn = std::function<juce::String (int index, float normalisedValue)>;

/** One edited parameter, e.g. "Gate Gain: 1.6 dB -> 4.1 dB" (with an arrow). Switches read naturally: the AUTO button
    shows "Auto pattern switching: On -> Off" although the parameter is "disable auto switching". */
juce::String describeParameterChange (int index, float oldValue, float newValue, const ValueTextFn& valueText);

/** A click that may have changed several parameters. Describes the sync mode if one switched (its time or rate is
    reset along with it), "Select pattern N" for a pattern button, the single parameter if only one changed, otherwise
    the fallback text. */
juce::String describeChange (const std::array<float, kNumParams>& before, const std::array<float, kNumParams>& after,
                             const ValueTextFn& valueText, const juce::String& fallback);
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <atomic>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>

#include "ParameterSpec.h"

namespace ug
{
/** Lets the text of the delay time and the channel LFO rate follow their sync mode. Slot = chain * 2 + (0: delay,
    1: LFO). The slots point at the mode parameters' raw values once bindModeLinks() has been called. */
struct ModeLinks
{
    std::array<std::atomic<const std::atomic<float>*>, 4> modeValue {};
};

void bindModeLinks (juce::AudioProcessorValueTreeState& state, ModeLinks& links);

/** The host's view of the parameters: one for each index, named, with its default, its value text and whether the host may automate it. */
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (std::shared_ptr<ModeLinks> links = nullptr);
} // namespace ug

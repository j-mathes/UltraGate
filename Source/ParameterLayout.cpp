// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "ParameterLayout.h"

namespace ug
{
namespace
{
    /** Which ModeLinks slot decides how this parameter's value is shown, or -1. */
    int modeSlotFor (int index) noexcept
    {
        int chain = 0, offset = 0;
        if (! chainOf (index, chain, offset))
            return -1;

        if (offset == idx::delayTime)   return chain * 2;
        if (offset == idx::chanLfoRate) return chain * 2 + 1;
        return -1;
    }

    bool isFreeRunning (const std::shared_ptr<ModeLinks>& links, int slot)
    {
        if (links == nullptr || slot < 0)
            return false;

        const auto* source = links->modeValue[static_cast<size_t> (slot)].load();
        return source != nullptr && source->load() > 0.5f;   // 0 = synced, 1 = free
    }
}

void bindModeLinks (juce::AudioProcessorValueTreeState& state, ModeLinks& links)
{
    for (int chain = 0; chain < 2; ++chain)
    {
        links.modeValue[static_cast<size_t> (chain * 2)]     = state.getRawParameterValue (paramId (idx::chain (chain, idx::delayMode)));
        links.modeValue[static_cast<size_t> (chain * 2 + 1)] = state.getRawParameterValue (paramId (idx::chain (chain, idx::chanLfoMode)));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (std::shared_ptr<ModeLinks> links)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < kNumParams; ++i)
    {
        const bool automatable = ! (isReservedParameter (i) || isLegacyPatternParameter (i) || isCellParameter (i));
        const juce::ParameterID pid { paramId (i), 1 };

        if (isBoolParameter (i))
        {
            layout.add (std::make_unique<juce::AudioParameterBool> (
                pid, parameterName (i), defaultValue (i) > 0.5f,
                juce::AudioParameterBoolAttributes {}
                    .withStringFromValueFunction ([i] (bool b, int) { return formatParameterValue (i, b ? 1.0f : 0.0f); })
                    .withAutomatable (automatable)));
        }
        else
        {
            const int slot = modeSlotFor (i);

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                pid, parameterName (i), juce::NormalisableRange<float> (0.0f, 1.0f), defaultValue (i),
                juce::AudioParameterFloatAttributes {}
                    .withStringFromValueFunction ([i, slot, links] (float v, int) { return formatParameterValue (i, v, isFreeRunning (links, slot)); })
                    .withAutomatable (automatable)));
        }
    }

    return layout;
}
} // namespace ug

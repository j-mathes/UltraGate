// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <cmath>

#include <juce_gui_basics/juce_gui_basics.h>

#include "Macros.h"
#include "ParameterSpec.h"
#include "PluginProcessor.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
/** The range of a control's macro, in a call-out: a slider from -100 % to +100 % (the share of the control's travel the macro at 1 adds). The sound follows it while it is dragged; the
    whole drag is one undo step, recorded when the call-out closes. It only touches the processor while the editor that opened it is alive. */
class MacroRangeEditor : public juce::Component
{
public:
    MacroRangeEditor (UltraGateAudioProcessor& processor, juce::Component* owner, int controlIndex)
        : proc (processor), alive (owner), param (controlIndex), start (processor.getMacroLayer()), finalLayer (start)
    {
        const auto* a = start.find (param);
        macro = a != nullptr ? a->macro : 0;
        const float amount = a != nullptr ? a->amount : 0.0f;

        title.setFont (UltraGateLookAndFeel::labelFont());
        title.setColour (juce::Label::textColourId, ug::theme::macro);
        title.setText ("Macro " + juce::String (macro + 1) + " (" + ug::macros::displayName (start, macro) + ")  >  " + ug::parameterName (param), juce::dontSendNotification);
        addAndMakeVisible (title);

        hint.setFont (UltraGateLookAndFeel::uiFont (10.0f, false));
        hint.setColour (juce::Label::textColourId, ug::theme::textSecondary);
        addAndMakeVisible (hint);

        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
        slider.setRange (-100.0, 100.0, 1.0);
        slider.setTextValueSuffix (" %");
        slider.setValue (std::round (amount * 100.0f), juce::dontSendNotification);
        slider.setDoubleClickReturnValue (true, 0.0);
        slider.setColour (juce::Slider::trackColourId, ug::theme::macro);
        slider.setColour (juce::Slider::thumbColourId, ug::theme::textPrimary);
        slider.setTitle ("Range of " + ug::macros::displayName (start, macro) + " on " + ug::parameterName (param));
        slider.onValueChange = [this]
        {
            finalLayer = start;
            ug::macros::assign (finalLayer, param, macro, static_cast<float> (slider.getValue()) / 100.0f);

            if (alive != nullptr)
                proc.previewMacroLayer (finalLayer);

            updateHint();
        };
        addAndMakeVisible (slider);

        updateHint();
        setSize (320, 78);
    }

    ~MacroRangeEditor() override
    {
        if (alive == nullptr)
            return;

        proc.previewMacroLayer (start);   // so that the step is recorded from what it was

        if (finalLayer != start)
            proc.setMacroLayer (finalLayer, "Macro range of " + ug::parameterName (param));
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (10, 6);
        title.setBounds (area.removeFromTop (18));
        area.removeFromTop (2);
        slider.setBounds (area.removeFromTop (22));
        hint.setBounds (area);
    }

private:
    void updateHint()
    {
        const float stored = proc.apvts.getParameter (ug::paramId (param))->getValue();
        const auto* a = finalLayer.find (param);
        const float at1 = ug::macros::effective (stored, a != nullptr ? a->amount : 0.0f, 1.0f);
        hint.setText ("Macro at 0: " + ug::formatParameterValue (param, stored) + "     at 1: " + ug::formatParameterValue (param, at1), juce::dontSendNotification);
    }

    UltraGateAudioProcessor& proc;
    juce::Component::SafePointer<juce::Component> alive;
    const int param;
    int macro = 0;
    ug::MacroLayer start, finalLayer;
    juce::Label title, hint;
    juce::Slider slider;
};
} // namespace ug

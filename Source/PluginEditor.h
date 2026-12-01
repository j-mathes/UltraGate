// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "MainLayout.h"
#include "UltraGateLookAndFeel.h"

class UltraGateAudioProcessor;

/** UltraGate editor: a fixed design (802 x 654, with a timing strip, a macro strip and a transport row; 26 px taller while the pattern has a
    second row of steps), uniformly scaled when the host resizes the window. */
class UltraGateAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    static constexpr int kDesignWidth  = 802;
    static constexpr int kDesignHeight = 620 + ug::layout::kMacroBandHeight;   // a pattern of up to 16 steps: one row in the step grid
    static constexpr int kDesignHeightTwoRows = kDesignHeight + ug::layout::kSecondRowExtra;

    static constexpr int designHeightFor (int rows) noexcept { return rows > 1 ? kDesignHeightTwoRows : kDesignHeight; }

    explicit UltraGateAudioProcessorEditor (UltraGateAudioProcessor&);
    ~UltraGateAudioProcessorEditor() override;

    /** Editor size to use for a stored size: the default for none, otherwise clamped to the allowed range
        (75% to 200% of the design size) at the design aspect ratio of a grid with `rows` rows (1 or 2). */
    static juce::Point<int> sanitisedSize (int width, int height, int rows = 1);

    /** Switches the high-contrast theme and rebuilds the widgets. The choice is saved as a user setting. */
    void applyTheme (bool highContrast);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void parentHierarchyChanged() override;

private:
    class Content;   // all widgets; defined in PluginEditor.cpp

    void timerCallback() override;
    void buildContent();
    /** Makes the window the height its content wants (a second row of steps makes it taller), at the same width. */
    void fitToContent();

    UltraGateAudioProcessor& ugProcessor;
    UltraGateLookAndFeel lookAndFeel;
    std::unique_ptr<Content> content;
    juce::ComponentBoundsConstrainer constrainer;
    juce::TooltipWindow tooltipWindow { this, 600 };
    juce::Component::SafePointer<juce::DocumentWindow> styledWindow;   // the Standalone's window, which wears this look while the editor is in it
    bool stylePending = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UltraGateAudioProcessorEditor)
};

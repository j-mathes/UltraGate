// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"
#include "PluginProcessor.h"
#include "NudgeSlider.h"
#include "TransportClock.h"

namespace ug
{
/** The row under the effect chains that shows where the gate gets its time from.

    In the Standalone it is a small transport: PLAY / STOP, the tempo (drag, wheel, arrow keys, or double-click to type), TAP for
    tap tempo, and the time signature (beats per bar and the note value of a beat). These belong to the Standalone's own clock
    (see TransportClock), and the tempo and signature are saved with the user settings.

    In a host it only shows what the host sends (tempo and time signature), read-only; a host that sends no signature is shown
    as 4/4 with a note that it is assumed. */
class TransportBar : public juce::Component
{
public:
    static constexpr int kWidth = 360, kHeight = 20;

    /** `showStatus` receives a message for the footer's status line (the value while it is being edited). */
    TransportBar (UltraGateAudioProcessor& processor, std::function<void (const juce::String&)> showStatus);

    /** Brings the widgets up to date with the clock and the timing the audio thread last ran on (the editor's 100 ms timer). */
    void refresh();

    /** The widgets, for tests. */
    StateButton& getPlayButton() noexcept        { return playButton; }
    StateButton& getTapButton() noexcept         { return tapButton; }
    StateButton& getNumeratorButton() noexcept   { return numeratorButton; }
    StateButton& getDenominatorButton() noexcept { return denominatorButton; }
    juce::Slider& getTempoSlider() noexcept      { return tempoSlider; }

    /** Registers a tap at the given time (seconds). The tempo is set once there are two taps. Returns true if it changed. */
    bool tap (double seconds);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void showNumeratorMenu();
    void showDenominatorMenu();
    void updateWidgets();
    bool hostMode() const noexcept { return ! proc.usesInternalClock(); }

    UltraGateAudioProcessor& proc;
    std::function<void (const juce::String&)> status;
    StateButton playButton, tapButton, numeratorButton, denominatorButton;
    TempoSlider tempoSlider;
    TapTempo tapTempo;
    bool shownHostMode = false;
    UltraGateAudioProcessor::TimingDisplay shownTiming;
};
} // namespace ug

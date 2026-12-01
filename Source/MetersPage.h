// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "LevelMeter.h"
#include "ParamControls.h"

namespace ug
{
/** The METERS panel: a large version of the footer meters, after the Level Meter and Loudness Meter of WaveLab Pro.

    LEVEL: for each channel a peak bar and an RMS (VU) bar, the highest peak with the number of clips in brackets, the
    highest RMS, the recent lowest and highest RMS as two lines, and the difference between them as the dynamic range.
    LOUDNESS (ITU-R BS.1770-4 / EBU R128): the momentary, short-term and integrated loudness with the target and its
    acceptable deviation, the loudness range (LRA), the gate and true-peak LEDs and the loudness curve.
    Below them are the settings, which are saved as user settings and also change the footer meter.

    It shows one signal at a time (SOURCE: the input or the output). It draws in a fixed design space that is scaled to the
    page, so it follows the size of the panel. The measurements come from the footer meter, which owns the readings. */
class MetersPage : public juce::Component, private juce::Timer
{
public:
    static constexpr int kDesignWidth = 580, kDesignHeight = 472;

    /** `footerMeter` supplies the readings and applies the settings; `saveSettings` stores them. */
    MetersPage (LevelMeterComponent& footerMeter, std::function<void (const MeterSettings&)> saveSettings);
    ~MetersPage() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** 0 = input, 1 = output. */
    int getSource() const noexcept   { return source; }
    void setSource (int bus);

    /** The loudness range as a colour class: 0 = not enough, 1 = good, 2 = too much. */
    static int rangeClass (float lu) noexcept;

private:
    void timerCallback() override;
    void commit (const MeterSettings& changed);
    void syncControls();
    juce::Rectangle<int> scaled (int x, int y, int w, int h) const;

    void paintLevel (juce::Graphics&, const MeterDisplay&) const;
    void paintLoudness (juce::Graphics&, const MeterDisplay&);

    struct SliderRow
    {
        juce::Label label;
        juce::Slider slider;
    };

    LevelMeterComponent& footer;
    std::function<void (const MeterSettings&)> save;
    MeterSettings settings;
    int source = 1;
    float scale = 1.0f;

    StateButton sourceButton, resetButton, peakButton, vuButton, scaleButton, maxButton, rangeButton, curveButton;
    std::array<SliderRow, 6> rows;   // release, hold, resolution, inertia, target, tolerance
    bool syncing = false;
};
} // namespace ug

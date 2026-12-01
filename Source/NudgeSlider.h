// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace ug
{
/** Horizontal slider that the keyboard can nudge: arrow keys change it by `step` (Shift: `fineStep`), Page Up / Page Down by `pageStep`.
    The glide time uses 5 ms, 1 ms and 50 ms. */
class NudgeSlider : public juce::Slider
{
public:
    double step = 5.0, fineStep = 1.0, pageStep = 50.0;

    bool keyPressed (const juce::KeyPress& key) override;
};

using GlideSlider = NudgeSlider;

/** The tempo slider of the settings: dragging lands on whole BPM (a tenth is typed, or nudged with the arrow keys, the mouse wheel with Shift and the
    small buttons), and the mouse wheel moves one BPM a notch instead of JUCE's proportion of the range. */
class TempoSlider : public NudgeSlider
{
public:
    double snapValue (double attemptedValue, DragMode mode) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
};
} // namespace ug

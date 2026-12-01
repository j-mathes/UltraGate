// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "NudgeSlider.h"

#include <cmath>

namespace ug
{
bool NudgeSlider::keyPressed (const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const double small = key.getModifiers().isShiftDown() ? fineStep : step;

    double delta = 0.0;
    if (code == juce::KeyPress::rightKey || code == juce::KeyPress::upKey)        delta = small;
    else if (code == juce::KeyPress::leftKey || code == juce::KeyPress::downKey)  delta = -small;
    else if (code == juce::KeyPress::pageUpKey)                                   delta = pageStep;
    else if (code == juce::KeyPress::pageDownKey)                                 delta = -pageStep;

    if (delta == 0.0)
        return false;

    setValue (getValue() + delta, juce::sendNotificationSync);
    return true;
}

double TempoSlider::snapValue (double attemptedValue, DragMode mode)
{
    return mode == notDragging ? attemptedValue : std::round (attemptedValue);
}

void TempoSlider::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    double delta = wheel.deltaY != 0.0f ? wheel.deltaY : wheel.deltaX;
    if (! isEnabled() || delta == 0.0)
        return;

    if (wheel.isReversed)
        delta = -delta;

    setValue (getValue() + (delta > 0.0 ? 1.0 : -1.0) * (e.mods.isShiftDown() ? 0.1 : 1.0), juce::sendNotificationSync);
}
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "UltraGateLookAndFeel.h"

namespace ug
{
/** The LEGACY tag on the toolbar's preset button while the loaded preset is one of the original format (as in the browser). */
class LegacyBadge : public juce::Component
{
public:
    LegacyBadge()
    {
        setInterceptsMouseClicks (false, false);
        setTitle ("Original format");
        setDescription ("The loaded preset is in the original format and was converted. SAVE stores a copy in the new format.");
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (ug::theme::notice.withAlpha (0.2f));
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (ug::theme::notice);
        g.drawRoundedRectangle (r, 4.0f, ug::theme::isHighContrast() ? 2.0f : 1.0f);
        g.setFont (UltraGateLookAndFeel::uiFont (9.5f, true));
        g.drawText ("LEGACY", getLocalBounds(), juce::Justification::centred, false);
    }
};

/** A timer for the animator's motion: it runs only while something moves (see Content::refresh), at a rate that looks smooth. */
class MotionTimer : private juce::Timer
{
public:
    ~MotionTimer() override { stopTimer(); }

    std::function<void()> onTick;

    void setRunning (bool shouldRun)
    {
        if (shouldRun == isTimerRunning())
            return;

        if (shouldRun)
            startTimerHz (kHz);
        else
            stopTimer();
    }

    static constexpr int kHz = 30;

private:
    void timerCallback() override
    {
        if (onTick)
            onTick();
    }
};
} // namespace ug

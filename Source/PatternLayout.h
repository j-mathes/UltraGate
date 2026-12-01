// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <algorithm>
#include <cmath>

#include "ParameterSpec.h"

namespace ug
{
/** How the pattern is laid over time: how many steps it has, how long a step is, and what repeats when.

    AUTO: the pattern follows the bar. As many whole steps fit the bar as the step size allows (1/16 in 4/4: 16, in 3/4: 12, in 7/8: 14);
    the pattern starts again at every bar line. When the bar is not a whole number of steps, the rest of the bar is silent (whole steps)
    or the last step is cut at the bar line (shortened last step). A bar that needs more than kMaxSteps steps plays the first kMaxSteps
    steps and is silent after them.
    FREE: the pattern has the length that was chosen, whatever the bar is; it repeats every `steps` steps counted from the start of
    the project, so a loop or a jump lands on the same step every time. */
struct PatternLayout
{
    int steps = kNumSteps;              // 1..kMaxSteps
    double stepQuarters = 0.25;         // the length of a step, in quarter notes
    double cycleQuarters = 4.0;         // what repeats: the bar (AUTO) or `steps` steps (FREE)
    bool followsBar = true;             // AUTO
    bool exactFit = true;               // the steps fill the cycle exactly
    bool lastStepShortened = false;     // the last step ends at the bar line and is shorter than the others
    bool remainder = false;             // the end of the cycle is silent
    bool capped = false;                // AUTO would need more than kMaxSteps steps
};

inline PatternLayout computePatternLayout (bool autoLength, int length, double stepQuarters, double barQuarters, bool shortenLast) noexcept
{
    PatternLayout layout;
    layout.stepQuarters = stepQuarters;

    if (! autoLength)
    {
        layout.steps = std::clamp (length, 1, kMaxSteps);
        layout.cycleQuarters = static_cast<double> (layout.steps) * stepQuarters;
        layout.followsBar = false;
        return layout;
    }

    layout.cycleQuarters = barQuarters;
    layout.followsBar = true;

    const double steps = barQuarters / stepQuarters;
    const double nearest = std::round (steps);
    const bool whole = std::abs (steps - nearest) < 1.0e-6;

    if (whole)
    {
        layout.steps = std::max (1, static_cast<int> (nearest));
        layout.exactFit = true;
    }
    else if (shortenLast || steps < 1.0)
    {
        layout.steps = static_cast<int> (std::ceil (steps));
        layout.lastStepShortened = true;
        layout.exactFit = false;
    }
    else
    {
        layout.steps = static_cast<int> (std::floor (steps));
        layout.remainder = true;
        layout.exactFit = false;
    }

    if (layout.steps > kMaxSteps)
    {
        layout.steps = kMaxSteps;
        layout.capped = true;
        layout.remainder = true;
        layout.lastStepShortened = false;
        layout.exactFit = false;
    }

    return layout;
}
} // namespace ug

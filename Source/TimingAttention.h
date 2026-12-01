// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>

#include <juce_core/juce_core.h>

#include "PatternLayout.h"

namespace ug
{
/** Why the timing strip asks for the user's attention, highest priority first. */
enum class AttentionReason { none = 0, signatureChanged, capped, remainder, legacyPreset, noSignature };

/** What the timing panel should light up for an attention (a bit mask of these). */
enum AttentionTarget : int { targetLength = 1, targetStepSize = 2, targetBarFit = 4, targetSource = 8 };

/** What the attention logic looks at, once per editor refresh. */
struct TimingSnapshot
{
    bool valid = false;               // the audio thread has run: the timing below is real, not the defaults
    bool fromClock = false;           // the Standalone's own clock, not a host
    bool signatureKnown = false;
    int numerator = 4, denominator = 4;
    PatternLayout layout;             // how the pattern is laid out now
    bool legacyPreset = false;        // the loaded preset was converted from the original format
    juce::String presetId;
    unsigned jumps = 0;               // the number of loops / jumps of the host position so far
};

/** Decides when the timing strip should say something, and what. It only keeps state and does no drawing, so the editor asks it
    every refresh and the tests drive it with snapshots.

    A reason is raised once when it begins (a host signature change that changes the length; a bar that needs more than the most steps;
    a bar that is not a whole number of steps; a converted preset; a host that sends no signature) and stays until it is acknowledged.
    Acknowledging it (GOT IT, or collapsing the panel) does not raise it again until its condition has ended and begins again.
    A loop or jump of the host position is only a brief note and never needs acknowledging. */
class TimingAttention
{
public:
    static constexpr int kNoSignatureTicks = 10;   // refreshes (about a second) a host must go without a signature before it is reported
    static constexpr int kJumpTicks = 20;          // refreshes the note about a loop or jump stays

    void update (const TimingSnapshot& s)
    {
        // a converted preset: needs no timing, it is known as soon as it is loaded
        setCondition (AttentionReason::legacyPreset, s.legacyPreset, s.presetId);
        lastLayout = s.layout;

        if (! s.valid)
            return;

        // a host signature change that changes the length of the pattern
        if (s.signatureKnown)
        {
            if (haveSignature && (s.numerator != lastNumerator || s.denominator != lastDenominator) && ! s.fromClock
                && s.layout.steps != lastSteps)
            {
                changedFrom = juce::String (lastNumerator) + "/" + juce::String (lastDenominator);
                changedTo = juce::String (s.numerator) + "/" + juce::String (s.denominator);
                steps = s.layout.steps;
                was = lastSteps;
                raise (AttentionReason::signatureChanged);
            }

            haveSignature = true;
            lastNumerator = s.numerator;
            lastDenominator = s.denominator;
        }

        lastSteps = s.layout.steps;

        setCondition (AttentionReason::capped, s.layout.capped, {});
        setCondition (AttentionReason::remainder, s.layout.followsBar && ! s.layout.exactFit && ! s.layout.capped, {});

        const bool missing = ! s.fromClock && ! s.signatureKnown;
        missingTicks = missing ? missingTicks + 1 : 0;
        setCondition (AttentionReason::noSignature, missingTicks >= kNoSignatureTicks, {});

        if (haveJumps && s.jumps != lastJumps)
            jumpTicks = kJumpTicks;
        else if (jumpTicks > 0)
            --jumpTicks;

        haveJumps = true;
        lastJumps = s.jumps;
    }

    /** The reason to show: the most important one that has not been acknowledged, or none. */
    AttentionReason reason() const noexcept
    {
        for (const auto r : { AttentionReason::signatureChanged, AttentionReason::capped, AttentionReason::remainder,
                              AttentionReason::legacyPreset, AttentionReason::noSignature })
            if (isPending (r))
                return r;

        return AttentionReason::none;
    }

    bool hasAttention() const noexcept { return reason() != AttentionReason::none; }

    /** How many more reasons wait behind the one shown. */
    int othersPending() const noexcept
    {
        int count = 0;
        for (int i = 1; i <= kReasons; ++i)
            count += isPending (static_cast<AttentionReason> (i)) ? 1 : 0;
        return hasAttention() ? count - 1 : 0;
    }

    /** The one line that says what is going on. */
    juce::String message() const
    {
        switch (reason())
        {
            case AttentionReason::signatureChanged:
                return "The host changed " + changedFrom + " to " + changedTo + ": the pattern now has " + juce::String (steps)
                       + (steps == 1 ? " step" : " steps") + " (was " + juce::String (was) + ").";
            case AttentionReason::capped:
                return "The bar needs more than " + juce::String (kMaxSteps) + " steps at this step size: the first "
                       + juce::String (kMaxSteps) + " play and the rest of the bar is silent.";
            case AttentionReason::remainder:
                return lastLayout.lastStepShortened ? "The bar is not a whole number of steps: the last step is cut at the bar line."
                                                    : "The bar is not a whole number of steps: the rest of the bar is silent.";
            case AttentionReason::legacyPreset:
                return "This preset is in the original format and was converted. SAVE stores a copy in the new format.";
            case AttentionReason::noSignature:
                return "The host sends no time signature: 4/4 is assumed.";
            case AttentionReason::none: break;
        }
        return {};
    }

    /** The same in a few words, for the collapsed strip. */
    juce::String shortMessage() const
    {
        switch (reason())
        {
            case AttentionReason::signatureChanged:
                return "Host changed " + changedFrom + " to " + changedTo + ": length " + juce::String (was) + " to " + juce::String (steps);
            case AttentionReason::capped:        return "The bar needs more than " + juce::String (kMaxSteps) + " steps: the rest is silent";
            case AttentionReason::remainder:     return "The bar is not a whole number of steps";
            case AttentionReason::legacyPreset:  return "Original-format preset, converted";
            case AttentionReason::noSignature:   return "No time signature from the host: 4/4 assumed";
            case AttentionReason::none:          break;
        }
        return {};
    }

    /** The controls the shown reasons are about (see AttentionTarget). */
    int targets() const noexcept
    {
        int mask = 0;
        if (isPending (AttentionReason::signatureChanged)) mask |= targetLength | targetSource;
        if (isPending (AttentionReason::capped))           mask |= targetLength | targetStepSize;
        if (isPending (AttentionReason::remainder))        mask |= targetBarFit;
        if (isPending (AttentionReason::legacyPreset))     mask |= targetLength | targetStepSize;
        if (isPending (AttentionReason::noSignature))      mask |= targetSource;
        return mask;
    }

    /** The number of steps the pattern had before a host signature change (0 if the shown reason is not one). */
    int stepsBefore() const noexcept { return isPending (AttentionReason::signatureChanged) ? was : 0; }

    /** True once for every new reason: the strip should open. */
    bool takeExpandRequest() noexcept
    {
        const bool wanted = expandRequested && hasAttention();
        expandRequested = false;
        return wanted;
    }

    /** A loop or a jump of the host position happened a moment ago. */
    bool jumpNoted() const noexcept { return jumpTicks > 0; }

    /** GOT IT, or the panel was collapsed: nothing is shown again until a reason ends and begins again. */
    void acknowledge() noexcept
    {
        pending = 0;
        expandRequested = false;
    }

private:
    static constexpr int kReasons = 5;

    static int bit (AttentionReason r) noexcept { return 1 << static_cast<int> (r); }
    bool isPending (AttentionReason r) const noexcept { return (pending & bit (r)) != 0; }

    void raise (AttentionReason r) noexcept
    {
        pending |= bit (r);
        expandRequested = true;
    }

    /** A state rather than an event: raised when it begins (or, with a key, when the key changes), forgotten when it ends. */
    void setCondition (AttentionReason r, bool now, const juce::String& key)
    {
        const bool before = (active & bit (r)) != 0;

        if (now && (! before || key != keys[static_cast<size_t> (r)]))
        {
            active |= bit (r);
            keys[static_cast<size_t> (r)] = key;
            raise (r);
        }
        else if (! now)
        {
            active &= ~bit (r);
            pending &= ~bit (r);
            keys[static_cast<size_t> (r)] = {};
        }
    }

    int pending = 0, active = 0;
    bool expandRequested = false;
    std::array<juce::String, kReasons + 1> keys;

    bool haveSignature = false, haveJumps = false;
    int lastNumerator = 4, lastDenominator = 4, lastSteps = 0;
    unsigned lastJumps = 0;
    int jumpTicks = 0, missingTicks = 0;

    juce::String changedFrom, changedTo;
    int steps = 0, was = 0;
    PatternLayout lastLayout;
};
} // namespace ug

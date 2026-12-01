// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <algorithm>
#include <cmath>

namespace ug
{
/** Time signature limits: the numerator is any whole number up to kMaxNumerator, the denominator a power of two up to kMaxDenominator. */
inline constexpr int kMaxNumerator = 32, kMaxDenominator = 32;

inline bool isValidSignature (int numerator, int denominator) noexcept
{
    const bool powerOfTwo = denominator >= 1 && denominator <= kMaxDenominator && (denominator & (denominator - 1)) == 0;
    return powerOfTwo && numerator >= 1 && numerator <= kMaxNumerator;
}

/** The length of a bar in quarter notes: 4/4 is 4, 3/4 is 3, 7/8 is 3.5, 6/8 is 3. */
inline double barLengthInQuarters (int numerator, int denominator) noexcept
{
    return static_cast<double> (numerator) * 4.0 / static_cast<double> (denominator);
}

/** Timing for one processing block, from the host or from the Standalone clock (filled by the processor, null-safe). */
struct BlockTiming
{
    double sampleRate   = 44100.0;
    int    numSamples   = 0;          // the length of the block (0 if unknown)
    double tempo        = 120.0;      // BPM, clamped to a sane range by the processor
    double samplesPerBar = 88200.0;   // samples in one bar at `tempo` (4/4 = 4 quarter notes)
    bool   playing      = false;      // true only when the clock is running AND supplies a PPQ position
    double ppq          = 0.0;        // quarter-note position at the start of the block (valid when playing)

    int    numerator    = 4;          // the time signature (a host that gives none is taken as 4/4)
    int    denominator  = 4;
    double barQuarters  = 4.0;        // the bar in quarter notes, from the signature
    double barStartPpq  = 0.0;        // quarter-note position of the start of the bar that holds `ppq` (valid when playing)
    bool   signatureKnown = false;    // the host (or the Standalone clock) really gave the signature, it is not the 4/4 fallback
    bool   parked       = false;      // the Standalone clock is stopped: the gate holds still, open, instead of running free

    /** Sets the signature (an invalid one becomes 4/4, and signatureKnown is false) and the values that follow from it. */
    void setSignature (int newNumerator, int newDenominator, bool known) noexcept
    {
        const bool valid = isValidSignature (newNumerator, newDenominator);
        numerator = valid ? newNumerator : 4;
        denominator = valid ? newDenominator : 4;
        signatureKnown = known && valid;
        barQuarters = barLengthInQuarters (numerator, denominator);
    }

    /** Works out samplesPerBar from tempo, signature and sample rate, and the bar start. When the host gives no usable bar
        start it is the bar line at a multiple of the bar length counted from position 0, which is what a project without
        tempo or signature changes has. Call once everything else is set. */
    void finish (double hostBarStartPpq, bool hostGaveBarStart) noexcept
    {
        samplesPerBar = std::round (60.0 * barQuarters / tempo * sampleRate);

        const bool hostStartUsable = hostGaveBarStart && std::isfinite (hostBarStartPpq)
                                      && hostBarStartPpq <= ppq + 1.0e-9 && ppq - hostBarStartPpq < barQuarters * 2.0;
        barStartPpq = hostStartUsable ? hostBarStartPpq : std::floor (ppq / barQuarters) * barQuarters;
    }

    /** The position inside the bar, in quarter notes (0 up to barQuarters). */
    double quartersIntoBar() const noexcept
    {
        const double inBar = std::fmod (ppq - barStartPpq, barQuarters);
        return inBar < 0.0 ? inBar + barQuarters : inBar;
    }
};
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

#include "Timing.h"

namespace ug
{
inline constexpr double kMinTempo = 20.0, kMaxTempo = 400.0, kDefaultTempo = 120.0;

/** Tap tempo: the average of the last few intervals between taps (4 unless setTaps says otherwise). A gap of more than two seconds starts
    over. Not thread safe (the message thread only). */
class TapTempo
{
public:
    static constexpr int kMaxIntervals = 8;

    /** How many taps are averaged: that many minus one intervals (at least 2, at most kMaxIntervals). A change starts over. */
    void setTaps (int taps) noexcept
    {
        const int wanted = std::clamp (taps - 1, 2, kMaxIntervals);
        if (wanted != intervalsToUse)
        {
            intervalsToUse = wanted;
            reset();
        }
    }

    /** Registers a tap at the given time in seconds. Returns the tempo in BPM once there are two taps, otherwise 0. */
    double tap (double seconds) noexcept
    {
        if (count > 0 && seconds - last > kMaxGapSeconds)
            count = 0;

        if (count > 0)
        {
            intervals[static_cast<size_t> (nextInterval)] = seconds - last;
            nextInterval = (nextInterval + 1) % intervalsToUse;
            usedIntervals = std::min (usedIntervals + 1, intervalsToUse);
        }
        else
        {
            nextInterval = 0;
            usedIntervals = 0;
        }

        last = seconds;
        ++count;

        if (usedIntervals == 0)
            return 0.0;

        double sum = 0.0;
        for (int i = 0; i < usedIntervals; ++i)
            sum += intervals[static_cast<size_t> (i)];

        const double average = sum / usedIntervals;
        return average > 0.0 ? std::clamp (60.0 / average, kMinTempo, kMaxTempo) : 0.0;
    }

    void reset() noexcept { count = 0; usedIntervals = 0; nextInterval = 0; }

private:
    static constexpr double kMaxGapSeconds = 2.0;
    std::array<double, kMaxIntervals> intervals {};
    double last = 0.0;
    int count = 0, usedIntervals = 0, nextInterval = 0, intervalsToUse = 4;
};

/** The Standalone version of a host's transport: a tempo, a time signature and a play / stop switch. The settings are atomics
    written by the message thread; the position belongs to the audio thread, which advances it by the block length after each
    block. Starting always begins at the first beat of a bar. */
class TransportClock
{
public:
    // --- message thread --------------------------------------------------------------------------
    void setTempo (double bpm) noexcept
    {
        tempo.store (std::isfinite (bpm) ? std::clamp (bpm, kMinTempo, kMaxTempo) : kDefaultTempo, std::memory_order_relaxed);
    }

    double getTempo() const noexcept { return tempo.load (std::memory_order_relaxed); }

    /** An invalid signature is ignored. */
    void setSignature (int numerator, int denominator) noexcept
    {
        if (! isValidSignature (numerator, denominator))
            return;

        signatureNumerator.store (numerator, std::memory_order_relaxed);
        signatureDenominator.store (denominator, std::memory_order_relaxed);
    }

    int getNumerator() const noexcept   { return signatureNumerator.load (std::memory_order_relaxed); }
    int getDenominator() const noexcept { return signatureDenominator.load (std::memory_order_relaxed); }

    void setPlaying (bool shouldPlay) noexcept { playRequested.store (shouldPlay, std::memory_order_relaxed); }
    bool isPlaying() const noexcept            { return playRequested.load (std::memory_order_relaxed); }

    // --- audio thread -----------------------------------------------------------------------------
    /** Fills in tempo, signature, position and whether the clock runs (call finish() afterwards). */
    void fill (BlockTiming& timing) noexcept
    {
        const bool run = playRequested.load (std::memory_order_relaxed);
        if (run && ! running)
            position = 0.0;
        running = run;

        timing.tempo = getTempo();
        timing.setSignature (getNumerator(), getDenominator(), true);
        timing.playing = running;
        timing.parked = ! running;
        timing.ppq = position;
    }

    /** After the block: the clock moves on by the block's length (nothing while stopped). */
    void advance (int numSamples, double sampleRate) noexcept
    {
        if (running && sampleRate > 0.0)
            position += static_cast<double> (numSamples) * getTempo() / 60.0 / sampleRate;
    }

    /** The position in quarter notes (audio thread, or any thread while no audio runs). */
    double getPosition() const noexcept { return position; }

private:
    std::atomic<double> tempo { kDefaultTempo };
    std::atomic<int> signatureNumerator { 4 }, signatureDenominator { 4 };
    std::atomic<bool> playRequested { false };
    double position = 0.0;
    bool running = false;
};
} // namespace ug

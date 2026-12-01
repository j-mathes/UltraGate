// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>

namespace ug
{
/** Lock-free peak accumulator. The audio thread raises the held peak with update(); the UI thread reads it with
    take(), which also resets it, so no peak between two UI refreshes is missed. Neither call blocks or allocates. */
class PeakHolder
{
public:
    void update (float absoluteValue) noexcept
    {
        float current = value.load (std::memory_order_relaxed);

        while (absoluteValue > current
               && ! value.compare_exchange_weak (current, absoluteValue, std::memory_order_relaxed))
        {
        }
    }

    float take() noexcept { return value.exchange (0.0f, std::memory_order_relaxed); }

private:
    std::atomic<float> value { 0.0f };
};

/** Like PeakHolder, but keeps the lowest value as well as the highest. take() returns both and starts over; with no
    update in between, max is 0 and min is kNone. */
class RangeHolder
{
public:
    static constexpr float kNone = 1.0e9f;
    struct Range { float max, min; };

    void update (float highest, float lowest) noexcept
    {
        float high = maxValue.load (std::memory_order_relaxed);
        while (highest > high && ! maxValue.compare_exchange_weak (high, highest, std::memory_order_relaxed)) {}

        float low = minValue.load (std::memory_order_relaxed);
        while (lowest < low && ! minValue.compare_exchange_weak (low, lowest, std::memory_order_relaxed)) {}
    }

    Range take() noexcept { return { maxValue.exchange (0.0f, std::memory_order_relaxed), minValue.exchange (kNone, std::memory_order_relaxed) }; }

private:
    std::atomic<float> maxValue { 0.0f }, minValue { kNone };
};

/** Power (mean square) to LUFS, with the -0.691 dB offset of ITU-R BS.1770; kSilenceDb for no signal. */
inline float lufsFromPower (double power) noexcept
{
    return power > 1.0e-12 ? static_cast<float> (-0.691 + 10.0 * std::log10 (power)) : -120.0f;
}

/** Everything the level and loudness meters need to know about one stereo signal (the input, or the output).

    The audio thread calls prepare() when playback starts, then process() for every sample pair and endBlock() after
    every block. The UI thread reads the published values: the holders with take(), the atomics directly. Nothing here
    locks or allocates on the audio thread.

    Level: the digital peak, a 4x oversampled "true" peak, a count of clipping events, and an RMS (a one-pole average of
    the squared signal whose time constant is the "resolution"). The RMS is a plain one: a full-scale sine reads -3 dB.

    Loudness (ITU-R BS.1770-4, EBU R128 / Tech 3342): K-weighting, 100 ms sub-blocks, momentary loudness (400 ms, every
    100 ms), short-term loudness (3 s, every second), integrated loudness (gated at -70 LUFS and 10 LU below the average)
    and loudness range (10th to 95th percentile of the short-term values, gated at -70 LUFS and 20 LU below the average).
    Silence is kSilenceDb. */
class MeterBus
{
public:
    static constexpr float kSilenceDb = -120.0f;
    static constexpr float kClipLevel = 0.9999f;          // a sample at or above this is a clip
    static constexpr int kCurveBins = 60;                 // the loudness curve: 1 LU bins from -60 LUFS to 0 LUFS
    static constexpr int kHistogramBins = 1000;           // 0.1 LU bins from -70 LUFS to +30 LUFS

    MeterBus();

    // --- audio thread -------------------------------------------------------------------------------------------
    void prepare (double sampleRate);
    void process (float left, float right) noexcept;
    void endBlock() noexcept;

    // --- UI thread ----------------------------------------------------------------------------------------------
    /** Clears the clip counts, the integrated loudness, the loudness range and the curve (applied at the next block). */
    void requestReset() noexcept { resetRequests.fetch_add (1u, std::memory_order_relaxed); }
    /** The RMS time constant in milliseconds (10 to 1000). */
    void setRmsResolutionMs (float milliseconds) noexcept { rmsMilliseconds.store (milliseconds, std::memory_order_relaxed); }

    // --- published values (left = 0, right = 1) -------------------------------------------------------------------
    std::array<PeakHolder, 2> peak;             // linear, sample values
    std::array<PeakHolder, 2> truePeak;         // linear, oversampled
    std::array<RangeHolder, 2> rmsPower;        // mean square: the highest and lowest value since the last take()
    std::array<std::atomic<uint32_t>, 2> clips; // clipping events since the last reset

    std::atomic<float> momentary { kSilenceDb }, shortTerm { kSilenceDb }, integrated { kSilenceDb };   // LUFS
    std::atomic<float> loudnessRange { 0.0f };                                                          // LU
    std::atomic<bool> gated { false };                                                                  // the last block was left out of the integrated loudness
    std::array<std::atomic<uint32_t>, kCurveBins> curve;                                                // how many blocks fell in each bin

private:
    static constexpr int kTaps = 12, kPhases = 4, kBlocksPerWindow = 4, kShortTermBlocks = 30;

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        double run (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    };

    struct Histogram
    {
        std::array<uint32_t, kHistogramBins> count {};
        std::array<double, kHistogramBins> power {};
        void clear() noexcept { count.fill (0u); power.fill (0.0); }
        void add (float loudness, double blockPower) noexcept;
    };

    void finishSubBlock (double power) noexcept;
    void clearMeasurements() noexcept;

    double sampleRate = 44100.0;
    int subBlockLength = 4410, subBlockPosition = 0;
    double subBlockEnergy = 0.0;
    std::array<double, kShortTermBlocks> recent {};   // the last sub-block powers, newest at recentPosition
    int recentPosition = 0;
    long long subBlocks = 0;

    std::array<std::array<Biquad, 2>, 2> kWeight;     // [channel][stage]
    std::unique_ptr<Histogram> gatingHistogram, shortTermHistogram;   // on the heap: a processor can live on a small stack

    std::array<std::array<float, 2 * kTaps>, 2> history {};   // the last kTaps samples of each channel, written twice
    int historyPosition = 0;
    std::array<float, kTaps * kPhases> interpolator {};

    std::array<double, 2> meanSquare {};
    double rmsCoefficient = 0.0;
    float appliedResolutionMs = 0.0f;

    std::array<float, 2> blockPeak {}, blockTruePeak {}, blockRmsHigh {};
    std::array<float, 2> blockRmsLow { RangeHolder::kNone, RangeHolder::kNone };
    std::array<bool, 2> inClip {};
    std::array<uint32_t, 2> clipTotal {};

    std::atomic<float> rmsMilliseconds { 300.0f };
    std::atomic<unsigned> resetRequests { 0u };
    unsigned resetsSeen = 0u;
};
} // namespace ug

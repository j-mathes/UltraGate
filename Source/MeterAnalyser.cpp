// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "MeterAnalyser.h"

#include <algorithm>

namespace ug
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;

    double sinc (double x) noexcept { return std::abs (x) < 1.0e-12 ? 1.0 : std::sin (kPi * x) / (kPi * x); }

    double blackman (int n, int length) noexcept
    {
        const double t = 2.0 * kPi * n / length;
        return 0.42 - 0.5 * std::cos (t) + 0.08 * std::cos (2.0 * t);
    }

    int binOf (float loudness) noexcept
    {
        return std::clamp (static_cast<int> (std::floor ((loudness + 70.0f) * 10.0f)), 0, MeterBus::kHistogramBins - 1);
    }

    double centreOf (int bin) noexcept { return -70.0 + (bin + 0.5) * 0.1; }
}

void MeterBus::Histogram::add (float loudness, double blockPower) noexcept
{
    const int bin = binOf (loudness);
    ++count[static_cast<size_t> (bin)];
    power[static_cast<size_t> (bin)] += blockPower;
}

MeterBus::MeterBus()
    : gatingHistogram (std::make_unique<Histogram>()), shortTermHistogram (std::make_unique<Histogram>())
{
    for (auto& c : clips) c.store (0u);
    for (auto& c : curve) c.store (0u);

    // A 4x interpolator: a Blackman-windowed sinc of 48 taps, split into four phases of 12. Phase 0 is the signal itself,
    // delayed by six samples; the others lie a quarter, a half and three quarters of a sample after it.
    constexpr int length = kTaps * kPhases;

    for (int phase = 0; phase < kPhases; ++phase)
    {
        double sum = 0.0;
        for (int m = 0; m < kTaps; ++m)
        {
            const int n = kPhases * m + phase;
            sum += sinc ((n - length / 2) / static_cast<double> (kPhases)) * blackman (n, length);
        }

        for (int m = 0; m < kTaps; ++m)
        {
            const int n = kPhases * m + phase;
            interpolator[static_cast<size_t> (phase * kTaps + m)] =
                static_cast<float> (sinc ((n - length / 2) / static_cast<double> (kPhases)) * blackman (n, length) / sum);
        }
    }
}

void MeterBus::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    subBlockLength = std::max (1, static_cast<int> (std::lround (sampleRate * 0.1)));

    // K-weighting: a high shelf and then a high-pass (ITU-R BS.1770-4), for any sample rate.
    {
        const double f0 = 1681.974450955533, gain = 3.999843853973347, q = 0.7071752369554196;
        const double k = std::tan (kPi * f0 / sampleRate);
        const double vh = std::pow (10.0, gain / 20.0), vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + k / q + k * k;

        for (auto& channel : kWeight)
        {
            auto& s = channel[0];
            s = {};
            s.b0 = (vh + vb * k / q + k * k) / a0;
            s.b1 = 2.0 * (k * k - vh) / a0;
            s.b2 = (vh - vb * k / q + k * k) / a0;
            s.a1 = 2.0 * (k * k - 1.0) / a0;
            s.a2 = (1.0 - k / q + k * k) / a0;
        }
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double k = std::tan (kPi * f0 / sampleRate);
        const double a0 = 1.0 + k / q + k * k;

        for (auto& channel : kWeight)
        {
            auto& s = channel[1];
            s = {};
            s.b0 = 1.0;
            s.b1 = -2.0;
            s.b2 = 1.0;
            s.a1 = 2.0 * (k * k - 1.0) / a0;
            s.a2 = (1.0 - k / q + k * k) / a0;
        }
    }

    subBlockPosition = 0;
    subBlockEnergy = 0.0;
    recent.fill (0.0);
    recentPosition = 0;
    subBlocks = 0;
    for (auto& h : history) h.fill (0.0f);
    historyPosition = 0;
    meanSquare.fill (0.0);
    blockPeak.fill (0.0f);
    blockTruePeak.fill (0.0f);
    blockRmsHigh.fill (0.0f);
    blockRmsLow.fill (RangeHolder::kNone);
    inClip.fill (false);
    appliedResolutionMs = -1.0f;   // the coefficient is worked out at the end of the first block
    rmsCoefficient = 1.0 - std::exp (-1.0 / (0.3 * sampleRate));
    resetsSeen = resetRequests.load (std::memory_order_relaxed);
    clearMeasurements();
    momentary.store (kSilenceDb);
    shortTerm.store (kSilenceDb);
}

void MeterBus::clearMeasurements() noexcept
{
    gatingHistogram->clear();
    shortTermHistogram->clear();
    for (auto& c : curve) c.store (0u, std::memory_order_relaxed);
    clipTotal.fill (0u);
    for (auto& c : clips) c.store (0u, std::memory_order_relaxed);
    integrated.store (kSilenceDb, std::memory_order_relaxed);
    loudnessRange.store (0.0f, std::memory_order_relaxed);
    gated.store (false, std::memory_order_relaxed);
}

void MeterBus::process (float left, float right) noexcept
{
    const float input[2] = { left, right };

    for (size_t c = 0; c < 2; ++c)
    {
        const float x = std::isfinite (input[c]) ? input[c] : 0.0f;
        const float a = std::abs (x);

        if (a > blockPeak[c])
            blockPeak[c] = a;

        if (a >= kClipLevel)
        {
            if (! inClip[c])
            {
                ++clipTotal[c];
                inClip[c] = true;
            }
        }
        else
        {
            inClip[c] = false;
        }

        // true peak: the highest of the four interpolated values around this sample
        auto& h = history[c];
        h[static_cast<size_t> (historyPosition)] = x;
        h[static_cast<size_t> (historyPosition + kTaps)] = x;

        for (int phase = 0; phase < kPhases; ++phase)
        {
            const float* taps = interpolator.data() + phase * kTaps;
            float y = 0.0f;
            for (int m = 0; m < kTaps; ++m)
                y += taps[m] * h[static_cast<size_t> (historyPosition + kTaps - m)];

            if (std::abs (y) > blockTruePeak[c])
                blockTruePeak[c] = std::abs (y);
        }

        // RMS
        meanSquare[c] += rmsCoefficient * (static_cast<double> (x) * x - meanSquare[c]);
        const auto ms = static_cast<float> (meanSquare[c]);
        if (ms > blockRmsHigh[c]) blockRmsHigh[c] = ms;
        if (ms < blockRmsLow[c])  blockRmsLow[c] = ms;

        // loudness
        const double k = kWeight[c][1].run (kWeight[c][0].run (x));
        subBlockEnergy += k * k;
    }

    historyPosition = (historyPosition + 1) % kTaps;

    if (++subBlockPosition >= subBlockLength)
    {
        finishSubBlock (subBlockEnergy / subBlockLength);
        subBlockPosition = 0;
        subBlockEnergy = 0.0;
    }
}

void MeterBus::finishSubBlock (double power) noexcept
{
    auto& gating = *gatingHistogram;
    auto& shortTermValues = *shortTermHistogram;

    recentPosition = (recentPosition + 1) % kShortTermBlocks;
    recent[static_cast<size_t> (recentPosition)] = power;
    ++subBlocks;

    const auto meanOfLast = [this] (int wanted)
    {
        const int n = static_cast<int> (std::min<long long> (wanted, subBlocks));
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
            sum += recent[static_cast<size_t> ((recentPosition - i + kShortTermBlocks) % kShortTermBlocks)];
        return sum / n;
    };

    const double window = meanOfLast (kBlocksPerWindow);
    const float loudness = lufsFromPower (window);
    momentary.store (loudness, std::memory_order_relaxed);

    if (subBlocks >= kBlocksPerWindow)
    {
        if (loudness >= -60.0f)
            curve[static_cast<size_t> (std::min (static_cast<int> (loudness + 60.0f), kCurveBins - 1))].fetch_add (1u, std::memory_order_relaxed);

        bool discarded = loudness < -70.0f;

        if (! discarded)
            gating.add (loudness, window);

        uint64_t count = 0;
        double sum = 0.0;
        for (size_t b = 0; b < kHistogramBins; ++b)
        {
            count += gating.count[b];
            sum += gating.power[b];
        }

        if (count > 0)
        {
            const double relativeGate = lufsFromPower (sum / static_cast<double> (count)) - 10.0;
            uint64_t kept = 0;
            double keptSum = 0.0;

            for (int b = 0; b < kHistogramBins; ++b)
                if (centreOf (b) >= relativeGate)
                {
                    kept += gating.count[static_cast<size_t> (b)];
                    keptSum += gating.power[static_cast<size_t> (b)];
                }

            integrated.store (kept > 0 ? lufsFromPower (keptSum / static_cast<double> (kept)) : kSilenceDb, std::memory_order_relaxed);
            discarded = discarded || loudness < relativeGate;
        }

        gated.store (discarded, std::memory_order_relaxed);
    }

    if (subBlocks % 10 == 0)
    {
        const double window3s = meanOfLast (kShortTermBlocks);
        const float shortLoudness = lufsFromPower (window3s);
        shortTerm.store (shortLoudness, std::memory_order_relaxed);

        if (subBlocks >= kShortTermBlocks && shortLoudness >= -70.0f)
        {
            shortTermValues.add (shortLoudness, window3s);

            uint64_t count = 0;
            double sum = 0.0;
            for (size_t b = 0; b < kHistogramBins; ++b)
            {
                count += shortTermValues.count[b];
                sum += shortTermValues.power[b];
            }

            const double relativeGate = lufsFromPower (sum / static_cast<double> (count)) - 20.0;
            uint64_t kept = 0;
            for (int b = 0; b < kHistogramBins; ++b)
                if (centreOf (b) >= relativeGate)
                    kept += shortTermValues.count[static_cast<size_t> (b)];

            if (kept > 0)
            {
                const auto percentile = [&] (double fraction)
                {
                    const auto wanted = std::max<uint64_t> (1, static_cast<uint64_t> (std::ceil (fraction * static_cast<double> (kept))));
                    uint64_t seen = 0;
                    for (int b = 0; b < kHistogramBins; ++b)
                        if (centreOf (b) >= relativeGate)
                        {
                            seen += shortTermValues.count[static_cast<size_t> (b)];
                            if (seen >= wanted)
                                return centreOf (b);
                        }
                    return centreOf (kHistogramBins - 1);
                };

                loudnessRange.store (static_cast<float> (std::max (0.0, percentile (0.95) - percentile (0.10))), std::memory_order_relaxed);
            }
        }
    }
}

void MeterBus::endBlock() noexcept
{
    for (size_t c = 0; c < 2; ++c)
    {
        peak[c].update (blockPeak[c]);
        truePeak[c].update (blockTruePeak[c]);

        if (blockRmsLow[c] < RangeHolder::kNone)
            rmsPower[c].update (blockRmsHigh[c], blockRmsLow[c]);

        clips[c].store (clipTotal[c], std::memory_order_relaxed);

        blockPeak[c] = blockTruePeak[c] = blockRmsHigh[c] = 0.0f;
        blockRmsLow[c] = RangeHolder::kNone;
    }

    const float resolution = std::clamp (rmsMilliseconds.load (std::memory_order_relaxed), 10.0f, 1000.0f);
    if (resolution != appliedResolutionMs)
    {
        appliedResolutionMs = resolution;
        rmsCoefficient = 1.0 - std::exp (-1.0 / (static_cast<double> (resolution) * 0.001 * sampleRate));
    }

    const unsigned requests = resetRequests.load (std::memory_order_relaxed);
    if (requests != resetsSeen)
    {
        resetsSeen = requests;
        clearMeasurements();
    }
}
} // namespace ug

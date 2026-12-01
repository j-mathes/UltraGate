// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

// Allocation-free (after prepare()) DSP building blocks for UltraGate.
// Clean, artefact-free building blocks of the gate channel: the envelope, the
// delay, the filter, the modulation and the EQ.
namespace ug::dsp
{
inline constexpr float  kDenormalGuard = 1.0e-25f;
inline constexpr float  kTwoPi         = 6.283185307179586f;
inline constexpr double kTwoPiD        = 6.283185307179586476925286766559;

/** Parabolic sine-like LFO: phase in (-4, 4], output (4 - |p|) * p / 4 in [-1, 1], period = 8 / inc samples. */
struct ShapedLfo
{
    float phase = 0.0f;

    void reset() noexcept { phase = 0.0f; }

    float tick (float increment) noexcept
    {
        phase += increment;
        if (phase > 4.0f)
            phase -= 8.0f;
        return (4.0f - std::abs (phase)) * phase * 0.25f;
    }
};

/** One-pole parameter smoother (used for gains to avoid zipper noise). */
struct Smoother
{
    float value = 0.0f, target = 0.0f, coefficient = 0.01f;

    void prepare (double sampleRate, double seconds = 0.02) noexcept
    {
        coefficient = static_cast<float> (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
    }

    void snap (float v) noexcept { value = target = v; }
    void setTarget (float v) noexcept { target = v; }

    float next() noexcept
    {
        value += (target - value) * coefficient;
        return value;
    }
};

/** A value that moves to its goal with a time constant, and lands exactly on it (so a fade that has finished is exactly 0 or 1).
    Used to crossfade a switch. */
struct Fade
{
    float value = 0.0f, goal = 0.0f, coefficient = 0.02f;

    void prepare (double sampleRate, double seconds) noexcept
    {
        coefficient = static_cast<float> (1.0 - std::exp (-1.0 / (seconds * sampleRate)));
    }

    void snap (float v) noexcept { value = goal = v; }
    void setGoal (float v) noexcept { goal = v; }

    float next() noexcept
    {
        const float distance = goal - value;
        value = std::abs (distance) < 2.0e-3f ? goal : value + distance * coefficient;
        return value;
    }
};

/** Circular delay line with 4-point Hermite or linear read. Feedback uses the interpolated output. */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        size = std::max (16, maxDelaySamples) + 8;
        buffer.assign (static_cast<size_t> (size), 0.0f);
        writeIndex = 0;
    }

    void reset() noexcept
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writeIndex = 0;
    }

    float processHermite (float in, float feedback, float delaySamples) noexcept
    {
        const auto position = readPosition (delaySamples);
        const int   i0      = static_cast<int> (position);
        const float x       = static_cast<float> (position - i0);

        const float ym1 = buffer[static_cast<size_t> (wrap (i0 - 1))];
        const float y0  = buffer[static_cast<size_t> (i0)];
        const float y1  = buffer[static_cast<size_t> (wrap (i0 + 1))];
        const float y2  = buffer[static_cast<size_t> (wrap (i0 + 2))];

        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        const float out = ((c3 * x + c2) * x + c1) * x + y0;

        write ((kDenormalGuard + out) * feedback + in + kDenormalGuard);
        return out;
    }

    float processLinear (float in, float feedback, float delaySamples) noexcept
    {
        const auto position = readPosition (delaySamples);
        const int   i0      = static_cast<int> (position);
        const float x       = static_cast<float> (position - i0);

        const float y0  = buffer[static_cast<size_t> (i0)];
        const float y1  = buffer[static_cast<size_t> (wrap (i0 + 1))];
        const float out = y0 + (y1 - y0) * x;

        write ((kDenormalGuard + out) * feedback + in + kDenormalGuard);
        return out;
    }

private:
    double readPosition (float delaySamples) const noexcept
    {
        const double d = std::clamp (static_cast<double> (delaySamples), 3.0, static_cast<double> (size - 5));
        double p = static_cast<double> (writeIndex) - d;
        if (p < 0.0)
            p += static_cast<double> (size);
        return p;
    }

    int wrap (int i) const noexcept
    {
        if (i < 0)     i += size;
        if (i >= size) i -= size;
        return i;
    }

    void write (float v) noexcept
    {
        buffer[static_cast<size_t> (writeIndex)] = v;
        if (++writeIndex >= size)
            writeIndex = 0;
    }

    std::vector<float> buffer;
    int size = 0;
    int writeIndex = 0;
};

/** Chamberlin state-variable filter. */
struct StateVariableFilter
{
    float lp = 0.0f, bp = 0.0f;

    void reset() noexcept { lp = bp = 0.0f; }

    /** @param g  frequency coefficient (2*pi*fc/SR), @param q = 2 * (1 - resonance), @param mode 0 LP, 1 HP, 2 BP */
    float process (float x, float g, float q, int mode) noexcept
    {
        float low, high, band;
        processAll (x, g, q, low, high, band);
        return mode == 0 ? low : (mode == 1 ? high : band);
    }

    /** All three outputs at once, so that a change of mode can be a crossfade. */
    void processAll (float x, float g, float q, float& low, float& high, float& band) noexcept
    {
        lp += g * bp;
        const float hp = (x - lp) - q * bp;
        bp += g * hp;

        if (! std::isfinite (lp) || ! std::isfinite (bp))
        {
            lp = bp = 0.0f;
            low = high = band = 0.0f;
            return;
        }

        low = lp;
        high = hp;
        band = bp;
    }
};

/** Four cascaded first-order all-pass stages per channel with inverted feedback and an LFO-swept corner. */
class Phaser
{
public:
    void reset() noexcept
    {
        for (auto& c : channel)
            c = {};
        lfo.reset();
    }

    void process (float inL, float inR, float rate, float width, float depth,
                  float sampleRate, float lfoScale, float& outL, float& outR) noexcept
    {
        outL = processChannel (channel[0], inL, depth, sampleRate);
        outR = processChannel (channel[1], inR, depth, sampleRate);

        // LFO for the NEXT sample: opposite phase for the two channels.
        const float inc = (9.0e-5f * (3.98f * rate + 0.02f) + 2.0e-5f) * lfoScale;
        const float l01 = (lfo.tick (inc) + 1.0f) * 0.5f;
        const float range = 7800.0f * width + 100.0f;
        channel[0].freq = range * l01;
        channel[1].freq = range * (1.0f - l01);
    }

private:
    struct Channel
    {
        float a[4] {}, b[4] {};
        float y4 = 0.0f;
        float freq = 0.0f;
    };

    static float processChannel (Channel& c, float in, float depth, float sampleRate) noexcept
    {
        const float w = kTwoPi * c.freq / sampleRate;
        const float coefficient = (1.0f - w) / (1.0f + w);

        float x = in - 0.999999f * depth * (1.2e-7f + c.y4);   // fixed negative feedback
        for (int j = 0; j < 4; ++j)
        {
            const float next = (x + c.a[j]) * coefficient - c.b[j];
            c.b[j] = x;
            c.a[j] = next;
            x = next;
        }

        if (! std::isfinite (x))
        {
            c = {};
            return 0.0f;
        }

        c.y4 = x;
        return x;   // 100 % all-pass output, no dry path
    }

    Channel channel[2];
    ShapedLfo lfo;
};

/** 3-band EQ built from three one-pole low-passes.
    Define ULTRAGATE_FLAT_EQ=1 for the flat-at-unity variant. */
struct Eq3
{
    float z1 = 0.0f, z2 = 0.0f, z3 = 0.0f;

    void reset() noexcept { z1 = z2 = z3 = 0.0f; }

    float process (float x, float k1, float k2, float k3, float gb, float gm, float gt) noexcept
    {
        z1 += (x - z1) * k1 + kDenormalGuard;
        z2 += (x - z2) * k2 + kDenormalGuard;
        z3 += (x - z3) * k3 + kDenormalGuard;

       #if defined (ULTRAGATE_FLAT_EQ) && ULTRAGATE_FLAT_EQ
        return (x - z1) * gt + (z1 - z2) * gm + z2 * gb + kDenormalGuard;
       #else
        return (x - z1) * gt
             + (z1 - z2) * (0.5f * gt + gm)
             + (z2 - z3) * (0.5f * gm + gb)
             + z3 * gb
             + kDenormalGuard;
       #endif
    }
};

/** Rational soft-clip: y = k / (0.28 k^2 + 1) * (1 - amount / 2), k = x (1 + 30 amount). */
inline float drive (float x, float amount) noexcept
{
    if (amount < 0.001f)
        return x;

    const float a = amount * 30.0f + 1.0e-5f;
    const float k = x * (1.0f + a);
    const float w = k / (0.28f * k * k + 1.0f) + kDenormalGuard;
    return w * (1.0f - 0.5f * amount);
}

/** A soft clip for the output: the signal is left alone up to `knee`, and above it the peaks are bent smoothly towards 1.0
    (y = knee + (1 - knee) tanh ((|x| - knee) / (1 - knee))), which has the same slope as the signal at the knee, so there is no
    corner, and never reaches 1.0 for any sensible input. Odd, so it is symmetrical. */
inline float softClip (float x, float knee = 0.7f) noexcept
{
    const float magnitude = std::abs (x);
    if (magnitude <= knee)
        return x;

    const float room = 1.0f - knee;
    const float y = knee + room * std::tanh ((magnitude - knee) / room);
    return x < 0.0f ? -y : y;
}

/** 2x oversampling around a memoryless stage (the Drive), with no latency to report.

    The filters are two-path polyphase all-pass IIR half-band filters (a half-band low-pass is
    H(z) = 0.5 (A0(z^2) + z^-1 A1(z^2)), each A a chain of first-order all-pass sections), designed as an elliptic half-band
    of 7 sections with a transition from 0.2 to 0.3 of the 2x rate: flat in the pass band, at least 90 dB down from 0.3 of the
    2x rate (28.8 kHz at 48 kHz). The coefficients come from the closed-form design of Valenzuela and Constantinides (the
    algorithm of the HIIR library), worked out offline.

    A sample goes up through both paths (giving two samples at twice the rate), the stage runs on each, and the two come back
    down through the same filters. With a stage that does nothing the whole is an all-pass: unity gain at every frequency and a
    small phase shift that grows towards Nyquist. */
class HalfbandOversampler
{
public:
    void reset() noexcept { *this = HalfbandOversampler(); }

    /** One sample through `shape`, called twice (once per sample at the doubled rate). */
    template <typename Shaper>
    float process (float x, Shaper&& shape) noexcept
    {
        const float first  = shape (run (upA, kCoefA, x));    // the sample at the even position of the doubled rate
        const float second = shape (run (upB, kCoefB, x));    // and the one after it
        return 0.5f * (run (downA, kCoefA, second) + run (downB, kCoefB, first));
    }

private:
    static constexpr int kPathA = 4, kPathB = 3;
    static constexpr float kCoefA[kPathA] = { 0.04572814801623312f, 0.3325011117394731f, 0.6632020224193995f, 0.933855803744628f };
    static constexpr float kCoefB[kPathB] = { 0.16808754571240941f, 0.5044857502829326f, 0.8037808679111226f };

    template <int N>
    struct Path { float x1[N] {}, y1[N] {}; };

    /** A chain of first-order all-pass sections, y = a (x - y1) + x1. */
    template <int N>
    static float run (Path<N>& path, const float (&coefficients)[N], float x) noexcept
    {
        for (int i = 0; i < N; ++i)
        {
            const float y = coefficients[i] * (x - path.y1[i]) + path.x1[i];
            path.x1[i] = x;
            path.y1[i] = y;
            x = y;
        }
        return x;
    }

    Path<kPathA> upA, downA;
    Path<kPathB> upB, downB;
};
} // namespace ug::dsp

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "Animator.h"

#include <algorithm>
#include <cmath>

namespace ug
{
namespace animator
{
namespace
{
    constexpr double kTwoPi = 6.283185307179586;
    constexpr double kPi = 3.141592653589793;

    double wrap (double phase) noexcept
    {
        if (! std::isfinite (phase))
            return 0.0;

        return phase - std::floor (phase);
    }

    /** 0 up to 1 and back down again over one trip. */
    double triangle (double t) noexcept
    {
        return 1.0 - std::abs (2.0 * t - 1.0);
    }

    std::pair<float, float> polyline (const double (*points)[2], int count, double t) noexcept
    {
        const double s = t * count;
        const int i = std::min (count - 1, static_cast<int> (s));
        const double f = s - i;
        const int j = (i + 1) % count;
        return { static_cast<float> (points[i][0] + (points[j][0] - points[i][0]) * f), static_cast<float> (points[i][1] + (points[j][1] - points[i][1]) * f) };
    }

    std::pair<float, float> rose (int petalFactor, double thetaSpan, double t) noexcept
    {
        const double theta = thetaSpan * t;
        const double r = std::cos (petalFactor * theta);
        return { static_cast<float> (0.5 + 0.5 * r * std::cos (theta)), static_cast<float> (0.5 + 0.5 * r * std::sin (theta)) };
    }

    std::pair<float, float> lissajous (double a, double b, double delta, double t) noexcept
    {
        return { static_cast<float> (0.5 + 0.5 * std::sin (kTwoPi * a * t + delta)), static_cast<float> (0.5 + 0.5 * std::sin (kTwoPi * b * t)) };
    }
}

juce::String pathName (int path)
{
    static const char* const names[kNumAnimatorPaths] = { "Square", "Circle", "Triangle", "Diagonal", "Wave", "Multi-wave", "Figure eight",
                                                           "Lissajous 3:2", "Lissajous 3:4", "Rose 3", "Rose 4", "Rose 5" };
    return juce::isPositiveAndBelow (path, kNumAnimatorPaths) ? names[path] : "";
}

std::pair<float, float> pointAt (int path, double phase) noexcept
{
    const double t = wrap (phase);

    switch (path)
    {
        case 0:   // the square: round the four corners (1, 2, 4, 3)
        {
            static const double points[4][2] = { { 0.0, 0.0 }, { 1.0, 0.0 }, { 1.0, 1.0 }, { 0.0, 1.0 } };
            return polyline (points, 4, t);
        }
        case 1:   // the circle, from the top
            return { static_cast<float> (0.5 + 0.5 * std::sin (kTwoPi * t)), static_cast<float> (0.5 - 0.5 * std::cos (kTwoPi * t)) };
        case 2:   // the triangle, from the top
        {
            static const double points[3][2] = { { 0.5, 0.0 }, { 1.0, 1.0 }, { 0.0, 1.0 } };
            return polyline (points, 3, t);
        }
        case 3:   // the diagonal, from corner 1 to corner 4 and back
        {
            const auto u = static_cast<float> (triangle (t));
            return { u, u };
        }
        case 4:   // a wave across the pad and back along its mirror image
            return { static_cast<float> (triangle (t)), static_cast<float> (0.5 + 0.4 * std::sin (kTwoPi * 2.0 * t)) };
        case 5:   // three waves across and back
            return { static_cast<float> (triangle (t)), static_cast<float> (0.5 + 0.3 * std::sin (kTwoPi * 6.0 * t)) };
        case 6:   return lissajous (1.0, 2.0, 0.0, t);                         // the figure eight
        case 7:   return lissajous (3.0, 2.0, kPi * 0.5, t);
        case 8:   return lissajous (3.0, 4.0, kPi * 0.5, t);
        case 9:   return rose (3, kPi, t);                                      // three petals
        case 10:  return rose (2, kTwoPi, t);                                   // four petals
        case 11:  return rose (5, kPi, t);                                      // five petals
        default:  break;
    }

    return { 0.5f, 0.5f };
}

std::pair<float, float> position (const AnimatorSettings& settings, double phase) noexcept
{
    return makeShape (settings).at (phase);
}

namespace
{
    constexpr double kDegrees = 3.141592653589793 / 180.0;

    float quantisedValue (float v, float low, float high, float fallback) noexcept
    {
        if (! std::isfinite (v))
            return fallback;

        return static_cast<float> (std::round (static_cast<double> (std::min (high, std::max (low, v))) * 1.0e4) / 1.0e4);
    }
}

AnimatorSettings sanitised (AnimatorSettings s) noexcept
{
    s.path = std::min (kNumAnimatorPaths - 1, std::max (0, s.path));
    s.bars = std::min (kNumTripLengths - 1, std::max (0, s.bars));
    s.hz = quantisedHz (s.hz);
    s.size = quantisedValue (s.size, kMinSize, 1.0f, 1.0f);
    s.stretch = quantisedValue (s.stretch, -kMaxStretch, kMaxStretch, 0.0f);

    if (std::isfinite (s.rotate))
    {
        double degrees = std::fmod (static_cast<double> (s.rotate) + 180.0, 360.0);
        degrees = (degrees < 0.0 ? degrees + 360.0 : degrees) - 180.0;
        s.rotate = quantisedValue (static_cast<float> (degrees), -180.0f, 180.0f, 0.0f);
    }
    else
    {
        s.rotate = 0.0f;
    }

    s.moveX = quantisedValue (s.moveX, -1.0f, 1.0f, 0.0f);
    s.moveY = quantisedValue (s.moveY, -1.0f, 1.0f, 0.0f);

    if (std::isfinite (s.start))
    {
        const double wrapped = static_cast<double> (s.start) - std::floor (static_cast<double> (s.start));
        s.start = quantisedValue (static_cast<float> (wrapped), 0.0f, 1.0f, 0.0f);
        if (s.start >= 1.0f)
            s.start = 0.0f;
    }
    else
    {
        s.start = 0.0f;
    }

    return s;
}

Shape makeShape (const AnimatorSettings& in) noexcept
{
    const auto s = sanitised (in);
    Shape sh;
    sh.path = s.path;
    sh.reverse = s.reverse;
    sh.flip = s.flip;
    sh.start = static_cast<double> (s.start);
    sh.plain = s.isPlainShape();

    constexpr int n = 1024;   // (a corner of the triangle or the square can fall between samples: this keeps the error well under a thousandth of the pad)
    const float mirror = s.flip ? -1.0f : 1.0f;

    // how far the path as it is drawn reaches from the middle of the pad
    float bx = 0.0f, by = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const auto p = pointAt (s.path, static_cast<double> (i) / n);
        bx = std::max (bx, std::abs (p.first - 0.5f));
        by = std::max (by, std::abs (p.second - 0.5f));
    }
    sh.baseHalfX = std::max (bx, 0.05f);
    sh.baseHalfY = std::max (by, 0.05f);

    // the transform at SIZE 1: turned after it is stretched
    const float sx1 = s.stretch >= 0.0f ? 1.0f : 1.0f + s.stretch;
    const float sy1 = s.stretch <= 0.0f ? 1.0f : 1.0f - s.stretch;
    const float angle = static_cast<float> (static_cast<double> (s.rotate) * kDegrees);
    sh.cosA = std::cos (angle);
    sh.sinA = std::sin (angle);
    const float a00 = sh.cosA * sx1, a01 = -sh.sinA * sy1, a10 = sh.sinA * sx1, a11 = sh.cosA * sy1;

    float hx = 0.0f, hy = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const auto p = pointAt (s.path, static_cast<double> (i) / n);
        const float lx = (p.first - 0.5f) * mirror, ly = p.second - 0.5f;
        hx = std::max (hx, std::abs (a00 * lx + a01 * ly));
        hy = std::max (hy, std::abs (a10 * lx + a11 * ly));
    }

    sh.fit = std::min ({ 1.0f, hx > 1.0e-6f ? 0.5f / hx : 1.0f, hy > 1.0e-6f ? 0.5f / hy : 1.0f });
    const float f = s.size * sh.fit;
    sh.m00 = f * a00;
    sh.m01 = f * a01;
    sh.m10 = f * a10;
    sh.m11 = f * a11;
    sh.halfX = f * sx1 * sh.baseHalfX;
    sh.halfY = f * sy1 * sh.baseHalfY;

    // the room that is left on each side
    float minX = 0.0f, maxX = 0.0f, minY = 0.0f, maxY = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const auto p = pointAt (s.path, static_cast<double> (i) / n);
        const float lx = (p.first - 0.5f) * mirror, ly = p.second - 0.5f;
        const float x = sh.m00 * lx + sh.m01 * ly, y = sh.m10 * lx + sh.m11 * ly;
        minX = std::min (minX, x);
        maxX = std::max (maxX, x);
        minY = std::min (minY, y);
        maxY = std::max (maxY, y);
    }

    sh.roomPosX = std::max (0.0f, 0.5f - maxX);
    sh.roomNegX = std::max (0.0f, 0.5f + minX);
    sh.roomPosY = std::max (0.0f, 0.5f - maxY);
    sh.roomNegY = std::max (0.0f, 0.5f + minY);

    // MOVE Y is up when it is above 0
    sh.centreX = 0.5f + (s.moveX >= 0.0f ? s.moveX * sh.roomPosX : s.moveX * sh.roomNegX);
    sh.centreY = 0.5f + (s.moveY >= 0.0f ? -s.moveY * sh.roomNegY : -s.moveY * sh.roomPosY);
    return sh;
}

std::pair<float, float> Shape::at (double phase) const noexcept
{
    const double t = (reverse ? 1.0 - wrap (phase) : phase) + start;
    const auto p = pointAt (path, t);

    if (plain)
        return p;

    const float lx = (p.first - 0.5f) * (flip ? -1.0f : 1.0f), ly = p.second - 0.5f;
    return { std::min (1.0f, std::max (0.0f, centreX + m00 * lx + m01 * ly)), std::min (1.0f, std::max (0.0f, centreY + m10 * lx + m11 * ly)) };
}

std::pair<float, float> Shape::framePoint (float lx, float ly) const noexcept
{
    return { centreX + cosA * lx - sinA * ly, centreY + sinA * lx + cosA * ly };
}

AnimatorSettings movedTo (const AnimatorSettings& in, float padX, float padY) noexcept
{
    auto s = sanitised (in);
    const auto sh = makeShape (s);
    const float shiftX = padX - 0.5f, shiftY = padY - 0.5f;

    const auto share = [] (float shift, float roomPositive, float roomNegative)
    {
        const float room = shift >= 0.0f ? roomPositive : roomNegative;
        return room > 1.0e-4f ? std::min (1.0f, std::abs (shift) / room) * (shift >= 0.0f ? 1.0f : -1.0f) : 0.0f;
    };

    s.moveX = share (shiftX, sh.roomPosX, sh.roomNegX);
    s.moveY = -share (shiftY, sh.roomPosY, sh.roomNegY);   // up is positive
    return sanitised (s);
}

AnimatorSettings rotatedTo (const AnimatorSettings& in, float padX, float padY, float snapDegrees) noexcept
{
    auto s = sanitised (in);
    const auto sh = makeShape (s);
    const float dx = padX - sh.centreX, dy = padY - sh.centreY;

    if (std::hypot (dx, dy) < 1.0e-3f)
        return s;

    double degrees = std::atan2 (static_cast<double> (dx), static_cast<double> (-dy)) / kDegrees;   // the handle is above the frame: straight up is 0 degrees

    if (snapDegrees > 0.0f)
        degrees = std::round (degrees / static_cast<double> (snapDegrees)) * static_cast<double> (snapDegrees);

    s.rotate = static_cast<float> (degrees);
    return sanitised (s);
}

AnimatorSettings scaledTo (const AnimatorSettings& in, float padX, float padY, bool keepRatio) noexcept
{
    auto s = sanitised (in);
    const auto sh = makeShape (s);
    const float dx = padX - sh.centreX, dy = padY - sh.centreY;
    const float lx = sh.cosA * dx + sh.sinA * dy, ly = -sh.sinA * dx + sh.cosA * dy;   // in the frame's own axes
    const float ex = std::max (std::abs (lx), 0.002f), ey = std::max (std::abs (ly), 0.002f);

    if (keepRatio)
    {
        const float current = std::max (std::hypot (sh.halfX, sh.halfY), 1.0e-4f);
        s.size = s.size * std::hypot (ex, ey) / current;
        return sanitised (s);
    }

    // the width and height the frame is pulled to, as shares of the path as it is drawn: the stretch is their ratio, the size what is left
    const float widthShare = ex / sh.baseHalfX, heightShare = ey / sh.baseHalfY;
    const float ratio = heightShare / widthShare;
    s.stretch = ratio <= 1.0f ? 1.0f - ratio : 1.0f / ratio - 1.0f;
    s.stretch = std::min (kMaxStretch, std::max (-kMaxStretch, s.stretch));

    auto probe = s;
    probe.size = 1.0f;
    const auto atFullSize = makeShape (sanitised (probe));
    const float sx1 = s.stretch >= 0.0f ? 1.0f : 1.0f + s.stretch;
    s.size = (widthShare / sx1) / std::max (atFullSize.fit, 1.0e-4f);
    return sanitised (s);
}

AnimatorSettings plainShape (AnimatorSettings s, bool includeStart) noexcept
{
    s.size = 1.0f;
    s.stretch = 0.0f;
    s.rotate = 0.0f;
    s.moveX = 0.0f;
    s.moveY = 0.0f;
    s.flip = false;

    if (includeStart)
        s.start = 0.0f;

    return s;
}

double tripBars (int index) noexcept
{
    static const double bars[kNumTripLengths] = { 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
    return bars[std::min (kNumTripLengths - 1, std::max (0, index))];
}

juce::String tripText (int index)
{
    static const char* const text[kNumTripLengths] = { "1/4 bar", "1/2 bar", "1 bar", "2 bars", "4 bars", "8 bars", "16 bars", "32 bars" };
    return text[std::min (kNumTripLengths - 1, std::max (0, index))];
}

juce::String hzText (float hz)
{
    return juce::String (hz, hz < 1.0f ? 2 : 1) + " Hz";
}

juce::String speedText (const AnimatorSettings& settings)
{
    return settings.sync ? tripText (settings.bars) : hzText (settings.hz);
}

float quantisedHz (float hz) noexcept
{
    const double clamped = std::isfinite (hz) ? std::min (static_cast<double> (kMaxHz), std::max (static_cast<double> (kMinHz), static_cast<double> (hz))) : 0.25;
    return static_cast<float> (std::round (clamped * 1.0e4) / 1.0e4);
}

double Engine::advance (const AnimatorSettings& s, const Block& b, bool enabled) noexcept
{
    const bool patternChanged = primed && b.pattern != lastPattern;
    const bool started = b.playing && ! wasPlaying;
    const bool switchedOn = enabled && ! wasOn;
    const bool modeChanged = primed && s.mode != lastMode;

    lastPattern = b.pattern;
    wasPlaying = b.playing;
    wasOn = enabled;
    lastMode = s.mode;
    primed = true;

    if (! enabled)
        return current;

    const double barPosition = std::isfinite (b.bars) ? b.bars : 0.0;
    const bool retriggers = s.mode == AnimatorMode::retrigger;
    const bool reanchor = retriggers && (patternChanged || started || switchedOn || modeChanged);

    if (reanchor || switchedOn)
    {
        clockBars = 0.0;
        clockSeconds = 0.0;
        anchorBars = barPosition;
    }

    double live = 0.0;

    if (s.sync)
    {
        const double local = b.playing ? (retriggers ? barPosition - anchorBars : barPosition) : clockBars;
        live = local / tripBars (s.bars);
        clockBars = local + b.blockBars;   // a stop carries on from here
    }
    else
    {
        live = clockSeconds * static_cast<double> (quantisedHz (s.hz));
        clockSeconds += b.blockSeconds;
    }

    const bool frozen = s.mode == AnimatorMode::freeze;

    if (frozen)
    {
        if (! wasFrozen)
            held = current;

        current = held;
    }
    else
    {
        current = wrap (live);
    }

    wasFrozen = frozen;
    return current;
}
} // namespace animator
} // namespace ug

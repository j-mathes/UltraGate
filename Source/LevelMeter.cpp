// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "LevelMeter.h"

#include <algorithm>
#include <cmath>

#include "UltraGateLookAndFeel.h"

namespace ug
{
// ---------------------------------------------------------------------------
// MeterDisplay
// ---------------------------------------------------------------------------
void MeterDisplay::Range::follow (float lowest, float highest, float step) noexcept
{
    if (! primed)
    {
        low = lowest;
        high = highest;
        primed = true;
        return;
    }

    if (highest > high) high = highest; else high += (highest - high) * step;
    if (lowest < low)   low = lowest;   else low += (lowest - low) * step;
}

float MeterDisplay::toDb (float amplitude) noexcept
{
    return amplitude > 1.0e-6f ? std::max (kNone, 20.0f * std::log10 (amplitude)) : kNone;
}

float MeterDisplay::powerToDb (float power) noexcept
{
    return power > 1.0e-12f ? std::max (kNone, 10.0f * std::log10 (power)) : kNone;
}

void MeterDisplay::update (MeterBus& bus, const MeterSettings& s)
{
    const float fall = static_cast<float> (s.releaseDbPerSecond) * kTickMs / 1000.0f;
    const float step = 1.0f - std::exp (-kTickMs / static_cast<float> (s.rangeInertiaMs));
    const int hold = std::max (100, s.peakHoldMs);

    for (size_t c = 0; c < 2; ++c)
    {
        auto& ch = channel[c];
        const float digital = bus.peak[c].take();
        const float oversampled = std::max (digital, bus.truePeak[c].take());
        const float db = toDb (s.peakKind == MeterSettings::PeakKind::truePeak ? oversampled : digital);

        ch.peakDb = db >= ch.peakDb ? db : std::max (db, ch.peakDb - fall);

        if (db >= ch.holdDb)
        {
            ch.holdDb = db;
            ch.holdLeftMs = s.peakHoldMs;
        }
        else if (ch.holdLeftMs > 0)
        {
            ch.holdLeftMs = std::max (0, ch.holdLeftMs - static_cast<int> (kTickMs));
        }
        else
        {
            ch.holdDb = std::max (db, ch.holdDb - fall);
        }

        ch.maxPeakDb = std::max (ch.maxPeakDb, db);
        ch.clips = bus.clips[c].load (std::memory_order_relaxed);

        if (digital >= MeterBus::kClipLevel)
            ch.clipped = true;

        truePeakMaxDb = std::max (truePeakMaxDb, toDb (oversampled));
        if (oversampled >= MeterBus::kClipLevel)
            peakLedMs = hold;

        const auto rms = bus.rmsPower[c].take();
        if (rms.min < RangeHolder::kNone)
        {
            const float high = powerToDb (rms.max), low = powerToDb (rms.min);
            ch.rmsDb = high >= ch.rmsDb ? high : std::max (high, ch.rmsDb - fall);
            ch.maxRmsDb = std::max (ch.maxRmsDb, high);
            ch.rmsRange.follow (low, high, step);
        }
    }

    momentary = bus.momentary.load (std::memory_order_relaxed);
    shortTerm = bus.shortTerm.load (std::memory_order_relaxed);
    integrated = bus.integrated.load (std::memory_order_relaxed);
    loudnessRange = bus.loudnessRange.load (std::memory_order_relaxed);

    if (momentary > -70.0f)
    {
        momentaryMax = std::max (momentaryMax, momentary);
        momentaryRange.follow (momentary, momentary, step);
    }

    if (shortTerm > -70.0f)
    {
        shortTermMax = std::max (shortTermMax, shortTerm);
        shortTermRange.follow (shortTerm, shortTerm, step);
    }

    gateLedMs = bus.gated.load (std::memory_order_relaxed) ? 300 : std::max (0, gateLedMs - static_cast<int> (kTickMs));
    gateLit = gateLedMs > 0;
    peakLedMs = std::max (0, peakLedMs - static_cast<int> (kTickMs));
    truePeakLit = peakLedMs > 0;

    uint32_t highest = 1;
    std::array<uint32_t, MeterBus::kCurveBins> counts {};
    for (size_t i = 0; i < counts.size(); ++i)
    {
        counts[i] = bus.curve[i].load (std::memory_order_relaxed);
        highest = std::max (highest, counts[i]);
    }
    for (size_t i = 0; i < counts.size(); ++i)
        curve[i] = static_cast<float> (counts[i]) / static_cast<float> (highest);
}

void MeterDisplay::reset()
{
    for (auto& ch : channel)
    {
        ch.holdDb = kNone;
        ch.holdLeftMs = 0;
        ch.maxPeakDb = kNone;
        ch.clips = 0;
        ch.clipped = false;
        ch.maxRmsDb = kNone;
        ch.rmsRange.reset();
    }

    integrated = kNone;
    loudnessRange = 0.0f;
    momentaryMax = shortTermMax = truePeakMaxDb = kNone;
    momentaryRange.reset();
    shortTermRange.reset();
    gateLit = truePeakLit = false;
    peakLedMs = gateLedMs = 0;
    curve.fill (0.0f);
}

// ---------------------------------------------------------------------------
// Scales and zones
// ---------------------------------------------------------------------------
namespace meterscale
{
    float vuReferenceDb (MeterSettings::VuMode mode) noexcept
    {
        switch (mode)
        {
            case MeterSettings::VuMode::k20: return -20.0f;
            case MeterSettings::VuMode::k14: return -14.0f;
            case MeterSettings::VuMode::k12: return -12.0f;
            case MeterSettings::VuMode::standard: break;
        }
        return 0.0f;
    }

    Zones levelZones (MeterSettings::VuMode mode) noexcept
    {
        if (mode == MeterSettings::VuMode::standard)
            return { -12.0f, -3.0f };

        const float zero = vuReferenceDb (mode);
        return { zero, zero + 4.0f };
    }

    Zones loudnessZones (const MeterSettings& s) noexcept
    {
        const float target = static_cast<float> (s.targetLufs);
        return { target + static_cast<float> (s.toleranceTenths) / 10.0f, target + 9.0f };
    }

    std::pair<float, float> loudnessAxis (MeterSettings::LoudnessScale scale) noexcept
    {
        switch (scale)
        {
            case MeterSettings::LoudnessScale::ebu9:     return { -41.0f, -14.0f };
            case MeterSettings::LoudnessScale::absolute: return { -60.0f, 0.0f };
            case MeterSettings::LoudnessScale::ebu18:    break;
        }
        return { -59.0f, -5.0f };
    }

    juce::String text (float db)
    {
        return db <= -99.0f ? juce::String ("--") : juce::String (db, 1);
    }

    float position (float value, float lowest, float highest) noexcept
    {
        return highest > lowest ? juce::jlimit (0.0f, 1.0f, (value - lowest) / (highest - lowest)) : 0.0f;
    }

    void drawBar (juce::Graphics& g, juce::Rectangle<float> area, float value, float lowest, float highest, Zones zones)
    {
        using namespace ug::theme;

        g.setColour (cellOff);
        g.fillRoundedRectangle (area, juce::jmin (1.5f, area.getHeight() * 0.4f));

        struct Zone { float lo, hi; juce::Colour colour; };
        const Zone list[] = { { lowest, zones.amberFrom, cyan }, { zones.amberFrom, zones.dangerFrom, amber },
                              { zones.dangerFrom, highest, danger } };

        for (const auto& zone : list)
        {
            if (value <= zone.lo)
                break;

            const float from = position (zone.lo, lowest, highest), to = position (juce::jmin (value, zone.hi), lowest, highest);
            g.setColour (zone.colour);
            g.fillRect (area.getX() + from * area.getWidth(), area.getY(), (to - from) * area.getWidth(), area.getHeight());
        }
    }
}

// ---------------------------------------------------------------------------
// LevelMeterComponent
// ---------------------------------------------------------------------------
LevelMeterComponent::LevelMeterComponent (MeterBus& input, MeterBus& output)
    : buses { &input, &output }
{
    settings = Settings::meters();
    setSize (kWidth, kHeight);
    setTitle ("Level meters");
    setDescription ("Input and output level or loudness");
    setSettings (settings);
}

LevelMeterComponent::~LevelMeterComponent()
{
    stopTimer();
}

void LevelMeterComponent::setSettings (const MeterSettings& newSettings)
{
    settings = newSettings;

    for (auto* bus : buses)
        bus->setRmsResolutionMs (static_cast<float> (settings.vuResolutionMs));

    updateTooltip();
    repaint();
}

void LevelMeterComponent::updateTooltip()
{
    setTooltip ("Input (IN) and output (OUT) meters. LEVEL, top row: the RMS (VU) bar of the left channel over the right, with the peak behind it and a tick that "
                "holds the peak; the number is the highest peak in dB since the last reset. LUFS, bottom row: the momentary loudness over the short-term "
                "loudness; the number is the integrated loudness. Click to reset, double-click or right-click for more.");
}

void LevelMeterComponent::refresh()
{
    for (size_t i = 0; i < 2; ++i)
        displays[i].update (*buses[i], settings);

    repaint();
}

void LevelMeterComponent::resetAll()
{
    for (size_t i = 0; i < 2; ++i)
    {
        displays[i].reset();
        buses[i]->requestReset();
    }

    repaint();
}

void LevelMeterComponent::timerCallback()
{
    stopTimer();
    resetAll();
}

void LevelMeterComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        showMenu();
        return;
    }

    if (e.getNumberOfClicks() >= 2)
    {
        stopTimer();   // the first click of this double-click has not reset anything yet
        if (onOpenPanel)
            onOpenPanel();
        return;
    }

    startTimer (juce::MouseEvent::getDoubleClickTimeout() + 40);
}

void LevelMeterComponent::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Open the meters (SETTINGS | METERS)...");
    menu.addItem (2, "Reset meters");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                        [safe = juce::Component::SafePointer<LevelMeterComponent> (this)] (int choice)
    {
        if (safe == nullptr || choice == 0)
            return;

        if (choice == 1)
        {
            if (safe->onOpenPanel) safe->onOpenPanel();
        }
        else if (choice == 2)
        {
            safe->resetAll();
        }
    });
}

void LevelMeterComponent::paint (juce::Graphics& g)
{
    using namespace ug::theme;

    const float rowHeight = static_cast<float> (kRowHeight);

    for (int kind = 0; kind < 2; ++kind)
    {
        const float top = static_cast<float> (kind) * (rowHeight + static_cast<float> (kRowGap));
        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (rowHeight * 0.6f, true));   // every pass: paintRow changes the font, and LEVEL and LUFS must be the same size as IN and OUT
        g.drawText (kind == 0 ? "LEVEL" : "LUFS", juce::Rectangle<float> (0.0f, top, static_cast<float> (kLabelWidth), rowHeight),
                    juce::Justification::centredLeft, false);

        paintRow (g, { static_cast<float> (kLabelWidth), top, static_cast<float> (getWidth() - kLabelWidth), rowHeight }, kind == 0);
    }
}

/** One row: IN and OUT, each with its two bars and its number. `level` shows the peak and RMS of the left and right channel and the highest peak;
    otherwise the momentary and short-term loudness and the integrated loudness. */
void LevelMeterComponent::paintRow (juce::Graphics& g, juce::Rectangle<float> bounds, bool level)
{
    using namespace ug::theme;

    const float w = bounds.getWidth(), h = bounds.getHeight();
    const float gap = w * 0.027f, groupWidth = (w - gap) * 0.5f;
    const float labelWidth = groupWidth * 0.17f, readoutWidth = groupWidth * 0.30f, pad = h * 0.125f, markerWidth = h * 0.125f;
    const float barWidth = groupWidth - labelWidth - readoutWidth - markerWidth - 2.0f * pad;
    const float barHeight = h * 0.25f, firstBarY = h * 0.19f, rowPitch = h * 0.375f;

    const auto levelZones = meterscale::levelZones (settings.vuMode);
    const auto loudnessZones = meterscale::loudnessZones (settings);
    const auto [axisLow, axisHigh] = meterscale::loudnessAxis (settings.loudnessScale);
    const float lowest = level ? kFloorDb : axisLow, highest = level ? 0.0f : axisHigh;

    for (int group = 0; group < 2; ++group)
    {
        const auto& display = displays[static_cast<size_t> (group)];
        const float x0 = bounds.getX() + static_cast<float> (group) * (groupWidth + gap);

        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (h * 0.6f, true));
        g.drawText (group == 0 ? "IN" : "OUT", juce::Rectangle<float> (x0, bounds.getY(), labelWidth, h), juce::Justification::centredLeft, false);

        for (int row = 0; row < 2; ++row)
        {
            const float x = x0 + labelWidth;
            const float y = bounds.getY() + firstBarY + static_cast<float> (row) * rowPitch;
            const juce::Rectangle<float> area (x, y, barWidth, barHeight);

            if (level)
            {
                const auto& ch = display.channel[static_cast<size_t> (row)];

                meterscale::drawBar (g, area, ch.rmsDb, lowest, highest, levelZones);

                // the peak: a dim bar behind the RMS bar, and a tick that holds it
                g.setColour (textDim.withAlpha (0.45f));
                const float peakTo = meterscale::position (ch.peakDb, lowest, highest) * barWidth;
                const float rmsTo = meterscale::position (ch.rmsDb, lowest, highest) * barWidth;
                if (peakTo > rmsTo)
                    g.fillRect (x + rmsTo, y, peakTo - rmsTo, barHeight);

                if (ch.holdDb > lowest + 1.0f)
                {
                    g.setColour (textPrimary);
                    g.fillRect (x + juce::jmin (meterscale::position (ch.holdDb, lowest, highest) * barWidth, barWidth - 1.5f), y, 1.5f, barHeight);
                }

                if (ch.clipped)
                {
                    g.setColour (danger);
                    g.fillRect (x + barWidth + 0.5f, y, markerWidth, barHeight);
                }
            }
            else
            {
                meterscale::drawBar (g, area, row == 0 ? display.momentary : display.shortTerm, lowest, highest, loudnessZones);
            }
        }

        // the number: the highest peak (level), or the integrated loudness
        juce::String text;
        auto colour = textSecondary;

        if (level)
        {
            const float peak = std::max (display.channel[0].maxPeakDb, display.channel[1].maxPeakDb);
            text = meterscale::text (peak);
            if (display.channel[0].clipped || display.channel[1].clipped)
                colour = danger;
        }
        else
        {
            text = meterscale::text (display.integrated);
            const float target = static_cast<float> (settings.targetLufs), tolerance = static_cast<float> (settings.toleranceTenths) / 10.0f;
            if (display.integrated > -99.0f)
                colour = std::abs (display.integrated - target) <= tolerance ? cyan : danger;
        }

        g.setColour (colour);
        g.setFont (UltraGateLookAndFeel::uiFont (h * 0.6f, true));
        g.drawText (text, juce::Rectangle<float> (x0 + labelWidth + barWidth + markerWidth + pad * 2.0f, bounds.getY(), readoutWidth, h),
                    juce::Justification::centredLeft, false);
    }
}
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "MetersPage.h"

#include <cmath>

#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr float kBarX = 18.0f, kBarWidth = 340.0f;                  // the level bars
    constexpr float kLoudBarX = 70.0f, kLoudBarWidth = 288.0f;          // the loudness bars
    constexpr float kNotEnoughLu = 4.0f, kTooMuchLu = 12.0f;            // loudness range classes

    float xOnLevel (float db) { return kBarX + meterscale::position (db, meterscale::kLevelFloorDb, 0.0f) * kBarWidth; }

    juce::String signedText (float value)
    {
        return (value > 0.0f ? "+" : "") + juce::String (value, 1);
    }
}

int MetersPage::rangeClass (float lu) noexcept
{
    return lu < kNotEnoughLu ? 0 : (lu >= kTooMuchLu ? 2 : 1);
}

MetersPage::MetersPage (LevelMeterComponent& footerMeter, std::function<void (const MeterSettings&)> saveSettings)
    : footer (footerMeter), save (std::move (saveSettings)), settings (footerMeter.getSettings())
{
    setTitle ("Meters");

    const auto cycle = [this] (auto&& change)
    {
        auto changed = settings;
        change (changed);
        commit (changed);
    };

    sourceButton.getText = [this] { return juce::String (source == 0 ? "SOURCE: IN" : "SOURCE: OUT"); };
    sourceButton.onClick = [this] { setSource (1 - source); };
    sourceButton.setTooltip ("Which signal the panel shows: the input (before the gate) or the output (what leaves the plug-in).");
    sourceButton.setDescription ("Source of the meters, input or output");

    resetButton.getText = [] { return juce::String ("RESET"); };
    resetButton.onClick = [this] { footer.resetAll(); repaint(); };
    resetButton.setTooltip ("Clears the clip counts and markers, the highest values, the range lines and the integrated "
                            "loudness and loudness range, for the input and the output.");

    peakButton.getText = [this] { return juce::String (settings.peakKind == MeterSettings::PeakKind::digital ? "PEAKS: DIGITAL" : "PEAKS: TRUE"); };
    peakButton.onClick = [cycle] { cycle ([] (MeterSettings& m)
        { m.peakKind = m.peakKind == MeterSettings::PeakKind::digital ? MeterSettings::PeakKind::truePeak : MeterSettings::PeakKind::digital; }); };
    peakButton.onResetToDefault = [cycle] { cycle ([] (MeterSettings& m) { m.peakKind = MeterSettings{}.peakKind; }); };
    peakButton.getDefaultText = [] { return juce::String ("Digital"); };
    peakButton.setTooltip ("Digital: the highest sample value. True: the highest value of the signal reconstructed at 4 times the sample rate, "
                           "which can be above the samples (inter-sample peaks). Clips are always counted on the samples.");

    vuButton.getText = [this]
    {
        switch (settings.vuMode)
        {
            case MeterSettings::VuMode::k20: return juce::String ("VU: K-20");
            case MeterSettings::VuMode::k14: return juce::String ("VU: K-14");
            case MeterSettings::VuMode::k12: return juce::String ("VU: K-12");
            case MeterSettings::VuMode::standard: break;
        }
        return juce::String ("VU: STANDARD");
    };
    vuButton.onClick = [cycle] { cycle ([] (MeterSettings& m)
        { m.vuMode = static_cast<MeterSettings::VuMode> ((static_cast<int> (m.vuMode) + 1) % 4); }); };
    vuButton.onResetToDefault = [cycle] { cycle ([] (MeterSettings& m) { m.vuMode = MeterSettings{}.vuMode; }); };
    vuButton.getDefaultText = [] { return juce::String ("Standard"); };
    vuButton.setTooltip ("Standard: 0 dB is full scale. K-20, K-14 and K-12 put 0 VU 20, 14 or 12 dB below it (K-20 for music with a wide "
                         "dynamic range, K-14 for pop and rock, K-12 for broadcast); the bars turn amber at 0 VU and red at +4 VU.");

    scaleButton.getText = [this]
    {
        switch (settings.loudnessScale)
        {
            case MeterSettings::LoudnessScale::ebu9:     return juce::String ("SCALE: EBU +9");
            case MeterSettings::LoudnessScale::absolute: return juce::String ("SCALE: ABSOLUTE");
            case MeterSettings::LoudnessScale::ebu18:    break;
        }
        return juce::String ("SCALE: EBU +18");
    };
    scaleButton.onClick = [cycle] { cycle ([] (MeterSettings& m)
        { m.loudnessScale = static_cast<MeterSettings::LoudnessScale> ((static_cast<int> (m.loudnessScale) + 1) % 3); }); };
    scaleButton.onResetToDefault = [cycle] { cycle ([] (MeterSettings& m) { m.loudnessScale = MeterSettings{}.loudnessScale; }); };
    scaleButton.getDefaultText = [] { return juce::String ("EBU +18"); };
    scaleButton.setTooltip ("The range of the loudness bars. EBU +18 runs from -36 to +18 LU, EBU +9 from -18 to +9 LU (0 LU is -23 LUFS, "
                            "the EBU R128 target), Absolute from -60 to 0 LUFS.");

    maxButton.getText = [] { return juce::String ("MAX"); };
    maxButton.isLit = [this] { return settings.showMaximum; };
    maxButton.accessibleToggle = true;
    maxButton.onClick = [cycle] { cycle ([] (MeterSettings& m) { m.showMaximum = ! m.showMaximum; }); };
    maxButton.setTooltip ("On: the highest short-term and momentary values are shown instead of their recent range.");

    rangeButton.getText = [] { return juce::String ("RANGE"); };
    rangeButton.isLit = [this] { return settings.showRange; };
    rangeButton.accessibleToggle = true;
    rangeButton.onClick = [cycle] { cycle ([] (MeterSettings& m) { m.showRange = ! m.showRange; }); };
    rangeButton.setTooltip ("On: a box on the momentary and short-term bars shows their recent lowest and highest values.");

    curveButton.getText = [] { return juce::String ("CURVE"); };
    curveButton.isLit = [this] { return settings.showHistogram; };
    curveButton.accessibleToggle = true;
    curveButton.onClick = [cycle] { cycle ([] (MeterSettings& m) { m.showHistogram = ! m.showHistogram; }); };
    curveButton.setTooltip ("On: the loudness curve shows how often each loudness occurred since the last reset.");

    for (auto* b : { &sourceButton, &resetButton, &peakButton, &vuButton, &scaleButton, &maxButton, &rangeButton, &curveButton })
    {
        b->fontHeight = 10.0f;
        addAndMakeVisible (*b);
    }

    struct Def { const char* name; double lo, hi, step, fallback; int decimals; const char* suffix; const char* tip; };
    const MeterSettings d;
    const Def defs[6] = {
        { "Release", MeterSettings::kMinRelease, MeterSettings::kMaxRelease, 1.0, static_cast<double> (d.releaseDbPerSecond), 0, " dB/s",
          "How fast the peak bars and ticks fall after a peak." },
        { "Hold", 0.0, MeterSettings::kMaxHoldMs / 1000.0, 0.1, d.peakHoldMs / 1000.0, 1, " s",
          "How long the peak tick and the true-peak LED stay up before they fall." },
        { "Resolution", MeterSettings::kMinResolutionMs, MeterSettings::kMaxResolutionMs, 10.0, static_cast<double> (d.vuResolutionMs), 0, " ms",
          "The averaging time of the RMS (VU) bars. The shorter it is, the more the VU bar behaves like the peak bar." },
        { "Inertia", MeterSettings::kMinInertiaMs / 1000.0, MeterSettings::kMaxInertiaMs / 1000.0, 0.1, d.rangeInertiaMs / 1000.0, 1, " s",
          "How slowly the lowest and highest recent values (the range lines and boxes) move back towards the signal." },
        { "Target", MeterSettings::kMinTarget, MeterSettings::kMaxTarget, 1.0, static_cast<double> (d.targetLufs), 0, " LUFS",
          "The loudness to aim for: -23 LUFS for EBU R128 broadcast. Drawn as a line on the loudness bars." },
        { "Tolerance", MeterSettings::kMinTolerance / 10.0, MeterSettings::kMaxTolerance / 10.0, 0.1, d.toleranceTenths / 10.0, 1, " LU",
          "How far the integrated loudness may be from the target and still count as on target." }
    };

    for (size_t i = 0; i < rows.size(); ++i)
    {
        auto& row = rows[i];
        const auto& def = defs[i];
        row.label.setText (def.name, juce::dontSendNotification);
        row.label.setFont (UltraGateLookAndFeel::captionFont());
        row.label.setColour (juce::Label::textColourId, ug::theme::textSecondary);
        row.label.setInterceptsMouseClicks (false, false);

        row.slider.setSliderStyle (juce::Slider::LinearHorizontal);
        row.slider.setTextBoxStyle (juce::Slider::TextBoxRight, true, 58, 20);
        row.slider.setRange (def.lo, def.hi, def.step);
        row.slider.setDoubleClickReturnValue (true, def.fallback);
        row.slider.setColour (juce::Slider::trackColourId, ug::theme::accent);
        row.slider.setColour (juce::Slider::backgroundColourId, ug::theme::cellOff);
        row.slider.setColour (juce::Slider::textBoxTextColourId, ug::theme::textPrimary);
        row.slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        row.slider.textFromValueFunction = [decimals = def.decimals, suffix = juce::String (def.suffix)] (double v)
        {
            return juce::String (v, decimals) + suffix;
        };
        row.slider.setTitle (def.name);
        row.slider.setDescription (def.tip);
        row.slider.setTooltip (juce::String (def.tip) + " Double-click to reset.");
        row.slider.onValueChange = [this, i]
        {
            if (syncing)
                return;

            auto changed = settings;
            const double v = rows[i].slider.getValue();
            switch (i)
            {
                case 0: changed.releaseDbPerSecond = juce::roundToInt (v); break;
                case 1: changed.peakHoldMs = juce::roundToInt (v * 1000.0); break;
                case 2: changed.vuResolutionMs = juce::roundToInt (v); break;
                case 3: changed.rangeInertiaMs = juce::roundToInt (v * 1000.0); break;
                case 4: changed.targetLufs = juce::roundToInt (v); break;
                default: changed.toleranceTenths = juce::roundToInt (v * 10.0); break;
            }
            commit (changed);
        };

        addAndMakeVisible (row.label);
        addAndMakeVisible (row.slider);
    }

    syncControls();
    startTimerHz (10);
}

MetersPage::~MetersPage()
{
    stopTimer();
}

void MetersPage::setSource (int bus)
{
    source = juce::jlimit (0, 1, bus);
    sourceButton.refresh();
    repaint();
}

void MetersPage::commit (const MeterSettings& changed)
{
    settings = changed;
    if (save)
        save (settings);

    footer.setSettings (settings);
    syncControls();
    repaint();
}

void MetersPage::syncControls()
{
    syncing = true;
    rows[0].slider.setValue (settings.releaseDbPerSecond, juce::dontSendNotification);
    rows[1].slider.setValue (settings.peakHoldMs / 1000.0, juce::dontSendNotification);
    rows[2].slider.setValue (settings.vuResolutionMs, juce::dontSendNotification);
    rows[3].slider.setValue (settings.rangeInertiaMs / 1000.0, juce::dontSendNotification);
    rows[4].slider.setValue (settings.targetLufs, juce::dontSendNotification);
    rows[5].slider.setValue (settings.toleranceTenths / 10.0, juce::dontSendNotification);
    syncing = false;

    for (auto* b : { &sourceButton, &resetButton, &peakButton, &vuButton, &scaleButton, &maxButton, &rangeButton, &curveButton })
        b->refresh();
}

void MetersPage::timerCallback()
{
    repaint();
}

juce::Rectangle<int> MetersPage::scaled (int x, int y, int w, int h) const
{
    return juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y), static_cast<float> (w), static_cast<float> (h))
               .transformedBy (juce::AffineTransform::scale (scale)).toNearestInt();
}

void MetersPage::resized()
{
    scale = juce::jmax (0.1f, juce::jmin (static_cast<float> (getWidth()) / kDesignWidth, static_cast<float> (getHeight()) / kDesignHeight));

    sourceButton.setBounds (scaled (0, 0, 150, 24));
    resetButton.setBounds (scaled (158, 0, 100, 24));

    constexpr int columnX[3] = { 0, 197, 394 }, firstRowY = 370, pitch = 26;
    const auto rowY = [=] (int i) { return firstRowY + pitch * i; };

    peakButton.setBounds (scaled (columnX[0], rowY (0), 186, 22));
    vuButton.setBounds (scaled (columnX[1], rowY (0), 186, 22));
    scaleButton.setBounds (scaled (columnX[2], rowY (0), 186, 22));
    maxButton.setBounds (scaled (columnX[2], rowY (3), 58, 22));
    rangeButton.setBounds (scaled (columnX[2] + 64, rowY (3), 58, 22));
    curveButton.setBounds (scaled (columnX[2] + 128, rowY (3), 58, 22));

    const int placement[6][2] = { { 0, 1 }, { 0, 2 }, { 1, 1 }, { 1, 2 }, { 2, 1 }, { 2, 2 } };   // column, row
    for (size_t i = 0; i < rows.size(); ++i)
    {
        const int x = columnX[placement[i][0]], y = rowY (placement[i][1]);
        rows[i].label.setBounds (scaled (x, y, 58, 22));
        rows[i].label.setFont (UltraGateLookAndFeel::uiFont (10.0f * scale, true));
        rows[i].slider.setBounds (scaled (x + 58, y, 128, 22));
    }
}

void MetersPage::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale (scale));

    const auto& display = footer.getDisplay (source);
    paintLevel (g, display);
    paintLoudness (g, display);

    using namespace ug::theme;
    g.setColour (textDim);
    g.setFont (UltraGateLookAndFeel::captionFont());
    g.drawText ("PEAK", juce::Rectangle<int> (0, 352, 186, 14), juce::Justification::centredLeft, false);
    g.drawText ("VU (RMS)", juce::Rectangle<int> (197, 352, 186, 14), juce::Justification::centredLeft, false);
    g.drawText ("LOUDNESS", juce::Rectangle<int> (394, 352, 186, 14), juce::Justification::centredLeft, false);
    g.setFont (UltraGateLookAndFeel::uiFont (9.5f));
    g.drawText ("Right-click a button to reset it to its default.", juce::Rectangle<int> (270, 6, 310, 14), juce::Justification::centredRight, false);
}

void MetersPage::paintLevel (juce::Graphics& g, const MeterDisplay& display) const
{
    using namespace ug::theme;

    const auto zones = meterscale::levelZones (settings.vuMode);
    const float reference = meterscale::vuReferenceDb (settings.vuMode);
    const bool k = settings.vuMode != MeterSettings::VuMode::standard;

    g.setColour (textDim);
    g.setFont (UltraGateLookAndFeel::captionFont());
    g.drawText ("LEVEL", juce::Rectangle<int> (0, 32, 120, 14), juce::Justification::centredLeft, false);
    g.setFont (UltraGateLookAndFeel::uiFont (9.0f, true));
    g.drawText ("PEAK MAX (CLIPS)", juce::Rectangle<int> (368, 32, 110, 14), juce::Justification::centredLeft, false);
    g.drawText (k ? "RMS MAX (VU)" : "RMS MAX", juce::Rectangle<int> (480, 32, 100, 14), juce::Justification::centredLeft, false);

    for (int c = 0; c < 2; ++c)
    {
        const auto& ch = display.channel[static_cast<size_t> (c)];
        const float y = 52.0f + 24.0f * static_cast<float> (c);
        const juce::Rectangle<float> bar (kBarX, y + 3.0f, kBarWidth, 14.0f);

        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::labelFont());
        g.drawText (c == 0 ? "L" : "R", juce::Rectangle<float> (0.0f, y, 14.0f, 20.0f), juce::Justification::centred, false);

        meterscale::drawBar (g, bar, ch.rmsDb, meterscale::kLevelFloorDb, 0.0f, zones);

        const float peakTo = xOnLevel (ch.peakDb), rmsTo = xOnLevel (ch.rmsDb);
        if (peakTo > rmsTo)
        {
            g.setColour (textDim.withAlpha (0.45f));
            g.fillRect (rmsTo, bar.getY(), peakTo - rmsTo, bar.getHeight());
        }

        if (ch.holdDb > meterscale::kLevelFloorDb + 1.0f)
        {
            g.setColour (textPrimary);
            g.fillRect (juce::jmin (xOnLevel (ch.holdDb), kBarX + kBarWidth - 1.5f), bar.getY(), 1.5f, bar.getHeight());
        }

        if (ch.rmsRange.primed)
        {
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.fillRect (xOnLevel (ch.rmsRange.low), bar.getY() - 2.0f, 1.5f, bar.getHeight() + 4.0f);
            g.fillRect (xOnLevel (ch.rmsRange.high), bar.getY() - 2.0f, 1.5f, bar.getHeight() + 4.0f);
        }

        if (ch.clipped)
        {
            g.setColour (danger);
            g.fillRect (kBarX + kBarWidth + 2.0f, bar.getY(), 4.0f, bar.getHeight());
        }

        const auto peakColour = ch.clips > 2 ? danger : (ch.clips > 0 ? amber : textPrimary);
        g.setColour (peakColour);
        g.setFont (UltraGateLookAndFeel::labelFont());
        g.drawText (meterscale::text (ch.maxPeakDb) + " (" + juce::String (ch.clips) + ")", juce::Rectangle<float> (368.0f, y, 110.0f, 20.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (textPrimary);
        g.drawText (meterscale::text (ch.maxRmsDb > MeterDisplay::kNone ? ch.maxRmsDb - (k ? reference : 0.0f) : MeterDisplay::kNone),
                    juce::Rectangle<float> (480.0f, y, 100.0f, 20.0f), juce::Justification::centredLeft, false);
    }

    if (k)
    {
        g.setColour (textSecondary);
        g.fillRect (xOnLevel (reference) - 0.5f, 54.0f, 1.0f, 52.0f);
    }

    // scale
    g.setFont (UltraGateLookAndFeel::uiFont (9.0f));
    for (int db = -60; db <= 0; db += 12)
    {
        g.setColour (textDim);
        g.fillRect (xOnLevel (static_cast<float> (db)) - 0.5f, 100.0f, 1.0f, 4.0f);
        g.drawText (juce::String (db), juce::Rectangle<float> (xOnLevel (static_cast<float> (db)) - 15.0f, 104.0f, 30.0f, 12.0f), juce::Justification::centred, false);
    }

    const float dynamicRange = (display.channel[0].rmsRange.span() + display.channel[1].rmsRange.span()) * 0.5f;
    g.setColour (textSecondary);
    g.setFont (UltraGateLookAndFeel::captionFont());
    g.drawText ("RMS range  " + juce::String (dynamicRange, 1) + " dB", juce::Rectangle<float> (368.0f, 100.0f, 212.0f, 14.0f), juce::Justification::centredLeft, false);

    if (k)
    {
        g.setFont (UltraGateLookAndFeel::uiFont (9.0f));
        g.setColour (textDim);
        g.drawText ("0 VU = " + juce::String (reference, 0) + " dBFS (the line)", juce::Rectangle<float> (368.0f, 114.0f, 212.0f, 12.0f), juce::Justification::centredLeft, false);
    }
}

void MetersPage::paintLoudness (juce::Graphics& g, const MeterDisplay& display)
{
    using namespace ug::theme;

    const auto [lowest, highest] = meterscale::loudnessAxis (settings.loudnessScale);
    const auto zones = meterscale::loudnessZones (settings);
    const float target = static_cast<float> (settings.targetLufs), tolerance = static_cast<float> (settings.toleranceTenths) / 10.0f;
    const auto xOf = [=] (float lufs) { return kLoudBarX + meterscale::position (lufs, lowest, highest) * kLoudBarWidth; };

    g.setColour (textDim);
    g.setFont (UltraGateLookAndFeel::captionFont());
    g.drawText ("LOUDNESS", juce::Rectangle<int> (0, 156, 120, 14), juce::Justification::centredLeft, false);

    // the two LEDs
    const auto led = [&] (float x, const char* name, bool lit, juce::Colour colour)
    {
        g.setColour (lit ? colour : cellOff);
        g.fillEllipse (x, 158.0f, 10.0f, 10.0f);
        g.setColour (lit ? colour.brighter (0.4f) : cellOffBorder);
        g.drawEllipse (x, 158.0f, 10.0f, 10.0f, 1.0f);
        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.0f, true));
        g.drawText (name, juce::Rectangle<float> (x + 14.0f, 156.0f, 70.0f, 14.0f), juce::Justification::centredLeft, false);
    };
    led (400.0f, "GATE", display.gateLit, amber);
    led (480.0f, "TRUE PEAK", display.truePeakLit, danger);

    // the target and the acceptable deviation, behind the bars
    g.setColour (theme::loudnessTarget.withAlpha (0.22f));
    const float shadowLeft = xOf (target - tolerance), shadowRight = xOf (target + tolerance);
    g.fillRect (shadowLeft, 172.0f, juce::jmax (1.0f, shadowRight - shadowLeft), 76.0f);

    struct Row { const char* name; float value, maximum; const MeterDisplay::Range* range; };
    const Row loudnessRows[] = { { "MOMENTARY", display.momentary, display.momentaryMax, &display.momentaryRange },
                                 { "SHORT-TERM", display.shortTerm, display.shortTermMax, &display.shortTermRange },
                                 { "INTEGRATED", display.integrated, display.integrated, nullptr } };

    for (int r = 0; r < 3; ++r)
    {
        const auto& row = loudnessRows[r];
        const float y = 176.0f + 26.0f * static_cast<float> (r);
        const juce::Rectangle<float> bar (kLoudBarX, y, kLoudBarWidth, 16.0f);

        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.0f, true));
        g.drawText (row.name, juce::Rectangle<float> (0.0f, y, 66.0f, 16.0f), juce::Justification::centredLeft, false);

        if (r < 2)
        {
            meterscale::drawBar (g, bar, row.value, lowest, highest, zones);

            if (settings.showMaximum)
            {
                if (row.maximum > -70.0f)
                {
                    g.setColour (textPrimary);
                    g.fillRect (juce::jmin (xOf (row.maximum), bar.getRight() - 1.5f), y - 2.0f, 1.5f, 20.0f);
                }
            }
            else if (settings.showRange && row.range->primed)
            {
                const float left = xOf (row.range->low), right = xOf (row.range->high);
                g.setColour (juce::Colours::white.withAlpha (0.28f));
                g.fillRect (left, y - 2.0f, juce::jmax (1.5f, right - left), 20.0f);
                g.setColour (juce::Colours::white.withAlpha (0.8f));
                g.drawRect (left, y - 2.0f, juce::jmax (1.5f, right - left), 20.0f, 1.0f);
            }
        }
        else
        {
            g.setColour (cellOff);
            g.fillRoundedRectangle (bar, 1.5f);

            if (row.value > lowest)
            {
                g.setColour (std::abs (row.value - target) <= tolerance ? cyan : danger);
                g.fillRect (bar.getX(), bar.getY(), xOf (row.value) - bar.getX(), bar.getHeight());
            }
        }

        // the number, with the range (or the highest value) in brackets
        juce::String text = meterscale::text (row.value) + " LUFS";
        auto colour = textPrimary;

        if (r < 2)
        {
            if (settings.showMaximum)
                text += "  (max " + meterscale::text (row.maximum) + ")";
            else if (row.range->primed)
                text += "  (" + juce::String (row.range->span(), 1) + " LU)";
        }
        else if (row.value > -99.0f)
        {
            text += "  (" + signedText (row.value - target) + " LU)";
            colour = std::abs (row.value - target) <= tolerance ? cyan : danger;
        }

        g.setColour (colour);
        g.setFont (UltraGateLookAndFeel::labelFont());
        g.drawText (text, juce::Rectangle<float> (368.0f, y, 212.0f, 16.0f), juce::Justification::centredLeft, false);
    }

    // the target line over the bars
    g.setColour (theme::loudnessTarget);
    g.fillRect (xOf (target) - 0.75f, 172.0f, 1.5f, 76.0f);

    // the scale: LU around -23 LUFS for the EBU scales, LUFS for the absolute one
    g.setFont (UltraGateLookAndFeel::uiFont (9.0f));
    const bool ebu = settings.loudnessScale != MeterSettings::LoudnessScale::absolute;
    const float step = settings.loudnessScale == MeterSettings::LoudnessScale::ebu18 ? 9.0f : (ebu ? 6.0f : 10.0f);
    const float zero = ebu ? -23.0f : 0.0f;

    for (float v = std::ceil ((lowest - zero) / step) * step; zero + v <= highest + 0.01f; v += step)
    {
        const float x = xOf (zero + v);
        g.setColour (textDim);
        g.fillRect (x - 0.5f, 250.0f, 1.0f, 4.0f);
        g.drawText ((ebu && v > 0.0f ? "+" : "") + juce::String (juce::roundToInt (v)), juce::Rectangle<float> (x - 15.0f, 254.0f, 30.0f, 12.0f),
                    juce::Justification::centred, false);
    }
    g.drawText (ebu ? "LU" : "LUFS", juce::Rectangle<float> (0.0f, 254.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);

    // the loudness range
    const int cls = rangeClass (display.loudnessRange);
    g.setColour (display.loudnessRange <= 0.0f ? textDim : (cls == 0 ? amber : (cls == 2 ? danger : cyan)));
    g.setFont (UltraGateLookAndFeel::uiFont (12.0f, true));
    g.drawText ("LRA  " + juce::String (display.loudnessRange, 1) + " LU", juce::Rectangle<float> (368.0f, 252.0f, 212.0f, 18.0f), juce::Justification::centredLeft, false);

    // the loudness curve
    if (settings.showHistogram)
    {
        constexpr float top = 272.0f, height = 52.0f;
        juce::Path path;
        path.startNewSubPath (kLoudBarX, top + height);

        for (int px = 0; px <= static_cast<int> (kLoudBarWidth); ++px)
        {
            const float lufs = lowest + (highest - lowest) * static_cast<float> (px) / kLoudBarWidth;
            float v = 0.0f;
            if (lufs >= -60.0f)
            {
                const int bin = juce::jlimit (0, MeterBus::kCurveBins - 1, static_cast<int> (lufs + 60.0f));
                const int before = juce::jmax (0, bin - 1), after = juce::jmin (MeterBus::kCurveBins - 1, bin + 1);
                v = (display.curve[static_cast<size_t> (before)] + 2.0f * display.curve[static_cast<size_t> (bin)] + display.curve[static_cast<size_t> (after)]) * 0.25f;
            }
            path.lineTo (kLoudBarX + static_cast<float> (px), top + height - v * height);
        }

        path.lineTo (kLoudBarX + kLoudBarWidth, top + height);
        path.closeSubPath();
        g.setColour (cyan.withAlpha (0.35f));
        g.fillPath (path);
        g.setColour (cyan);
        g.strokePath (path, juce::PathStrokeType (1.0f));

        g.setColour (cellOffBorder);
        g.drawRect (kLoudBarX, top, kLoudBarWidth, height, 1.0f);
        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.0f));
        g.drawText ("loudness curve", juce::Rectangle<float> (0.0f, top, 66.0f, 12.0f), juce::Justification::centredLeft, false);
    }
}
} // namespace ug

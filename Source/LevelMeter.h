// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <atomic>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "MeterAnalyser.h"
#include "Settings.h"

namespace ug
{
using MeterSettings = Settings::Meters;

/** The numbers shown for one stereo signal (the input or the output): the level meter and the loudness meter. It reads the
    audio thread's MeterBus once per UI tick (100 ms) and adds what a display needs: bar ballistics, peak hold, the lowest
    and highest recent RMS and loudness ("range lines") and the maxima since the last reset. Message thread only.

    All levels are in dB (dBFS, or LUFS for loudness); kNone means no signal. */
class MeterDisplay
{
public:
    static constexpr float kNone = -120.0f;
    static constexpr float kTickMs = 100.0f;

    /** The recent lowest and highest value of something. A new extreme is taken at once; after that each edge moves back
        towards the value with the given step (0..1 per tick), so they close in on each other while the signal holds steady. */
    struct Range
    {
        float low = kNone, high = kNone;
        bool primed = false;

        void follow (float lowest, float highest, float step) noexcept;
        float span() const noexcept { return primed ? high - low : 0.0f; }
        void reset() noexcept { *this = {}; }
    };

    struct Channel
    {
        float peakDb = kNone;       // the peak bar: rises at once, falls at the release rate
        float holdDb = kNone;       // the peak tick
        int holdLeftMs = 0;
        float maxPeakDb = kNone;    // the highest peak since the last reset
        uint32_t clips = 0;         // clipping events since the last reset
        bool clipped = false;       // a clip marker, shown until the next reset
        float rmsDb = kNone;        // the RMS (VU) bar
        float maxRmsDb = kNone;
        Range rmsRange;
    };

    std::array<Channel, 2> channel;

    float momentary = kNone, shortTerm = kNone, integrated = kNone, loudnessRange = 0.0f;   // LUFS, LU
    float momentaryMax = kNone, shortTermMax = kNone;
    Range momentaryRange, shortTermRange;
    bool gateLit = false, truePeakLit = false;                                              // the two LEDs
    float truePeakMaxDb = kNone;
    std::array<float, MeterBus::kCurveBins> curve {};                                       // 0..1, scaled to the highest bin

    /** Takes the audio thread's measurements and advances the display by one tick. */
    void update (MeterBus& bus, const MeterSettings& settings);
    /** Forgets maxima, clip markers, range lines and the held values (not the live bars). */
    void reset();

    /** dB of a linear amplitude (kNone for silence). */
    static float toDb (float amplitude) noexcept;
    /** dB of a mean square (kNone for silence). */
    static float powerToDb (float power) noexcept;

private:
    int peakLedMs = 0, gateLedMs = 0;
};

/** The axes and zones of the meters. The bars of a level meter run from kLevelFloorDb to 0 dB. */
namespace meterscale
{
    constexpr float kLevelFloorDb = -60.0f;

    struct Zones { float amberFrom, dangerFrom; };

    /** Where 0 VU is, in dBFS: 0 for the standard mode, otherwise 20, 14 or 12 dB lower. */
    float vuReferenceDb (MeterSettings::VuMode mode) noexcept;
    /** The level zones: normal below the first value, amber up to the second, danger above. The K-System modes
        put 0 VU at the first value and +4 VU at the second. */
    Zones levelZones (MeterSettings::VuMode mode) noexcept;
    Zones loudnessZones (const MeterSettings& settings) noexcept;
    /** The lowest and highest LUFS of the loudness bars. */
    std::pair<float, float> loudnessAxis (MeterSettings::LoudnessScale scale) noexcept;
    /** A value as text with one decimal, or "--" for no signal. */
    juce::String text (float db);
    /** 0..1 along an axis. */
    float position (float value, float lowest, float highest) noexcept;
    /** Draws a horizontal bar with the three zone colours. */
    void drawBar (juce::Graphics&, juce::Rectangle<float> area, float value, float lowest, float highest, Zones zones);
}

/** The compact meter in the footer, two rows one above the other, each with two groups (IN and OUT) of two bars and a number.

    LEVEL (top row): each bar is the RMS (VU) level of a channel, left over right, with that channel's peak behind it, a thin tick
    holding the highest recent peak and a red marker once it clipped. The number is the highest peak since the last reset.
    LUFS (bottom row): the top bar is the momentary loudness and the bottom bar the short-term loudness (the whole signal, not
    a channel); the number is the integrated loudness.

    Click clears the clip markers, maxima and integrated loudness (after the double-click time, so a double-click can open the
    meters in SETTINGS instead). Right-click opens a menu. The painting follows the component's size. */
class LevelMeterComponent : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    static constexpr int kRowHeight = 16, kRowGap = 2, kLabelWidth = 38;   // wide enough for "LEVEL" at the label size
    static constexpr int kWidth  = 330;
    static constexpr int kHeight = kRowHeight * 2 + kRowGap;
    static constexpr float kFloorDb = meterscale::kLevelFloorDb;

    /** Bus indices: 0 = input, 1 = output. */
    LevelMeterComponent (MeterBus& input, MeterBus& output);
    ~LevelMeterComponent() override;

    /** The editor opens SETTINGS on its METERS tab when this is called. */
    std::function<void()> onOpenPanel;

    void setSettings (const MeterSettings& newSettings);
    const MeterSettings& getSettings() const noexcept   { return settings; }

    /** Reads (and resets) the audio thread's measurements. Called from the editor's 100 ms timer. */
    void refresh();

    /** Clears the clip markers, the maxima and the integrated loudness, on the display and in the analysers. */
    void resetAll();

    const MeterDisplay& getDisplay (int bus) const noexcept   { return displays[static_cast<size_t> (bus)]; }
    bool isResetPending() const noexcept                       { return isTimerRunning(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void showMenu();
    void updateTooltip();
    void paintRow (juce::Graphics&, juce::Rectangle<float> bounds, bool level);

    std::array<MeterBus*, 2> buses;
    std::array<MeterDisplay, 2> displays;
    MeterSettings settings;
};
} // namespace ug

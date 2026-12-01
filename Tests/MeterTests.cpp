// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- level meters ----------------------------------------------------------------------------------------------------
void testLevelMeters (const TestEnv&)
{
    ug::PeakHolder holder;
    holder.update (0.2f);
    holder.update (0.7f);
    holder.update (0.4f);                              // lower values never reduce the held peak
    CHECK (std::abs (holder.take() - 0.7f) < 1.0e-6f);
    CHECK (holder.take() == 0.0f);                     // reading resets it

    ug::RangeHolder range;
    range.update (0.5f, 0.2f);
    range.update (0.4f, 0.1f);
    const auto taken = range.take();
    CHECK (taken.max == 0.5f && taken.min == 0.1f);
    CHECK (range.take().min == ug::RangeHolder::kNone);   // nothing since: no data

    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);
    allFxOff (proc);
    run (proc, playHead, 0.0, 2.0);                    // 0.5-amplitude sine in, gated sine out

    ug::LevelMeterComponent meter (proc.inputMeter, proc.outputMeter);
    meter.refresh();
    const auto& in = meter.getDisplay (0).channel;
    CHECK (in[0].peakDb > -6.6f && in[0].peakDb < -5.9f);   // 0.5 = -6.02 dB
    CHECK (in[1].peakDb > -6.6f && in[1].peakDb < -5.9f);
    CHECK (in[0].rmsDb > -9.5f && in[0].rmsDb < -8.5f);     // a sine's RMS is 3 dB below its peak
    CHECK (meter.getDisplay (1).channel[0].peakDb > -60.0f && meter.getDisplay (1).channel[0].peakDb <= 0.0f);
    meter.refresh();                                   // nothing processed since: the bars fall
    CHECK (meter.getDisplay (0).channel[0].peakDb < -8.0f && meter.getDisplay (0).channel[0].holdDb > -6.6f);
    proc.setPlayHead (nullptr);
}

// ---- level and loudness analysis: the audio thread side -----------------------------------------------------------------
void testMeterAnalysisAudioSide (const TestEnv&)
{
    const auto feed = [] (ug::MeterBus& bus, double seconds, double amplitude, double sampleRate, double frequency = 997.0)
    {
        const int total = static_cast<int> (std::lround (seconds * sampleRate));
        double phase = 0.0;

        for (int i = 0; i < total; ++i)
        {
            const auto s = static_cast<float> (amplitude * std::sin (phase));
            phase += 2.0 * 3.14159265358979 * frequency / sampleRate;
            bus.process (s, s);

            if ((i + 1) % 512 == 0)
                bus.endBlock();
        }
        bus.endBlock();
    };
    const auto amplitudeOf = [] (double lufs) { return std::pow (10.0, lufs / 20.0); };   // a stereo sine of this amplitude reads this many LUFS

    for (const double rate : { 48000.0, 44100.0, 96000.0 })
    {
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (rate);
        feed (*bus, 20.0, amplitudeOf (-20.0), rate);
        CHECK (std::abs (bus->momentary.load() + 20.0f) < 0.15f);
        CHECK (std::abs (bus->shortTerm.load() + 20.0f) < 0.15f);
        CHECK (std::abs (bus->integrated.load() + 20.0f) < 0.15f);
        CHECK (bus->loudnessRange.load() < 0.5f);
    }

    {   // EBU Tech 3341 style: quiet parts around a loud one are gated out of the integrated loudness
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (kSampleRate);
        feed (*bus, 10.0, amplitudeOf (-36.0), kSampleRate);
        feed (*bus, 60.0, amplitudeOf (-23.0), kSampleRate);
        feed (*bus, 10.0, amplitudeOf (-36.0), kSampleRate);
        CHECK (std::abs (bus->integrated.load() + 23.0f) < 0.15f);
        CHECK (bus->gated.load());                       // the last block was one that was left out
    }

    {   // EBU Tech 3342 style: half the time at -20 LUFS and half at -30 LUFS is a loudness range of 10 LU
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (kSampleRate);
        feed (*bus, 20.0, amplitudeOf (-20.0), kSampleRate);
        feed (*bus, 20.0, amplitudeOf (-30.0), kSampleRate);
        CHECK (std::abs (bus->loudnessRange.load() - 10.0f) < 1.0f);

        int curveBlocks = 0;
        for (const auto& bin : bus->curve)
            curveBlocks += static_cast<int> (bin.load());
        CHECK (curveBlocks > 300 && bus->curve[40].load() + bus->curve[39].load() > 100u);   // the -20 LUFS blocks

        bus->requestReset();
        bus->endBlock();
        CHECK (bus->integrated.load() == ug::MeterBus::kSilenceDb && bus->loudnessRange.load() == 0.0f);
        int left = 0;
        for (const auto& bin : bus->curve)
            left += static_cast<int> (bin.load());
        CHECK (left == 0);
    }

    {   // silence
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (kSampleRate);
        feed (*bus, 5.0, 0.0, kSampleRate);
        CHECK (bus->momentary.load() == ug::MeterBus::kSilenceDb && bus->integrated.load() == ug::MeterBus::kSilenceDb);
    }

    {   // RMS: a sine of amplitude 0.5 has a mean square of 0.125; the resolution sets how fast it follows
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (kSampleRate);
        bus->setRmsResolutionMs (100.0f);
        feed (*bus, 2.0, 0.5, kSampleRate, 440.0);
        const auto rms = bus->rmsPower[0].take();
        CHECK (rms.max > 0.120f && rms.max < 0.130f);
        CHECK (rms.min < 0.02f);                         // it started from silence
    }

    {   // true peak: samples that are all 0.7071 can be 1.0 in between
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (kSampleRate);
        for (int i = 0; i < 2000; ++i)
        {
            const auto s = static_cast<float> (std::sin (1.5707963267948966 * i + 0.7853981633974483));
            bus->process (s, 0.0f);
        }
        bus->endBlock();
        const float digital = bus->peak[0].take(), truePeak = bus->truePeak[0].take();
        CHECK (digital > 0.70f && digital < 0.72f);
        CHECK (truePeak > 0.96f && truePeak < 1.06f);
        CHECK (bus->truePeak[1].take() < 1.0e-6f);       // the right channel was silent
    }

    {   // clips: runs of full-scale samples, counted once per run
        auto bus = std::make_unique<ug::MeterBus>();
        bus->prepare (kSampleRate);
        for (int burst = 0; burst < 3; ++burst)
        {
            for (int i = 0; i < 1000; ++i) bus->process (0.0f, 0.0f);
            for (int i = 0; i < 5; ++i) bus->process (1.0f, 0.5f);
        }
        bus->endBlock();
        CHECK (bus->clips[0].load() == 3u && bus->clips[1].load() == 0u);
        bus->requestReset();
        bus->endBlock();
        CHECK (bus->clips[0].load() == 0u);

        bus->process (std::nanf (""), std::numeric_limits<float>::infinity());   // no meter is poisoned by a bad sample
        feed (*bus, 1.0, amplitudeOf (-20.0), kSampleRate);
        CHECK (std::abs (bus->momentary.load() + 20.0f) < 0.2f);
    }
}

// ---- level and loudness display: ballistics, ranges, zones --------------------------------------------------------------
void testMeterDisplayBallistics (const TestEnv&)
{
    auto bus = std::make_unique<ug::MeterBus>();
    bus->prepare (kSampleRate);
    ug::MeterSettings settings;
    ug::MeterDisplay display;

    for (int i = 0; i < 2400; ++i) bus->process (0.5f, 0.0f);   // 50 ms: half a tick of a constant 0.5 on the left
    bus->endBlock();
    display.update (*bus, settings);
    CHECK (std::abs (display.channel[0].peakDb - (-6.0206f)) < 0.01f && display.channel[1].peakDb == ug::MeterDisplay::kNone);
    CHECK (display.channel[0].maxPeakDb == display.channel[0].peakDb && ! display.channel[0].clipped);

    display.update (*bus, settings);                              // silence: falls 24 dB per second, the tick holds
    CHECK (std::abs (display.channel[0].peakDb - (-6.0206f - 2.4f)) < 0.01f);
    CHECK (std::abs (display.channel[0].holdDb - (-6.0206f)) < 0.01f);

    settings.releaseDbPerSecond = 60;
    display.update (*bus, settings);
    CHECK (std::abs (display.channel[0].peakDb - (-6.0206f - 2.4f - 6.0f)) < 0.01f);

    for (int i = 0; i < 100; ++i) bus->process (1.0f, 1.0f);
    bus->endBlock();
    display.update (*bus, settings);
    CHECK (display.channel[0].clipped && display.channel[0].clips == 1u && display.channel[0].maxPeakDb > -0.01f);
    CHECK (display.truePeakLit);                                  // the LED for a true peak at full scale
    display.reset();
    CHECK (! display.channel[0].clipped && display.channel[0].clips == 0u && display.channel[0].maxPeakDb == ug::MeterDisplay::kNone);

    // the range lines: a new extreme at once, then back towards the signal
    ug::MeterDisplay::Range lines;
    lines.follow (-20.0f, -10.0f, 0.5f);
    CHECK (lines.low == -20.0f && lines.high == -10.0f);
    lines.follow (-15.0f, -15.0f, 0.5f);
    CHECK (std::abs (lines.low - (-17.5f)) < 1.0e-4f && std::abs (lines.high - (-12.5f)) < 1.0e-4f && std::abs (lines.span() - 5.0f) < 1.0e-4f);
    lines.follow (-30.0f, -5.0f, 0.5f);
    CHECK (lines.low == -30.0f && lines.high == -5.0f);

    // zones and axes
    using M = ug::MeterSettings;
    CHECK (ug::meterscale::levelZones (M::VuMode::standard).amberFrom == -12.0f);
    CHECK (ug::meterscale::levelZones (M::VuMode::k20).amberFrom == -20.0f && ug::meterscale::levelZones (M::VuMode::k20).dangerFrom == -16.0f);
    CHECK (ug::meterscale::levelZones (M::VuMode::k12).amberFrom == -12.0f && ug::meterscale::levelZones (M::VuMode::k14).amberFrom == -14.0f);
    CHECK (ug::meterscale::loudnessAxis (M::LoudnessScale::ebu9).first == -41.0f && ug::meterscale::loudnessAxis (M::LoudnessScale::ebu18).second == -5.0f);
    CHECK (ug::meterscale::position (-23.0f, -59.0f, -5.0f) == 36.0f / 54.0f);
    CHECK (ug::meterscale::text (-12.34f) == "-12.3" && ug::meterscale::text (-120.0f) == "--");
    CHECK (ug::MetersPage::rangeClass (3.9f) == 0 && ug::MetersPage::rangeClass (7.0f) == 1 && ug::MetersPage::rangeClass (12.0f) == 2);
}

// ---- the footer meter: views, click and double-click, painting at any size ----------------------------------------------
void testFooterMeter (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    ug::LevelMeterComponent meter (proc.inputMeter, proc.outputMeter);
    int opened = 0;
    meter.onOpenPanel = [&opened] { ++opened; };

    const auto click = [&meter] (int clicks, bool right)
    {
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const juce::Point<float> position (10.0f, 8.0f);
        const auto mods = right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
        const juce::MouseEvent e (source, position, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &meter, &meter,
                                  juce::Time::getCurrentTime(), position, juce::Time::getCurrentTime(), clicks, false);
        meter.mouseDown (e);
    };

    click (1, false);
    CHECK (meter.isResetPending() && opened == 0);                  // a reset waits to see whether it is a double-click
    click (2, false);
    CHECK (! meter.isResetPending() && opened == 1);                // the double-click opens the panel and never resets

    const auto before = proc.inputMeter.integrated.load();
    click (1, false);
    pump (juce::MouseEvent::getDoubleClickTimeout() + 300);
    CHECK (! meter.isResetPending() && before == proc.inputMeter.integrated.load());

    // the two rows (level and loudness) paint at any size
    meter.refresh();
    for (const auto size : { juce::Point<int> (330, 34), juce::Point<int> (660, 68), juce::Point<int> (165, 17) })
    {
        meter.setSize (size.x, size.y);
        juce::Image image (juce::Image::ARGB, size.x, size.y, true);
        juce::Graphics g (image);
        meter.paint (g);
    }
    CHECK (! meter.getTooltip().isEmpty() && meter.getTooltip().contains ("LEVEL") && meter.getTooltip().contains ("LUFS"));
}

// ---- the METERS panel -----------------------------------------------------------------------------------------------------
void testMetersPanel (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    ug::LevelMeterComponent footer (proc.inputMeter, proc.outputMeter);
    ug::MeterSettings saved;
    int saves = 0;
    ug::MetersPage page (footer, [&] (const ug::MeterSettings& s) { saved = s; ++saves; });

    for (const auto size : { juce::Point<int> (580, 472), juce::Point<int> (1160, 944), juce::Point<int> (400, 300) })
    {
        page.setSize (size.x, size.y);
        for (auto* child : page.getChildren())
            CHECK (page.getLocalBounds().contains (child->getBounds()));

        juce::Image image (juce::Image::ARGB, size.x, size.y, true);
        juce::Graphics g (image);
        page.paint (g);
    }

    page.setSource (0);
    CHECK (page.getSource() == 0);

    const auto find = [&page] (const juce::String& text) -> ug::StateButton*
    {
        for (auto* child : page.getChildren())
            if (auto* b = dynamic_cast<ug::StateButton*> (child))
                if (b->getText && b->getText() == text)
                    return b;
        return nullptr;
    };

    if (auto* b = find ("PEAKS: DIGITAL"))
        b->trigger();
    else
        CHECK (false);
    CHECK (saves == 1 && saved.peakKind == ug::MeterSettings::PeakKind::truePeak && footer.getSettings().peakKind == saved.peakKind);

    if (auto* b = find ("VU: STANDARD")) { b->trigger(); } else CHECK (false);
    CHECK (saved.vuMode == ug::MeterSettings::VuMode::k20);
    if (auto* b = find ("VU: K-20")) { b->trigger(); b = find ("VU: K-14"); if (b) b->trigger(); } else CHECK (false);
    CHECK (saved.vuMode == ug::MeterSettings::VuMode::k12);
    if (auto* b = find ("SCALE: EBU +18")) { b->trigger(); } else CHECK (false);
    CHECK (saved.loudnessScale == ug::MeterSettings::LoudnessScale::ebu9);
    if (auto* b = find ("MAX")) { b->trigger(); } else CHECK (false);
    CHECK (saved.showMaximum && saved.showRange);

    bool movedSlider = false;
    for (auto* child : page.getChildren())
        if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getTitle() == "Target")
        {
            slider->setValue (-16.0, juce::sendNotificationSync);
            movedSlider = true;
        }
    CHECK (movedSlider && saved.targetLufs == -16 && footer.getSettings().targetLufs == -16);

    ug::Settings::setMeters (ug::MeterSettings {});   // leave the shared test settings as they were
}

// ---- meter settings are saved, and out-of-range values are brought back in ------------------------------------------------
void testMeterSettings (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("ultragate_meters_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (file);

    ug::MeterSettings changed;
    changed.peakKind = ug::MeterSettings::PeakKind::truePeak;
    changed.vuMode = ug::MeterSettings::VuMode::k14;
    changed.loudnessScale = ug::MeterSettings::LoudnessScale::absolute;
    changed.targetLufs = -16;
    changed.toleranceTenths = 5;
    changed.showMaximum = true;
    changed.showHistogram = false;
    changed.releaseDbPerSecond = 40;
    changed.peakHoldMs = 3000;
    ug::Settings::setMeters (changed);
    ug::Settings::setFileOverride (file);   // forget the cache: read back from the file

    const auto back = ug::Settings::meters();
    CHECK (back.peakKind == changed.peakKind && back.vuMode == changed.vuMode);
    CHECK (back.loudnessScale == changed.loudnessScale && back.targetLufs == -16 && back.toleranceTenths == 5);
    CHECK (back.showMaximum && ! back.showHistogram && back.showRange && back.releaseDbPerSecond == 40 && back.peakHoldMs == 3000);

    ug::Settings::setMeters (ug::MeterSettings {});
    CHECK (! file.loadFileAsString().contains ("Meters"));   // the defaults are not written

    file.replaceWithText ("<UltraGateSettings><Meters footer=\"9\" release=\"5000\" hold=\"-4\" resolution=\"1\" inertia=\"99999\" "
                          "scale=\"7\" target=\"-99\" tolerance=\"500\" vu=\"-3\"/></UltraGateSettings>");
    ug::Settings::setFileOverride (file);
    const auto clamped = ug::Settings::meters();
    CHECK (clamped.releaseDbPerSecond == ug::MeterSettings::kMaxRelease && clamped.peakHoldMs == 0);
    CHECK (clamped.vuResolutionMs == ug::MeterSettings::kMinResolutionMs && clamped.rangeInertiaMs == ug::MeterSettings::kMaxInertiaMs);
    CHECK (clamped.targetLufs == ug::MeterSettings::kMinTarget && clamped.toleranceTenths == ug::MeterSettings::kMaxTolerance);
    CHECK (clamped.vuMode == ug::MeterSettings::VuMode::standard);

    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);
}

} // namespace

void runMeterTests (const TestEnv& env)
{
    testLevelMeters (env);
    testMeterAnalysisAudioSide (env);
    testMeterDisplayBallistics (env);
    testFooterMeter (env);
    testMetersPanel (env);
    testMeterSettings (env);
}
} // namespace ugtest

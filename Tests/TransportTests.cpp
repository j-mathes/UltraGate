// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- time signatures, and the Standalone clock (0.30.0) ---------------------------------------------------------------------
void testTimeSignaturesAndClock (const TestEnv&)
{
    const auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-9; };

    // the rules for a signature, and the length of a bar
    CHECK (ug::isValidSignature (4, 4) && ug::isValidSignature (7, 8) && ug::isValidSignature (32, 32) && ug::isValidSignature (1, 1));
    CHECK (! ug::isValidSignature (0, 4) && ! ug::isValidSignature (33, 4) && ! ug::isValidSignature (4, 3)
           && ! ug::isValidSignature (4, 0) && ! ug::isValidSignature (4, 64) && ! ug::isValidSignature (-4, 4));
    CHECK (ug::barLengthInQuarters (4, 4) == 4.0 && ug::barLengthInQuarters (3, 4) == 3.0 && ug::barLengthInQuarters (7, 8) == 3.5);
    CHECK (ug::barLengthInQuarters (6, 8) == 3.0 && ug::barLengthInQuarters (5, 4) == 5.0 && ug::barLengthInQuarters (12, 8) == 6.0);
    CHECK (ug::barLengthInQuarters (2, 2) == 4.0 && ug::barLengthInQuarters (9, 16) == 2.25);

    // the timing of a block: bar length in samples, and where the bar started (the host's word, or a guess from the position)
    ug::BlockTiming t;
    t.sampleRate = 48000.0;
    t.tempo = 120.0;
    t.ppq = 9.5;
    t.setSignature (7, 8, true);
    t.finish (0.0, false);
    CHECK (t.signatureKnown && t.barQuarters == 3.5 && t.samplesPerBar == 84000.0);
    CHECK (near (t.barStartPpq, 7.0) && near (t.quartersIntoBar(), 2.5));    // no bar start from the host: bar lines every 3.5 from 0
    t.finish (8.0, true);
    CHECK (near (t.barStartPpq, 8.0) && near (t.quartersIntoBar(), 1.5));    // the host's bar start wins
    t.finish (12.0, true);
    CHECK (near (t.barStartPpq, 7.0));                                       // a bar start after the position cannot be right
    t.finish (-100.0, true);
    CHECK (near (t.barStartPpq, 7.0));                                       // nor one that is many bars away
    t.finish (std::nan (""), true);
    CHECK (near (t.barStartPpq, 7.0));

    t.setSignature (0, 3, true);
    CHECK (t.numerator == 4 && t.denominator == 4 && ! t.signatureKnown && t.barQuarters == 4.0);   // an invalid signature is 4/4, and not "known"
    t.ppq = -1.0;
    t.finish (0.0, false);
    CHECK (near (t.quartersIntoBar(), 3.0));                                 // before the start of the project: still inside a bar

    // in 4/4 the position inside the bar is what it was before time signatures
    bool same = true;
    for (double ppq = -3.0; ppq < 40.0; ppq += 0.0371)
    {
        ug::BlockTiming b;
        b.sampleRate = 44100.0;
        b.tempo = 137.0;
        b.ppq = ppq;
        b.finish (0.0, false);

        const double beat = std::floor (ppq);
        const double beatInBar = std::fmod (beat, 4.0) < 0.0 ? std::fmod (beat, 4.0) + 4.0 : std::fmod (beat, 4.0);
        const double before = (beatInBar + (ppq - beat)) * b.samplesPerBar * 0.25;
        const double now = b.quartersIntoBar() / b.barQuarters * b.samplesPerBar;
        same = same && std::abs (before - now) < 1.0e-6 && b.samplesPerBar == std::round (240.0 / 137.0 * 44100.0);
    }
    CHECK (same);

    // The gate in a host: the pattern is AUTO at 1/16, so it has as many sixteenth steps as the bar holds (four to a quarter note:
    // 12 in 3/4, 14 in 7/8). One block is processed with its last sample in the middle of step s (or at the start of the bar for
    // step 1), and the step the plug-in reports is checked.
    const auto stepAt = [] (UltraGateAudioProcessor& proc, FakePlayHead& playHead, double ppq)
    {
        juce::AudioBuffer<float> buffer (2, kBlock);
        juce::MidiBuffer midi;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kBlock; ++i)
                buffer.setSample (ch, i, 0.5f);

        playHead.ppq = ppq;
        proc.processBlock (buffer, midi);
        return proc.currentStep.load();
    };

    struct Signature { int numerator, denominator; };
    bool stepsFollow = true;
    for (const auto sig : { Signature { 4, 4 }, { 3, 4 }, { 2, 4 }, { 5, 4 }, { 7, 4 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 12, 8 },
                            { 5, 8 }, { 2, 2 }, { 3, 2 }, { 15, 16 }, { 6, 16 }, { 3, 8 }, { 5, 16 } })
    {
        for (const double bpm : { 120.0, 90.0, 173.0 })
        {
            UltraGateAudioProcessor proc;
            proc.prepareToPlay (kSampleRate, kBlock);
            FakePlayHead playHead;
            playHead.numerator = sig.numerator;
            playHead.denominator = sig.denominator;
            playHead.bpm = bpm;
            proc.setPlayHead (&playHead);

            const double barQuarters = ug::barLengthInQuarters (sig.numerator, sig.denominator);
            const double samplesPerBar = std::round (60.0 * barQuarters / bpm * kSampleRate);
            const double barStart = 4.0 * barQuarters;   // a few bars into the project
            const int steps = static_cast<int> (std::lround (4.0 * barQuarters));

            stepsFollow = stepsFollow && stepAt (proc, playHead, barStart) == 1;
            for (const int s : { 2, steps / 2 + 1, steps })
            {
                const double lastSample = (s - 0.5) * samplesPerBar / steps;
                const double ppq = barStart + (lastSample - (kBlock - 1)) / samplesPerBar * barQuarters;
                stepsFollow = stepsFollow && stepAt (proc, playHead, ppq) == s && proc.patternSteps.load() == steps;
            }
        }
    }
    CHECK (stepsFollow);

    // the host's bar start is used (the project's bars need not start at a multiple of the bar length)
    {
        const auto lastSampleInStep9 = [] (double barStart, double barQuarters, double bpm)
        {
            const double samplesPerBar = std::round (60.0 * barQuarters / bpm * kSampleRate);
            return barStart + (8.5 * samplesPerBar / 14.0 - (kBlock - 1)) / samplesPerBar * barQuarters;   // 7/8 has 14 steps
        };

        for (const bool sendBarStart : { true, false })
        {
            UltraGateAudioProcessor proc;
            proc.prepareToPlay (kSampleRate, kBlock);
            FakePlayHead playHead;
            playHead.numerator = 7;
            playHead.denominator = 8;
            playHead.sendBarStart = sendBarStart;
            playHead.barStart = 11.0;   // bar lines at 11, 14.5, ... not at multiples of 3.5
            proc.setPlayHead (&playHead);

            const int step = stepAt (proc, playHead, lastSampleInStep9 (11.0, 3.5, 120.0));
            CHECK ((step == 9) == sendBarStart);
        }
    }

    // the timing the plug-in ran on, as the footer shows it
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        playHead.numerator = 7;
        playHead.denominator = 8;
        playHead.bpm = 133.5;
        proc.setPlayHead (&playHead);
        stepAt (proc, playHead, 0.0);

        auto shown = proc.getTimingDisplay();
        CHECK (shown.numerator == 7 && shown.denominator == 8 && shown.signatureKnown && ! shown.fromClock && near (shown.tempo, 133.5));

        playHead.numerator = 0;   // a host that sends no signature: 4/4 is assumed, and the footer says so
        stepAt (proc, playHead, 0.0);
        shown = proc.getTimingDisplay();
        CHECK (shown.numerator == 4 && shown.denominator == 4 && ! shown.signatureKnown);

        playHead.numerator = 99;   // nonsense is not believed either
        playHead.denominator = 5;
        stepAt (proc, playHead, 0.0);
        shown = proc.getTimingDisplay();
        CHECK (shown.numerator == 4 && shown.denominator == 4 && ! shown.signatureKnown);
    }

    // a bar-synced channel LFO runs one cycle per bar of the signature: in 3/4 the bar line is at ppq 3, in 4/4 it is at 4
    {
        const auto panSplit = [] (int numerator, double ppq)
        {
            UltraGateAudioProcessor proc;
            FakePlayHead playHead;
            playHead.numerator = numerator;
            playHead.denominator = 4;
            proc.setPlayHead (&playHead);

            allFxOff (proc);
            setParam (proc, ug::idx::routing, 1.0f);   // Bypass: the gate does not shape the signal
            setParam (proc, ug::idx::chain (1, ug::idx::chanGain), 0.0f);
            setParam (proc, ug::idx::chain (0, ug::idx::chanLfoPan), 1.0f);
            setParam (proc, ug::idx::chain (0, ug::idx::chanLfoMode), 0.0f);   // synced to the bars
            setParam (proc, ug::idx::chain (0, ug::idx::chanLfoRate), 0.25f);  // one bar
            proc.prepareToPlay (kSampleRate, kBlock);   // after the settings, so that the first block starts from them

            juce::AudioBuffer<float> buffer (2, kBlock);
            juce::MidiBuffer midi;
            const double quartersPerBlock = kBlock * 120.0 / 60.0 / kSampleRate;
            const int settleBlocks = 10;   // the pan is smoothed: let it reach the LFO before looking

            for (int b = 0; b <= settleBlocks; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < kBlock; ++i)
                        buffer.setSample (ch, i, 0.5f);

                playHead.ppq = ppq - (settleBlocks - b) * quartersPerBlock;   // the last block starts at `ppq`
                proc.processBlock (buffer, midi);
            }

            return std::abs (buffer.getSample (0, 0) - buffer.getSample (1, 0));
        };

        CHECK (panSplit (3, 3.0) < 0.1f);      // the LFO is at the start of its cycle: the pan is in the middle
        CHECK (panSplit (4, 3.0) > 0.5f);      // in 4/4 it is three quarters through the cycle: hard to one side
        CHECK (panSplit (4, 4.0) < 0.1f);
        CHECK (panSplit (7, 7.0) < 0.1f && panSplit (7, 4.0) > 0.15f);
    }
}

bool near (double a, double b) { return std::abs (a - b) < 1.0e-9; }

// tap tempo: the average of the last four intervals; a pause starts over; the first tap says nothing
void testTapTempo ()
{
    ug::TapTempo tap;
    CHECK (tap.tap (10.0) == 0.0);
    CHECK (near (tap.tap (10.5), 120.0) && near (tap.tap (11.0), 120.0));
    CHECK (std::abs (tap.tap (11.6) - 60.0 / ((0.5 + 0.5 + 0.6) / 3.0)) < 1.0e-9);
    CHECK (tap.tap (20.0) == 0.0);                    // more than two seconds: a new count
    CHECK (near (tap.tap (20.4), 150.0));
    tap.reset();
    CHECK (tap.tap (30.0) == 0.0 && near (tap.tap (31.0), 60.0));

    ug::TapTempo fast;
    fast.tap (0.0);
    CHECK (fast.tap (0.001) == ug::kMaxTempo);      // always within the tempo range

    ug::TapTempo slow;
    slow.tap (0.0);
    CHECK (near (slow.tap (1.9), 60.0 / 1.9));

    // how many taps are averaged: only the last intervals count, and a change starts over
    ug::TapTempo few;
    few.setTaps (3);                                  // two intervals
    few.tap (0.0);
    few.tap (0.5);
    few.tap (1.0);
    CHECK (near (few.tap (2.0), 60.0 / 0.75));        // (0.5 + 1.0) / 2: the first interval has dropped out
    CHECK (near (few.tap (3.0), 60.0));

    ug::TapTempo many;
    many.setTaps (9);                                 // eight intervals
    for (int i = 0; i <= 8; ++i)
        many.tap (0.5 * i);
    CHECK (near (many.tap (5.0), 60.0 / ((7 * 0.5 + 1.0) / 8.0)));

    ug::TapTempo limits;
    limits.setTaps (1);                               // at least two intervals
    limits.tap (0.0);
    limits.tap (0.5);
    limits.tap (1.0);
    CHECK (near (limits.tap (2.0), 60.0 / 0.75));
    limits.setTaps (999);                             // at most eight, and the change starts over
    CHECK (limits.tap (10.0) == 0.0);
}

// the clock: stopped it stands at the start, started it begins at the first beat and runs at the tempo
void testTransportClock ()
{
    ug::TransportClock clock;
    ug::BlockTiming timing;
    clock.fill (timing);
    CHECK (! timing.playing && timing.parked && timing.ppq == 0.0 && timing.tempo == ug::kDefaultTempo && timing.signatureKnown);

    clock.advance (48000, 48000.0);
    CHECK (clock.getPosition() == 0.0);                // stopped: no movement

    clock.setPlaying (true);
    clock.fill (timing);
    CHECK (timing.playing && ! timing.parked && timing.ppq == 0.0);
    clock.advance (48000, 48000.0);                    // one second at 120 BPM: two quarter notes
    CHECK (near (clock.getPosition(), 2.0));

    clock.setTempo (90.0);
    clock.setSignature (7, 8);
    clock.fill (timing);
    CHECK (timing.tempo == 90.0 && timing.numerator == 7 && timing.denominator == 8 && near (timing.ppq, 2.0));

    clock.setPlaying (false);
    clock.fill (timing);
    clock.setPlaying (true);
    clock.fill (timing);
    CHECK (timing.ppq == 0.0);                         // started again: from the beginning

    clock.setTempo (1.0);
    CHECK (clock.getTempo() == ug::kMinTempo);
    clock.setTempo (1.0e9);
    CHECK (clock.getTempo() == ug::kMaxTempo);
    clock.setTempo (std::nan (""));
    CHECK (clock.getTempo() == ug::kDefaultTempo);
    clock.setSignature (0, 4);
    clock.setSignature (4, 3);
    CHECK (clock.getNumerator() == 7 && clock.getDenominator() == 8);   // invalid signatures are ignored
}

// in the plug-in: stopped, the gate stands open and no step is shown; playing, the pattern runs
void testGateWhileStopped ()
{
    UltraGateAudioProcessor proc;
    proc.setUsesInternalClock (true);
    proc.prepareToPlay (kSampleRate, kBlock);
    allFxOff (proc);
    setParam (proc, ug::idx::attack, 0.0f);
    setParam (proc, ug::idx::decay, 0.2f);
    for (int c = 0; c < 2; ++c)
        setParam (proc, ug::idx::chain (c, ug::idx::chanLfoPan), 0.0f);   // a steady level

    juce::AudioBuffer<float> buffer (2, kBlock);
    juce::MidiBuffer midi;
    const auto process = [&]
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kBlock; ++i)
                buffer.setSample (ch, i, 0.5f);
        proc.processBlock (buffer, midi);
        return buffer.getSample (0, kBlock - 1);
    };

    float lowest = 10.0f, highest = 0.0f;
    for (int b = 0; b < 250; ++b)
    {
        const float v = process();
        if (b >= 10)
        {
            lowest = std::min (lowest, v);
            highest = std::max (highest, v);
        }
    }
    CHECK (proc.currentStep.load() == 0 && ! proc.transportPlaying.load());
    CHECK (highest > 0.05f && highest - lowest < 1.0e-3f);      // open, and the same all the time: the pattern does not run
    CHECK (proc.getTransportClock().getPosition() == 0.0);

    proc.getTransportClock().setPlaying (true);
    float lowestPlaying = 10.0f;
    for (int b = 0; b < 250; ++b)
        lowestPlaying = std::min (lowestPlaying, process());
    CHECK (proc.transportPlaying.load() && proc.currentStep.load() >= 1);
    CHECK (lowestPlaying < 0.1f * highest);                      // steps that are off close the gate
    CHECK (proc.getTransportClock().getPosition() > 3.0);

    proc.getTransportClock().setPlaying (false);                 // stopped again: the gate opens again, within a few milliseconds
    float last = 0.0f;
    for (int b = 0; b < 4; ++b)
        last = process();
    CHECK (std::abs (last - highest) < 1.0e-3f && proc.currentStep.load() == 0);

    const auto shown = proc.getTimingDisplay();
    CHECK (shown.fromClock && shown.signatureKnown && shown.numerator == 4);
}

// the bar of the Standalone clock follows its signature: 14 steps in a 7/8 bar of 84000 samples at 120 BPM
void testClockFollowsSignature ()
{
    UltraGateAudioProcessor proc;
    proc.setUsesInternalClock (true);
    proc.prepareToPlay (kSampleRate, 500);
    proc.setClockTempo (120.0, false);
    proc.setClockSignature (7, 8);
    proc.getTransportClock().setPlaying (true);

    juce::AudioBuffer<float> buffer (2, 500);
    juce::MidiBuffer midi;
    const auto blocks = [&] (int count)
    {
        for (int b = 0; b < count; ++b)
        {
            buffer.clear();
            proc.processBlock (buffer, midi);
        }
        return proc.currentStep.load();
    };

    CHECK (blocks (168) == 14);     // samples 0 to 83999: the last step of the bar
    CHECK (blocks (1) == 1);        // the bar line: step 1 again (in 4/4 this would be step 15)
    CHECK (near (proc.getTransportClock().getPosition(), 169.0 * 500.0 * 120.0 / 60.0 / kSampleRate));
}

// the tempo and signature are saved with the user settings: only the Standalone's own clock writes them
void testTransportSettingsSaved (const juce::File& settingsFile)
{
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("ultragate_transport_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (file);

    {
        UltraGateAudioProcessor inHost;                          // not the Standalone
        inHost.setClockTempo (77.0);
        inHost.setClockSignature (5, 4);
    }
    CHECK (! file.existsAsFile() || ! file.loadFileAsString().contains ("Transport"));

    {
        UltraGateAudioProcessor standalone;
        standalone.setUsesInternalClock (true);
        standalone.setClockTempo (93.5);
        standalone.setClockSignature (7, 8);
    }
    ug::Settings::setFileOverride (file);                        // forget the cache: read back from the file
    const auto back = ug::Settings::transport();
    CHECK (near (back.tempo, 93.5) && back.numerator == 7 && back.denominator == 8);

    UltraGateAudioProcessor next;                                // a new instance starts from them (and stopped)
    CHECK (near (next.getTransportClock().getTempo(), 93.5) && next.getTransportClock().getNumerator() == 7);
    CHECK (! next.getTransportClock().isPlaying());

    file.replaceWithText ("<UltraGateSettings><Transport tempo=\"9999\" numerator=\"0\" denominator=\"3\"/></UltraGateSettings>");
    ug::Settings::setFileOverride (file);
    const auto clamped = ug::Settings::transport();
    CHECK (near (clamped.tempo, ug::kMaxTempo) && clamped.numerator == 4 && clamped.denominator == 4);

    ug::Settings::setTransport ({});
    CHECK (! file.loadFileAsString().contains ("Transport"));    // the defaults are not written

    // how many taps the tap tempo averages: 5 by default, kept between 3 and 9, written only when it is not the default
    CHECK (ug::Settings::tapTaps() == ug::Settings::kDefaultTapTaps && ! file.loadFileAsString().contains ("tapTaps"));
    ug::Settings::setTapTaps (7);
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::tapTaps() == 7 && file.loadFileAsString().contains ("tapTaps"));
    ug::Settings::setTapTaps (1);
    CHECK (ug::Settings::tapTaps() == ug::Settings::kMinTapTaps);
    ug::Settings::setTapTaps (99);
    CHECK (ug::Settings::tapTaps() == ug::Settings::kMaxTapTaps);
    file.replaceWithText ("<UltraGateSettings tapTaps=\"500\"/>");
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::tapTaps() == ug::Settings::kMaxTapTaps);
    ug::Settings::setTapTaps (ug::Settings::kDefaultTapTaps);
    CHECK (! file.loadFileAsString().contains ("tapTaps"));

    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);
}

// the transport row of the window: its place on the page, and what it does
void testTransportRow ()
{
    namespace L = ug::layout;
    const auto bar = L::transportBar();
    CHECK (bar.getY() >= L::kChainBands[1].y + L::kChainBands[1].height && bar.getBottom() <= L::kFooter.y);
    CHECK (L::kFooter.y + L::kFooter.height <= UltraGateAudioProcessorEditor::kDesignHeight && bar.getRight() <= 802);
    CHECK (bar.getWidth() == ug::TransportBar::kWidth && bar.getHeight() == ug::TransportBar::kHeight);

    const auto findBar = [] (auto&& self, juce::Component& root) -> ug::TransportBar*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* found = dynamic_cast<ug::TransportBar*> (child))
                return found;
            if (auto* found = self (self, *child))
                return found;
        }
        return nullptr;
    };

    UltraGateAudioProcessor proc;
    proc.setUsesInternalClock (true);
    proc.prepareToPlay (kSampleRate, kBlock);
    auto editor = openEditor (proc);

    auto* transport = findBar (findBar, *editor);
    CHECK (transport != nullptr);

    if (transport != nullptr)
    {
        // five widgets, all inside the bar and none on another
        const juce::Component* widgets[] = { &transport->getPlayButton(), &transport->getTempoSlider(), &transport->getTapButton(),
                                             &transport->getNumeratorButton(), &transport->getDenominatorButton() };
        bool inside = true, apart = true;
        for (size_t a = 0; a < 5; ++a)
        {
            inside = inside && transport->getLocalBounds().contains (widgets[a]->getBounds()) && widgets[a]->isVisible();
            for (size_t b = a + 1; b < 5; ++b)
                apart = apart && ! widgets[a]->getBounds().intersects (widgets[b]->getBounds());
        }
        CHECK (inside && apart);

        auto& play = transport->getPlayButton();
        CHECK (play.getTitle() == "PLAY" && ! play.isLitNow());
        play.trigger();
        CHECK (proc.getTransportClock().isPlaying() && play.getTitle() == "STOP" && play.isLitNow());
        play.trigger();
        CHECK (! proc.getTransportClock().isPlaying() && play.getTitle() == "PLAY");

        CHECK (! transport->tap (100.0));                       // the first tap says nothing
        CHECK (transport->tap (100.5) && near (proc.getTransportClock().getTempo(), 120.0));
        CHECK (transport->tap (100.9) && proc.getTransportClock().getTempo() > 120.0);

        transport->getTempoSlider().setValue (90.0, juce::sendNotificationSync);
        CHECK (near (proc.getTransportClock().getTempo(), 90.0));
        transport->getTempoSlider().setValue (9999.0, juce::sendNotificationSync);
        CHECK (near (proc.getTransportClock().getTempo(), ug::kMaxTempo));      // the slider keeps to the tempo range

        // the same controls as SETTINGS | TRANSPORT: a straight slider (no skew), 0.1 from the arrow keys and 1 with Shift, whole BPM from a drag
        auto& footerTempo = transport->getTempoSlider();
        footerTempo.setValue (100.0, juce::sendNotificationSync);
        CHECK (footerTempo.getSkewFactor() == 1.0 && footerTempo.keyPressed (juce::KeyPress (juce::KeyPress::upKey)) && near (proc.getTransportClock().getTempo(), 100.1));
        CHECK (footerTempo.keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0)) && near (proc.getTransportClock().getTempo(), 99.1));
        if (auto* fine = dynamic_cast<ug::TempoSlider*> (&footerTempo))
            CHECK (fine->snapValue (100.9, juce::Slider::absoluteDrag) == 101.0);
        else
            CHECK (false);

        proc.setClockSignature (7, 8);
        transport->refresh();
        CHECK (transport->getNumeratorButton().getTitle() == "7" && transport->getDenominatorButton().getTitle() == "8");
    }

    // in a host the widgets are not shown (the host's tempo and signature are only displayed)
    UltraGateAudioProcessor inHost;
    inHost.prepareToPlay (kSampleRate, kBlock);
    auto hostEditor = openEditor (inHost);

    if (auto* hostBar = findBar (findBar, *hostEditor))
        CHECK (! hostBar->getPlayButton().isVisible() && ! hostBar->getTempoSlider().isVisible() && ! hostBar->getNumeratorButton().isVisible());
    else
        CHECK (false);

    ug::Settings::setTransport ({});   // leave the shared test settings as they were
}

// ---- the Standalone transport: tap tempo, the clock, the gate while stopped, and what is saved (0.30.0) -------------------------
void testStandaloneTransport (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    testTapTempo ();

    testTransportClock ();

    testGateWhileStopped ();

    testClockFollowsSignature ();

    testTransportSettingsSaved (settingsFile);

    testTransportRow ();
}

} // namespace

void runTransportTests (const TestEnv& env)
{
    testTimeSignaturesAndClock (env);
    testStandaloneTransport (env);
}
} // namespace ugtest

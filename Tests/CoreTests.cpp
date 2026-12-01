// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- parameter model ---------------------------------------------------------------------------
void testParameterModel (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    CHECK (proc.getParameters().size() == ug::kNumParams);
    CHECK (ug::indexFromId (ug::paramId (112)) == 112);
    CHECK (ug::indexFromId ("x123") == -1);

    CHECK (std::abs (getParam (proc, 45) - 0.8f) < 1.0e-5f);     // gate gain
    CHECK (getParam (proc, ug::idx::patternStep (1, 1)) == 1.0f && getParam (proc, ug::idx::patternStep (1, 4)) == 0.0f);   // the factory pattern
    CHECK (getParam (proc, 1) == 0.0f && getParam (proc, ug::idx::doubleSpeed) == 0.0f);   // the original's pattern parameters are not used
    CHECK (std::abs (getParam (proc, 60) - 0.25f) < 1.0e-5f);    // ch1 sync factor
    CHECK (std::abs (getParam (proc, 107) - 0.6f) < 1.0e-5f);    // ch2 gain
    CHECK (std::abs (getParam (proc, 108) - 0.99f) < 1.0e-5f);   // ch2 pan

    bool factoryPatterns = true;                                 // patterns 2 to 4 of the original's program 1 (16-bit masks)
    const uint32_t factorySteps[4] = { 0u, 30583u, 23405u, 17553u }, factoryTies[4] = { 0u, 17476u, 20480u, 7168u };
    for (int p = 2; p <= 4; ++p)
        for (int n = 1; n <= ug::kMaxSteps; ++n)
        {
            const bool step = n <= 16 && ((factorySteps[p - 1] >> (n - 1)) & 1u) != 0u, tie = n <= 16 && ((factoryTies[p - 1] >> (n - 1)) & 1u) != 0u;
            factoryPatterns = factoryPatterns && (getParam (proc, ug::idx::patternStep (p, n)) > 0.5f) == step
                                              && (getParam (proc, ug::idx::patternTie (p, n)) > 0.5f) == tie;
        }
    CHECK (factoryPatterns);

    CHECK (ug::decodeStepSize (getParam (proc, ug::idx::stepSize)) == ug::StepSize::sixteenth && getParam (proc, ug::idx::lengthMode) == 0.0f);
    CHECK (ug::decodePatternLength (getParam (proc, ug::idx::patternLength)) == 16 && getParam (proc, ug::idx::barFit) == 0.0f);

    CHECK (ug::formatParameterValue (46, 0.5f) == "Passthru");
    CHECK (ug::formatParameterValue (65, 0.75f) == "Band-pass");
    CHECK (ug::decodeMultiplierBits (ug::encodeMultiplierBits (true, true)).dotted);
    CHECK (ug::nextCycleCode (1.0f) == 0.25f && ug::nextCycleCode (0.25f) == 0.5f);
    CHECK (ug::nextRoutingCode (0.75f) == 0.25f);
    CHECK (ug::nextPatternModeCode (0.75f) == 0.0f);
    CHECK (ug::LicenseManager::isActivated());                   // default build: license check off
    CHECK (! ug::LicenseManager::isKeyValid ("garbage"));
}

// ---- gate timing and envelope ------------------------------------------------------------------------
void testGateTimingAndEnvelope (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);

    allFxOff (proc);
    setParam (proc, ug::idx::attack, 0.0f);
    setParam (proc, ug::idx::decay, 0.2f);

    const auto r = run (proc, playHead, 0.0, 8.0);   // two bars
    CHECK (r.allFinite);
    CHECK (r.maxAbs <= 1.0f);
    CHECK (r.peakPerStep[1] > 0.3f);                // step 1 is on
    CHECK (r.peakPerStep[4] < 0.05f);               // step 4 is off in program 1
    CHECK (r.peakPerStep[5] < 0.05f);
    CHECK (r.peakPerStep[6] > 0.3f);                // step 6 is on
    std::cout << "gate peaks  step1=" << r.peakPerStep[1] << " step4=" << r.peakPerStep[4]
              << " step6=" << r.peakPerStep[6] << "\n";
}

// ---- robustness: no PPQ / no playhead, default FX chain ----------------------------------------------------
void testRobustnessWithoutPlayhead (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    playHead.available = false;
    proc.setPlayHead (&playHead);

    const auto r = run (proc, playHead, 0.0, 8.0);
    CHECK (r.allFinite);
    CHECK (r.maxAbs <= 1.0f);
    CHECK (r.maxAbs > 0.01f);                       // audible with the factory FX chain
    int steps = 0;
    for (int s = 1; s <= 16; ++s)
        if (r.visited[s]) ++steps;
    CHECK (steps == 16);

    proc.setPlayHead (nullptr);
    juce::AudioBuffer<float> buffer (2, kBlock);
    juce::MidiBuffer midi;
    proc.processBlock (buffer, midi);               // must not crash without a playhead
}

// ---- every effect type runs finite and bounded ------------------------------------------------------------
void testEveryEffectTypeRunsFinite (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);

    for (int c = 0; c < 2; ++c)
    {
        for (int fx = 0; fx < 4; ++fx)
            setParam (proc, ug::idx::fxOn (c, fx), 1.0f);

        setParam (proc, ug::idx::chain (c, ug::idx::delayFeedback), 0.95f);
        setParam (proc, ug::idx::chain (c, ug::idx::filterReso), 1.0f);
        setParam (proc, ug::idx::chain (c, ug::idx::filterLfo), 1.0f);
        setParam (proc, ug::idx::chain (c, ug::idx::modDepth), 1.0f);
        setParam (proc, ug::idx::chain (c, ug::idx::eqDrive), 1.0f);
        setParam (proc, ug::idx::chain (c, ug::idx::chanLfoPan), 1.0f);
    }

    for (const float filterType : { 0.25f, 0.5f, 0.75f })
        for (const float modType : { 0.25f, 0.5f, 0.75f })
        {
            setParam (proc, ug::idx::chain (0, ug::idx::filterType), filterType);
            setParam (proc, ug::idx::chain (1, ug::idx::filterType), filterType);
            setParam (proc, ug::idx::chain (0, ug::idx::modType), modType);
            setParam (proc, ug::idx::chain (1, ug::idx::modType), modType);

            const auto r = run (proc, playHead, 0.0, 4.0);
            CHECK (r.allFinite);
            CHECK (r.maxAbs <= 1.0f);
        }
}

// ---- pattern chain 1>4 -------------------------------------------------------------------------------------------
void testPatternChain (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);

    allFxOff (proc);
    setParam (proc, ug::idx::patternMode, 0.75f);

    run (proc, playHead, 0.0, 8.5);                 // bar starts at ppq 0, 4, 8 -> patterns 1, 2, 3
    eventually ([&]   // the timer mirrors audio-thread changes to the parameters
    {
        CHECK (std::abs (getParam (proc, ug::idx::activePattern) - 0.3f) < 1.0e-4f);
    });
    std::cout << "active pattern after 3 bars (1>4): " << getParam (proc, ug::idx::activePattern) << "\n";
}

// ---- MIDI pattern switching --------------------------------------------------------------------------------------
void testMidiPatternSwitching (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);

    allFxOff (proc);
    setParam (proc, ug::idx::midiSwitching, 1.0f);

    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::noteOn (1, 62, (juce::uint8) 100), 10);   // D => pattern 3
    run (proc, playHead, 0.0, 4.5, &midi);          // pattern change takes effect at the next bar start
    eventually ([&]
    {
        CHECK (std::abs (getParam (proc, ug::idx::activePattern) - 0.3f) < 1.0e-4f);
    });
}

// ---- state round-trip --------------------------------------------------------------------------------------------
void testStateRoundTrip (const TestEnv&)
{
    UltraGateAudioProcessor a;
    setParam (a, 45, 0.33f);
    setParam (a, 62, 0.75f);
    setParam (a, 3, 0.0f);

    juce::MemoryBlock state;
    a.getStateInformation (state);

    UltraGateAudioProcessor b;
    b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (std::abs (getParam (b, 45) - 0.33f) < 1.0e-5f);
    CHECK (std::abs (getParam (b, 62) - 0.75f) < 1.0e-5f);
    CHECK (getParam (b, 3) == 0.0f);
}

// ---- the built-in bank and the host's programs -------------------------------------------------------------------------
void testBuiltInBankAndHostPrograms (const TestEnv&)
{
    UltraGateAudioProcessor a;
    const auto starter = ug::PresetLibrary::scanBank ("Starter");

    CHECK (starter.has_value() && starter->presets.size() == 10);   // installed from the embedded .ugbank on first use
    CHECK (a.getProgramBank() == "Starter" && a.getNumPrograms() == UltraGateAudioProcessor::kHostPrograms);   // a fixed 128 slots
    CHECK (a.getProgramName (0) == "Tight Chop");                   // the bank's own order, not alphabetical
    CHECK (a.getProgramName (9) == "Random 02" && a.getProgramName (10) == "(empty)" && a.getProgramName (127) == "(empty)");
    CHECK (a.getProgramName (-1).isEmpty() && a.getProgramName (128).isEmpty());
    CHECK (a.getCurrentProgram() == 0 && ! a.getActivePreset().isValid() && a.getActivePresetName() == "Init");
    CHECK (! a.isProgramModified());                                // "Init": the defaults, unchanged

    // the built-in presets are well formed: values in range, switches on or off, the original's pattern parameters converted
    for (const auto& preset : starter->presets)
    {
        bool sane = preset.meta.id.isNotEmpty() && preset.meta.category.isNotEmpty() && preset.file.existsAsFile();
        bool anyStep = false;

        for (int i = 0; i < ug::kNumParams; ++i)
        {
            const float v = preset.values[static_cast<size_t> (i)];
            sane = sane && v >= 0.0f && v <= 1.0f && (! ug::isBoolParameter (i) || v == 0.0f || v == 1.0f);
            sane = sane && (! ug::isLegacyPatternParameter (i) || v == 0.0f);
        }

        for (int p = 1; p <= ug::kNumPatterns; ++p)
            for (int n = 1; n <= ug::kMaxSteps; ++n)
                anyStep = anyStep || preset.values[static_cast<size_t> (ug::idx::patternStep (p, n))] > 0.5f;

        sane = sane && anyStep && ug::decodePatternLength (preset.values[ug::idx::patternLength]) == 16;
        CHECK (sane);
    }

    const auto& chosen = starter->presets[9];
    a.setCurrentProgram (9);
    CHECK (a.getCurrentProgram() == 9 && a.getActivePreset() == (ug::PresetRef { "Starter", chosen.ref.name }));
    int applied = 0;
    for (int i = 0; i < ug::kNumParams; ++i)
        if (std::abs (getParam (a, i) - chosen.values[static_cast<size_t> (i)]) < 1.0e-4f)
            ++applied;
    CHECK (applied == ug::kNumParams);
    CHECK (! a.isProgramModified());

    a.setCurrentProgram (500);                       // out of range: ignored
    CHECK (a.getCurrentProgram() == 9);
    a.setCurrentProgram (10);                        // an empty slot: ignored too
    CHECK (a.getCurrentProgram() == 9 && a.getActivePresetName() == chosen.ref.name);

    juce::MemoryBlock state;
    a.getStateInformation (state);
    UltraGateAudioProcessor b;
    b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (b.getCurrentProgram() == 9 && b.getActivePresetName() == chosen.ref.name && ! b.isProgramModified());

    a.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    a.setPlayHead (&playHead);
    for (int program = 0; program < static_cast<int> (starter->presets.size()); ++program)
    {
        a.setCurrentProgram (program);
        const auto r = run (a, playHead, 0.0, 2.0);
        CHECK (r.allFinite && r.maxAbs <= 1.0f);
    }
    a.setPlayHead (nullptr);
}

// ---- undo / redo ----------------------------------------------------------------------------------------------------
void testUndoRedo (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    auto* gain = proc.apvts.getParameter (ug::paramId (ug::idx::gateGain));
    auto* decay = proc.apvts.getParameter (ug::paramId (ug::idx::decay));
    const float gain0 = gain->getValue(), decay0 = decay->getValue();

    // writes without a gesture (automation, mirroring) are not recorded
    setParam (proc, ug::idx::gateGain, 0.1f);
    CHECK (! proc.undoHistory.canUndo());
    setParam (proc, ug::idx::gateGain, gain0);

    // a single edit
    ug::setParameterValue (gain, 0.5f);
    CHECK (proc.undoHistory.canUndo() && ! proc.undoHistory.canRedo());
    CHECK (proc.undoHistory.undo());
    CHECK (std::abs (gain->getValue() - gain0) < 1.0e-5f);
    CHECK (proc.undoHistory.canRedo());
    CHECK (proc.undoHistory.redo());
    CHECK (std::abs (gain->getValue() - 0.5f) < 1.0e-5f);

    // a drag (many values inside one gesture) is one step
    gain->beginChangeGesture();
    for (float v : { 0.6f, 0.7f, 0.9f })
        gain->setValueNotifyingHost (v);
    gain->endChangeGesture();
    CHECK (proc.undoHistory.undo());
    CHECK (std::abs (gain->getValue() - 0.5f) < 1.0e-5f);

    // several edits inside a group are one step
    proc.undoHistory.clear();
    {
        ug::ScopedUndoGroup group (proc.undoHistory, "test");
        ug::setParameterValue (gain, 0.2f);
        ug::setParameterValue (decay, 0.9f);
        ug::setParameterValue (proc.apvts.getParameter (ug::paramId (ug::idx::patternStep (1, 1))), 0.0f);
    }
    CHECK (proc.undoHistory.undo());
    CHECK (std::abs (gain->getValue() - 0.5f) < 1.0e-5f);
    CHECK (std::abs (decay->getValue() - decay0) < 1.0e-5f);
    CHECK (getParam (proc, ug::idx::patternStep (1, 1)) == 1.0f);
    CHECK (! proc.undoHistory.canUndo());
    CHECK (proc.undoHistory.redo());
    CHECK (getParam (proc, ug::idx::patternStep (1, 1)) == 0.0f && std::abs (decay->getValue() - 0.9f) < 1.0e-5f);

    // loading a program is one step and restores the program index
    proc.undoHistory.clear();
    proc.setCurrentProgram (5);
    CHECK (proc.getCurrentProgram() == 5);
    CHECK (proc.undoHistory.undo());
    CHECK (proc.getCurrentProgram() == 0);
    CHECK (std::abs (decay->getValue() - 0.9f) < 1.0e-5f);   // value from before the load
    CHECK (proc.undoHistory.redo());
    CHECK (proc.getCurrentProgram() == 5);

    // restoring state clears the history
    juce::MemoryBlock state;
    proc.getStateInformation (state);
    ug::setParameterValue (gain, 0.4f);
    CHECK (proc.undoHistory.canUndo());
    proc.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (! proc.undoHistory.canUndo() && ! proc.undoHistory.canRedo());
}

// ---- program change behaviour: gliding effect settings, restarting the pattern chain -----------------------------------
void testProgramChangeBehaviour (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    // user settings (defaults: smoothing on, restart off) are saved and read back
    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("ultragate_behaviour_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::smoothProgramChanges() && ! ug::Settings::restartOnProgramChange() && ! ug::Settings::highContrast());
    ug::Settings::setSmoothProgramChanges (false);
    ug::Settings::setRestartOnProgramChange (true);
    ug::Settings::setFileOverride (file);                          // forget the cache: read back from the file
    CHECK (! ug::Settings::smoothProgramChanges() && ug::Settings::restartOnProgramChange());
    {
        UltraGateAudioProcessor proc;                              // takes its starting values from the settings
        CHECK (! proc.getSmoothProgramChanges() && proc.getRestartOnProgramChange());
        proc.setSmoothProgramChanges (true);
        proc.setRestartOnProgramChange (false);
    }
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::smoothProgramChanges() && ! ug::Settings::restartOnProgramChange());
    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);

    // a chain glides to new settings instead of jumping (a pan change is the simplest to measure)
    const auto firstOutput = [] (double glideSeconds, int samplesAfter)
    {
        ug::ChannelChain chain;
        chain.prepare (44100.0);
        ug::BlockTiming timing;
        ug::ChainParams a, b;
        a.chanPan = 0.2f;
        b.chanPan = 0.8f;

        float left = 0.0f, right = 0.0f;
        chain.beginBlock (a, timing);
        for (int i = 0; i < 400; ++i)
            chain.process (0.5f, 0.5f, false, left, right);

        if (glideSeconds > 0.0)
            chain.armSmoothing (glideSeconds);
        chain.beginBlock (b, timing);
        chain.process (0.5f, 0.5f, false, left, right);
        const float first = left;

        for (int i = 0; i < samplesAfter; ++i)
            chain.process (0.5f, 0.5f, false, left, right);

        return std::make_pair (first, left);
    };

    const auto jump = firstOutput (0.0, 4000);
    CHECK (jump.first > 0.09f && jump.first < 0.12f);              // no program glide, but the knob smoothing: a few samples in it has barely left the old 0.1...
    CHECK (std::abs (jump.second - 0.4f) < 3.0e-3f);               // ...and about 90 ms (six time constants of 15 ms) later it has arrived
    const auto glide = firstOutput (0.05, 4000);
    CHECK (glide.first > 0.1f && glide.first < 0.2f);              // starts from the old 0.1, not the new 0.4
    CHECK (std::abs (glide.second - 0.4f) < 3.0e-3f);              // and has arrived once the window is over

    // the glide time is respected: a long glide is still on its way, a short one moves faster at first
    const auto slow = firstOutput (0.4, 4000);                     // 4000 samples is about 90 ms of a 400 ms glide
    CHECK (slow.first < glide.first && slow.second > 0.2f && slow.second < 0.35f);
    const auto quick = firstOutput (0.005, 4000);
    CHECK (quick.first > glide.first && std::abs (quick.second - 0.4f) < 3.0e-3f);

    // the glide time setting is limited to 5..500 ms, saved, and read back
    const auto glideFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                               .getChildFile ("ultragate_glide_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (glideFile);
    CHECK (ug::Settings::glideTimeMs() == ug::Settings::kDefaultGlideMs);
    ug::Settings::setGlideTimeMs (120);
    ug::Settings::setFileOverride (glideFile);                     // forget the cache: read back from the file
    CHECK (ug::Settings::glideTimeMs() == 120);
    {
        UltraGateAudioProcessor proc;
        CHECK (proc.getGlideTimeMs() == 120);
        proc.setGlideTimeMs (9999);
        CHECK (proc.getGlideTimeMs() == ug::Settings::kMaxGlideMs);
        proc.setGlideTimeMs (1);
        CHECK (proc.getGlideTimeMs() == ug::Settings::kMinGlideMs);
        proc.setGlideTimeMs (200, false);                          // not saved yet (as while dragging)
        CHECK (proc.getGlideTimeMs() == 200 && ug::Settings::glideTimeMs() == ug::Settings::kMinGlideMs);
        proc.setGlideTimeMs (200);
        CHECK (ug::Settings::glideTimeMs() == 200);
    }
    glideFile.deleteFile();
    ug::Settings::setFileOverride (settingsFile);

    // restarting the pattern chain: with 1>4 playing, a restart sends the next bar back to pattern 1
    const auto patternAfterNextBar = [] (bool restart)
    {
        ug::PatternMemory memory;
        ug::GateSequencer sequencer (memory);
        sequencer.prepare (44100.0);

        ug::GateBlockParams params;
        params.patternMode = ug::PatternMode::oneToFour;

        ug::BlockTiming timing;
        timing.playing = true;
        double ppq = 0.0;

        const auto advance = [&] (double beats)
        {
            const double end = ppq + beats;
            while (ppq < end)
            {
                timing.ppq = ppq;
                sequencer.beginBlock (timing, params);
                for (int i = 0; i < 512; ++i)
                    sequencer.tick (i);
                ppq += 512.0 / 44100.0 * 2.0;
            }
        };

        advance (10.0);                                            // bars 1, 2 and 3 have started: patterns 1, 2, 3
        if (restart)
            memory.restart.store (true);
        advance (4.0);                                             // crosses the next bar line
        return memory.activePattern.load();
    };

    CHECK (patternAfterNextBar (false) == 4);                      // the chain carries on
    CHECK (patternAfterNextBar (true) == 1);                       // the chain starts over
}

// ---- gate envelope settings: attack, decay and shuffle can change at any time without a jump in the gate --------------------
void testGateEnvelopeSettings (const TestEnv&)
{
    // Largest sample-to-sample change of the gate, with the settings changed at the start of every block.
    const auto largestJump = [] (bool changing, bool sweepShuffle, int* triggers)
    {
        ug::PatternMemory memory;
        memory.stepMasks[0].store (0x1111u);                       // steps 1, 5, 9 and 13: long decays between them
        ug::GateSequencer sequencer (memory);
        sequencer.prepare (44100.0);

        ug::BlockTiming timing;
        timing.playing = true;
        ug::GateBlockParams params;
        params.attack = 0.2f;
        params.decay = 0.5f;
        params.shuffle = sweepShuffle ? 0.0f : 0.5f;

        uint32_t seed = 12345;
        const auto random = [&seed] { seed = seed * 1664525u + 1013904223u; return static_cast<float> (seed >> 8) / 16777216.0f; };

        float previous = 0.0f, worst = 0.0f;
        int lastStep = 0, retriggers = 0;
        double ppq = 0.0;
        constexpr int block = 64;

        for (int n = 0; n < 4000; ++n)
        {
            if (changing)
            {
                params.attack = random();
                params.decay = random();
                if (sweepShuffle)
                    params.shuffle = random();
            }

            timing.ppq = ppq;
            sequencer.beginBlock (timing, params);
            for (int i = 0; i < block; ++i)
            {
                const float envelope = sequencer.tick (i);
                worst = std::max (worst, std::abs (envelope - previous));
                previous = envelope;

                // a step number going backwards inside a bar would be a repeated trigger
                const int step = sequencer.getCurrentStep();
                if (step < lastStep && step != 1)
                    ++retriggers;
                lastStep = step;
            }
            ppq += block / 44100.0 * 2.0;
        }

        if (triggers != nullptr)
            *triggers = retriggers;
        return worst;
    };

    // The fastest the gate can move is a full attack and decay together over the 5 ms minimum (220 samples at 44.1 kHz).
    const float limit = 2.0f / 220.0f * 1.5f;
    int backwards = 0;
    CHECK (largestJump (false, false, nullptr) < limit);           // settings held: the original behaviour
    CHECK (largestJump (true, false, nullptr) < limit);            // attack and decay changing every block
    CHECK (largestJump (true, true, &backwards) < limit);          // and shuffle too
    CHECK (backwards == 0);

    // 1>2 with shuffle in big blocks (the Standalone's 2560 samples at 109 BPM): the bar line falls inside a block, and the chain must still
    // advance exactly once per bar, so the patterns alternate 1, 2, 1, 2 and the first step is triggered once
    {
        const auto chainOverBars = [] (float shuffle, int blockSize, double tempo, bool oneToFour, int bars, int* firstSteps)
        {
            ug::PatternMemory memory;
            memory.stepMasks[0].store (0xFFFFu);
            memory.stepMasks[1].store (0xFFFFu);
            memory.stepMasks[2].store (0xFFFFu);
            memory.stepMasks[3].store (0xFFFFu);
            memory.activePattern.store (1);
            ug::GateSequencer sequencer (memory);
            sequencer.prepare (44100.0);

            ug::GateBlockParams params;
            params.patternMode = oneToFour ? ug::PatternMode::oneToFour : ug::PatternMode::oneToTwo;
            params.shuffle = shuffle;

            ug::BlockTiming timing;
            timing.playing = true;
            timing.tempo = tempo;
            timing.numSamples = blockSize;

            std::vector<int> seen;
            int entered = 0, previousStep = 0, lastLive = 0;
            double ppq = 0.0;
            const double blockQuarters = static_cast<double> (blockSize) / 44100.0 * tempo / 60.0;

            while (ppq < 4.0 * bars)
            {
                timing.ppq = ppq;
                timing.finish (0.0, false);
                sequencer.beginBlock (timing, params);

                for (int i = 0; i < blockSize; ++i)
                {
                    sequencer.tick (i);
                    const int step = sequencer.getCurrentStep();

                    if (step == 1 && previousStep != 1)
                        ++entered;

                    previousStep = step;

                    if (memory.livePattern.load() != lastLive)
                    {
                        lastLive = memory.livePattern.load();
                        seen.push_back (lastLive);
                    }
                }

                ppq += blockQuarters;
            }

            if (firstSteps != nullptr)
                *firstSteps = entered;

            return seen;
        };

        int entered = 0;
        const auto seen = chainOverBars (0.14f, 2560, 109.0, false, 30, &entered);
        bool alternates = seen.size() >= 28;
        for (size_t i = 1; i < seen.size(); ++i)
            alternates = alternates && seen[i] != seen[i - 1];
        CHECK (alternates);
        CHECK (entered >= 29 && entered <= 31);                       // one entry to step 1 per bar

        const auto four = chainOverBars (0.5f, 2560, 109.0, true, 24, nullptr);
        bool cycles = four.size() >= 22;
        for (size_t i = 1; i < four.size(); ++i)
            cycles = cycles && four[i] == four[i - 1] % 4 + 1;
        CHECK (cycles);
    }
}

} // namespace

void runCoreTests (const TestEnv& env)
{
    testParameterModel (env);
    testGateTimingAndEnvelope (env);
    testRobustnessWithoutPlayhead (env);
    testEveryEffectTypeRunsFinite (env);
    testPatternChain (env);
    testMidiPatternSwitching (env);
    testStateRoundTrip (env);
    testBuiltInBankAndHostPrograms (env);
    testUndoRedo (env);
    testProgramChangeBehaviour (env);
    testGateEnvelopeSettings (env);
}
} // namespace ugtest

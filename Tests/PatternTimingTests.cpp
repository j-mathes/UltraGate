// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- step sizes, lengths and the pattern parameters (0.31.0) ------------------------------------------------------------------
void testStepSizesAndLengths (const TestEnv&)
{
    const auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-9; };

    // the settings and their decoders
    bool roundTrip = true;
    for (int i = 0; i < 5; ++i)
        roundTrip = roundTrip && static_cast<int> (ug::decodeStepSize (ug::encodeStepSize (static_cast<ug::StepSize> (i)))) == i;
    for (int i = 0; i < 3; ++i)
        roundTrip = roundTrip && static_cast<int> (ug::decodeStepFeel (ug::encodeStepFeel (static_cast<ug::StepFeel> (i)))) == i;
    for (int n = 1; n <= ug::kMaxSteps; ++n)
        roundTrip = roundTrip && ug::decodePatternLength (ug::encodePatternLength (n)) == n;
    CHECK (roundTrip);
    CHECK (ug::decodePatternLength (0.0f) == 1 && ug::decodePatternLength (1.0f) == 32 && ug::decodePatternLength (7.0f) == 32);
    CHECK (near (ug::stepLengthInQuarters (ug::StepSize::quarter, ug::StepFeel::straight), 1.0)
           && near (ug::stepLengthInQuarters (ug::StepSize::sixteenth, ug::StepFeel::straight), 0.25)
           && near (ug::stepLengthInQuarters (ug::StepSize::sixtyFourth, ug::StepFeel::straight), 0.0625)
           && near (ug::stepLengthInQuarters (ug::StepSize::sixteenth, ug::StepFeel::triplet), 1.0 / 6.0)
           && near (ug::stepLengthInQuarters (ug::StepSize::eighth, ug::StepFeel::dotted), 0.75));

    // how a pattern is laid over a bar (AUTO) or over its own length (FREE)
    const auto autoLayout = [] (int numerator, int denominator, ug::StepSize size, ug::StepFeel feel, bool shorten)
    {
        return ug::computePatternLayout (true, 0, ug::stepLengthInQuarters (size, feel), ug::barLengthInQuarters (numerator, denominator), shorten);
    };
    using S = ug::StepSize;
    using F = ug::StepFeel;

    auto layout = autoLayout (4, 4, S::sixteenth, F::straight, false);
    CHECK (layout.steps == 16 && layout.exactFit && layout.followsBar && ! layout.remainder && ! layout.capped && near (layout.cycleQuarters, 4.0));
    CHECK (autoLayout (3, 4, S::sixteenth, F::straight, false).steps == 12 && autoLayout (7, 8, S::sixteenth, F::straight, false).steps == 14);
    CHECK (autoLayout (5, 4, S::sixteenth, F::straight, false).steps == 20 && autoLayout (6, 8, S::eighth, F::straight, false).steps == 6);
    CHECK (autoLayout (4, 4, S::thirtySecond, F::straight, false).steps == 32 && autoLayout (4, 4, S::sixteenth, F::triplet, false).steps == 24);
    CHECK (autoLayout (4, 4, S::quarter, F::straight, false).steps == 4 && autoLayout (4, 4, S::eighth, F::triplet, false).steps == 12);

    layout = autoLayout (4, 4, S::sixtyFourth, F::straight, false);                       // 64 steps do not fit: the first 32 play, the rest of the bar is silent
    CHECK (layout.steps == 32 && layout.capped && layout.remainder && ! layout.exactFit);
    layout = autoLayout (4, 4, S::sixteenth, F::dotted, false);                            // 10.67 steps
    CHECK (layout.steps == 10 && layout.remainder && ! layout.lastStepShortened && ! layout.exactFit);
    layout = autoLayout (4, 4, S::sixteenth, F::dotted, true);
    CHECK (layout.steps == 11 && layout.lastStepShortened && ! layout.remainder && ! layout.exactFit);
    layout = autoLayout (7, 8, S::quarter, F::dotted, false);                              // a dotted quarter in 7/8: 2.33 steps
    CHECK (layout.steps == 2 && layout.remainder);
    layout = autoLayout (1, 8, S::quarter, F::straight, false);                            // a step longer than the bar: one step, as long as the bar
    CHECK (layout.steps == 1 && layout.lastStepShortened);

    layout = ug::computePatternLayout (false, 12, 0.25, 7.0 / 2.0, false);                // FREE: its own length, whatever the bar is
    CHECK (layout.steps == 12 && ! layout.followsBar && layout.exactFit && near (layout.cycleQuarters, 3.0));
    CHECK (ug::computePatternLayout (false, 99, 0.125, 4.0, false).steps == 32 && ug::computePatternLayout (false, 0, 0.125, 4.0, false).steps == 1);

    // the pattern parameters: ids, names, defaults, and what a host may automate
    {
        UltraGateAudioProcessor proc;
        CHECK (ug::kNumParams == 385 && ug::kFirstMacroParam == 374 && ug::kFirstPuckParam == 382 && proc.getParameters().size() == 385);
        CHECK (ug::idx::patternStep (1, 1) == 118 && ug::idx::patternTie (1, 1) == 150 && ug::idx::patternStep (2, 1) == 182 && ug::idx::patternTie (4, 32) == 373);
        const auto cell = ug::cellOf (ug::idx::patternTie (3, 12));
        CHECK (cell.pattern == 3 && cell.isTie && cell.number == 12);
        CHECK (ug::parameterName (ug::idx::patternStep (2, 5)) == "Pattern 2 Step 5" && ug::parameterName (ug::idx::patternTie (4, 32)) == "Pattern 4 Tie 32");
        CHECK (ug::parameterName (ug::idx::stepSize) == "Step Size" && ug::parameterName (ug::idx::patternLength) == "Pattern Length");
        CHECK (ug::formatParameterValue (ug::idx::stepSize, ug::encodeStepSize (S::thirtySecond)) == "1/32");
        CHECK (ug::formatParameterValue (ug::idx::stepFeel, 0.5f) == "Triplet" && ug::formatParameterValue (ug::idx::lengthMode, 1.0f) == "Free");
        CHECK (ug::formatParameterValue (ug::idx::patternLength, ug::encodePatternLength (12)) == "12 steps");
        CHECK (ug::paramId (373) == "p373" && ug::indexFromId ("p373") == 373 && ug::indexFromId ("p374") == 374 && ug::indexFromId ("p381") == 381 && ug::indexFromId ("p383") == 383 && ug::indexFromId ("p384") == 384 && ug::indexFromId ("p385") == -1);

        // the macros: p374..p381, automatable, named, at 0, shown as a percentage, and not cells of a pattern
        CHECK (ug::idx::macro (1) == 374 && ug::idx::macro (8) == 381 && ug::isMacroParameter (374) && ug::isMacroParameter (381) && ! ug::isMacroParameter (373) && ! ug::isMacroParameter (382) && ug::idx::puckX == 382 && ug::idx::puckY == 383 && ug::isPuckParameter (382) && ug::isPuckParameter (383) && ! ug::isPuckParameter (381) && ! ug::isPuckParameter (384));
        CHECK (ug::idx::animatorOn == 384 && ug::isAnimatorParameter (384) && ! ug::isAnimatorParameter (383) && ug::parameterName (384) == "Animator" && ug::defaultValue (384) == 0.0f && ug::isBoolParameter (384)
               && ug::formatParameterValue (384, 1.0f) == "On" && ug::formatParameterValue (384, 0.0f) == "Off" && ! ug::isMacroParameter (384) && ! ug::isCellParameter (384) && proc.apvts.getParameter (ug::paramId (384))->isAutomatable());
        CHECK (ug::parameterName (ug::idx::puckX) == "Morph X" && ug::parameterName (ug::idx::puckY) == "Morph Y" && ug::defaultValue (ug::idx::puckY) == 0.0f && ug::formatParameterValue (ug::idx::puckX, 0.25f) == "25 %"
               && ! ug::isCellParameter (383) && ! ug::isBoolParameter (382) && proc.apvts.getParameter (ug::paramId (ug::idx::puckX))->isAutomatable());
        CHECK (! ug::isCellParameter (374) && ! ug::isPatternParameter (381) && ! ug::isBoolParameter (377) && ! ug::isLegacyPatternParameter (374));
        CHECK (ug::parameterName (ug::idx::macro (1)) == "Macro 1" && ug::parameterName (ug::idx::macro (8)) == "Macro 8");
        CHECK (ug::defaultValue (ug::idx::macro (3)) == 0.0f && ug::formatParameterValue (ug::idx::macro (3), 0.5f) == "50 %");
        CHECK (proc.apvts.getParameter (ug::paramId (ug::idx::macro (5)))->isAutomatable() && proc.apvts.getParameter (ug::paramId (ug::idx::macro (5)))->getValue() == 0.0f);

        const auto automatable = [&proc] (int index) { return proc.apvts.getParameter (ug::paramId (index))->isAutomatable(); };
        CHECK (automatable (ug::idx::stepSize) && automatable (ug::idx::lengthMode) && automatable (ug::idx::activePattern));
        CHECK (! automatable (ug::idx::patternStep (1, 1)) && ! automatable (ug::idx::patternTie (4, 32)) && ! automatable (5));   // cells and the original's are not listed for automation

        bool boolCells = true;
        for (int i = ug::kFirstCellParam; i < ug::kFirstMacroParam; ++i)
            boolCells = boolCells && ug::isBoolParameter (i) && ug::isPatternParameter (i);
        CHECK (boolCells && ug::isPatternParameter (ug::idx::stepSize) && ug::isPatternParameter (ug::idx::barFit) && ! ug::isPatternParameter (ug::idx::attack));
    }

    // The sequencer in a host: one block is processed with its last sample in the middle of step `s` of a cycle that starts at
    // `cycleStart` (quarter notes) and has `steps` steps in `cycleQuarters`. Returns the step the plug-in reports.
    struct Setup { ug::StepSize size = ug::StepSize::sixteenth; ug::StepFeel feel = ug::StepFeel::straight; bool free = false; int length = 16; bool shorten = false; int num = 4, den = 4; };
    const auto configure = [] (UltraGateAudioProcessor& proc, FakePlayHead& playHead, const Setup& s)
    {
        setParam (proc, ug::idx::stepSize, ug::encodeStepSize (s.size));
        setParam (proc, ug::idx::stepFeel, ug::encodeStepFeel (s.feel));
        setParam (proc, ug::idx::lengthMode, s.free ? 1.0f : 0.0f);
        setParam (proc, ug::idx::patternLength, ug::encodePatternLength (s.length));
        setParam (proc, ug::idx::barFit, s.shorten ? 1.0f : 0.0f);
        playHead.numerator = s.num;
        playHead.denominator = s.den;
        proc.setPlayHead (&playHead);
    };
    const auto blockAt = [] (UltraGateAudioProcessor& proc, FakePlayHead& playHead, double ppq)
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
    const auto quartersPerBlockTail = (kBlock - 1) / (kSampleRate * 2.0);   // 120 BPM: 2 quarter notes per second
    const auto stepInMiddle = [&] (UltraGateAudioProcessor& proc, FakePlayHead& playHead, double cycleStart, double cycleQuarters, int steps, int s)
    {
        const double centre = cycleStart + (static_cast<double> (s) - 0.5) / static_cast<double> (steps) * cycleQuarters;
        return blockAt (proc, playHead, centre - quartersPerBlockTail);
    };
    const auto stepsFollowLayout = [&] (const Setup& setup, int expectedSteps, double cycleQuarters, double cycleStart)
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        configure (proc, playHead, setup);

        bool ok = true;
        for (const int s : { 1, 2, expectedSteps / 2 + 1, expectedSteps })
        {
            const int found = s == 1 ? blockAt (proc, playHead, cycleStart) : stepInMiddle (proc, playHead, cycleStart, cycleQuarters, expectedSteps, s);
            ok = ok && found == s;
        }
        return ok && proc.patternSteps.load() == expectedSteps;
    };

    CHECK (stepsFollowLayout ({ S::thirtySecond }, 32, 4.0, 8.0));                                                   // 4/4 at 1/32: 32 steps
    CHECK (stepsFollowLayout ({ S::sixteenth, F::triplet }, 24, 4.0, 8.0));                                          // sixteenth triplets: 24
    CHECK (stepsFollowLayout ({ S::eighth, F::straight, false, 16, false, 7, 8 }, 7, 3.5, 7.0));                     // 7/8 at 1/8: one step to a beat
    CHECK (stepsFollowLayout ({ S::quarter, F::straight, false, 16, false, 5, 4 }, 5, 5.0, 10.0));                   // 5/4 at 1/4

    // a shortened bar: the dotted sixteenths of 4/4 are 0.375 quarters long, 10.67 to the bar, so the 11th step is cut at the bar line
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        configure (proc, playHead, { S::sixteenth, F::dotted, false, 16, true });
        CHECK (blockAt (proc, playHead, 8.0 + 3.8) == 11 && proc.patternSteps.load() == 11);   // the last step reaches the bar line
        CHECK (blockAt (proc, playHead, 8.0 + 4.0) == 1);
    }

    // whole steps: a bar of 10.67 dotted sixteenths has 10 steps and a silent end
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        configure (proc, playHead, { S::sixteenth, F::dotted, false, 16, false });
        CHECK (stepInMiddle (proc, playHead, 8.0, 0.375 * 10, 10, 10) == 10);
        CHECK (blockAt (proc, playHead, 8.0 + 3.9) == 0 && blockAt (proc, playHead, 8.0 + 4.0) == 1);   // silent, then the next bar starts
    }

    // a bar that needs more than 32 steps plays the first 32 and is silent for the rest
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        configure (proc, playHead, { S::sixtyFourth });
        CHECK (stepInMiddle (proc, playHead, 8.0, 2.0, 32, 32) == 32 && proc.patternSteps.load() == 32);
        CHECK (blockAt (proc, playHead, 8.0 + 3.0) == 0 && blockAt (proc, playHead, 8.0 + 4.0) == 1);
    }

    // FREE: a length of its own, counted from the start of the project whatever the bars are
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        configure (proc, playHead, { S::sixteenth, F::straight, true, 12, false, 7, 8 });                        // 12 sixteenths: 3 quarter notes, in a 3.5 quarter bar
        bool ok = blockAt (proc, playHead, 12.0) == 1 && blockAt (proc, playHead, 15.0) == 1 && blockAt (proc, playHead, 18.0) == 1;   // every 3 quarters
        ok = ok && stepInMiddle (proc, playHead, 12.0, 3.0, 12, 5) == 5 && stepInMiddle (proc, playHead, 15.0, 3.0, 12, 12) == 12;
        CHECK (ok && proc.patternSteps.load() == 12);

        // a loop or a locate lands on the same step: the position is all there is to it
        CHECK (stepInMiddle (proc, playHead, 0.0, 3.0, 12, 5) == 5 && stepInMiddle (proc, playHead, 300.0, 3.0, 12, 5) == 5);

        // the length 1 is a single step that repeats; the longest is 32
        configure (proc, playHead, { S::sixteenth, F::straight, true, 1, false });
        CHECK (stepInMiddle (proc, playHead, 4.0, 0.25, 1, 1) == 1 && proc.patternSteps.load() == 1);
        configure (proc, playHead, { S::thirtySecond, F::straight, true, 32, false });
        CHECK (stepInMiddle (proc, playHead, 8.0, 4.0, 32, 20) == 20 && proc.patternSteps.load() == 32);
    }

    // a loop or a jump: the step that is current plays again, and a pattern chain starts over at its first pattern at the next cycle
    {
        const auto patternAtBar3 = [&] (bool jump)
        {
            UltraGateAudioProcessor proc;
            proc.prepareToPlay (kSampleRate, kBlock);
            FakePlayHead playHead;
            configure (proc, playHead, {});
            setParam (proc, ug::idx::patternMode, 0.75f);                                                       // 1 > 4: the chain
            for (int p = 1; p <= ug::kNumPatterns; ++p)
                setParam (proc, ug::idx::patternStep (p, 1), 1.0f);

            double ppq = 0.0;
            const double perBlock = kBlock * 2.0 / kSampleRate;                                                 // 120 BPM: two quarter notes a second
            for (; ppq < 6.5; ppq += perBlock)                                                                  // bars 1 and 2: patterns 1 and 2
                blockAt (proc, playHead, ppq);

            if (jump)
                ppq = 1.0;                                                                                      // a loop back into the first bar

            for (const double end = jump ? 4.5 : 10.5; ppq < end; ppq += perBlock)                              // across the next bar line
                blockAt (proc, playHead, ppq);
            return proc.getLivePattern().load();
        };

        CHECK (patternAtBar3 (false) == 3);       // the chain just goes on: 2 -> 3 at the bar line of ppq 8
        CHECK (patternAtBar3 (true) == 1);        // started over: the first pattern of the chain at the next bar line (ppq 4)
    }
}

// ---- the original's patterns are converted when a preset or session is read (0.31.0) --------------------------------------------
void testLegacyPatternConversion (const TestEnv&)
{
    const auto near = [] (double a, double b) { return std::abs (a - b) < 1.0e-6; };

    // a set of values in the original format: pattern 3 is active, its live steps 2 and 5 and tie 3; pattern 1 has stored steps 1 and 16
    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);
    ug::setLegacyDefaults (values);
    for (int n = 1; n <= ug::kNumSteps; ++n)
    {
        values[static_cast<size_t> (ug::idx::step (n))] = (n == 2 || n == 5) ? 1.0f : 0.0f;
        values[static_cast<size_t> (ug::idx::tie (n))] = n == 3 ? 1.0f : 0.0f;
    }
    values[ug::idx::activePattern] = 0.3f;
    values[ug::idx::savedSteps (1)] = static_cast<float> ((1u << 0) | (1u << 15)) / 100000.0f;
    values[ug::idx::savedSteps (2)] = static_cast<float> (1u << 7) / 100000.0f;
    values[ug::idx::savedTies (2)] = static_cast<float> (1u << 8) / 100000.0f;
    values[ug::idx::savedSteps (3)] = 0.5f;                                                   // the stored copy of the active pattern is stale: the live steps win
    values[ug::idx::savedSteps (4)] = 0.0f;
    values[ug::idx::doubleSpeed] = 0.0f;
    ug::convertLegacyPatterns (values);

    const auto on = [&values] (int index) { return values[static_cast<size_t> (index)] > 0.5f; };
    CHECK (on (ug::idx::patternStep (1, 1)) && on (ug::idx::patternStep (1, 16)) && ! on (ug::idx::patternStep (1, 2)) && ! on (ug::idx::patternStep (1, 17)));
    CHECK (on (ug::idx::patternStep (2, 8)) && on (ug::idx::patternTie (2, 9)) && ! on (ug::idx::patternStep (2, 1)));
    CHECK (on (ug::idx::patternStep (3, 2)) && on (ug::idx::patternStep (3, 5)) && on (ug::idx::patternTie (3, 3)) && ! on (ug::idx::patternStep (3, 1)));
    CHECK (! on (ug::idx::patternStep (4, 1)) && ! on (ug::idx::patternTie (4, 16)));
    CHECK (ug::decodeStepSize (values[ug::idx::stepSize]) == ug::StepSize::sixteenth && values[ug::idx::lengthMode] == 0.0f);
    CHECK (ug::decodePatternLength (values[ug::idx::patternLength]) == 16 && values[ug::idx::barFit] == 0.0f);
    bool cleared = true;
    for (int i = 0; i < ug::kNumLegacyParams; ++i)
        cleared = cleared && (! ug::isLegacyPatternParameter (i) || values[static_cast<size_t> (i)] == 0.0f);
    CHECK (cleared && near (values[ug::idx::activePattern], 0.3));                             // the original's parameters are cleared, the active pattern stays

    // 2x speed: sixteen 1/32 steps, from the start of the project
    values[ug::idx::doubleSpeed] = 1.0f;
    ug::convertLegacyPatterns (values);
    CHECK (ug::decodeStepSize (values[ug::idx::stepSize]) == ug::StepSize::thirtySecond && values[ug::idx::lengthMode] == 1.0f);
    CHECK (ug::decodePatternLength (values[ug::idx::patternLength]) == 16 && values[ug::idx::doubleSpeed] == 0.0f);

    // a preset file of the original: version 1 JSON is converted when it is read, 2x speed included
    {
        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getChildFile ("ultragate_original_" + uniqueSuffix() + ".ugpreset");
        file.replaceWithText ("{ \"format\": \"ultragate-preset\", \"version\": 1, \"id\": \"x\", \"params\": { \"p001\": 0, \"p002\": 1, \"p041\": 0.2, "
                              "\"p033\": 0.00032, \"p054\": 1, \"p045\": 0.5 } }");
        ug::PresetValues read {};
        CHECK (ug::PresetLibrary::readFile (file, &read, nullptr));
        CHECK (read[ug::idx::patternStep (2, 9)] == 0.0f && read[ug::idx::patternStep (2, 6)] == 1.0f);   // pattern 2 is active: its live steps (p002 on; the rest of the live steps default on)
        CHECK (read[ug::idx::patternStep (2, 1)] == 0.0f && read[ug::idx::patternStep (2, 2)] == 1.0f);
        CHECK (read[ug::idx::patternStep (1, 6)] == 1.0f && read[ug::idx::patternStep (1, 10)] == 0.0f);   // pattern 1: the mask 32 = step 6
        CHECK (ug::decodeStepSize (read[ug::idx::stepSize]) == ug::StepSize::thirtySecond && read[ug::idx::lengthMode] == 1.0f && near (read[45], 0.5));
        file.deleteFile();
    }

    // a session of the original: its state has no pattern format, and its patterns are in the original parameters
    {
        UltraGateAudioProcessor original;
        setParam (original, ug::idx::activePattern, 0.2f);
        for (int n = 1; n <= ug::kNumSteps; ++n)
        {
            setParam (original, ug::idx::step (n), n == 3 || n == 4 ? 1.0f : 0.0f);
            setParam (original, ug::idx::tie (n), n == 4 ? 1.0f : 0.0f);
        }
        setParam (original, ug::idx::savedSteps (4), static_cast<float> (1u << 10) / 100000.0f);
        setParam (original, ug::idx::doubleSpeed, 1.0f);
        setParam (original, ug::idx::gateGain, 0.37f);

        juce::MemoryBlock state;
        original.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
        CHECK (xml != nullptr && xml->hasAttribute ("patternFormat"));                           // sessions of this version say so
        xml->removeAttribute ("patternFormat");                                                  // what a session of the original looks like
        juce::MemoryBlock legacyState;
        juce::AudioProcessor::copyXmlToBinary (*xml, legacyState);

        UltraGateAudioProcessor restored;
        restored.setStateInformation (legacyState.getData(), static_cast<int> (legacyState.getSize()));
        const auto cell = [&restored] (int pattern, bool tie, int n)
        {
            return getParam (restored, tie ? ug::idx::patternTie (pattern, n) : ug::idx::patternStep (pattern, n)) > 0.5f;
        };
        CHECK (cell (2, false, 3) && cell (2, false, 4) && ! cell (2, false, 5) && cell (2, true, 4) && ! cell (2, true, 3));
        CHECK (cell (4, false, 11) && ! cell (4, false, 3) && ! cell (1, false, 3));
        CHECK (std::abs (getParam (restored, ug::idx::gateGain) - 0.37f) < 1.0e-5f);
        CHECK (ug::decodeStepSize (getParam (restored, ug::idx::stepSize)) == ug::StepSize::thirtySecond && getParam (restored, ug::idx::lengthMode) == 1.0f);
        CHECK (getParam (restored, 3) == 0.0f && getParam (restored, ug::idx::doubleSpeed) == 0.0f && getParam (restored, ug::idx::savedSteps (4)) == 0.0f);

        // and it plays them: the sequencer was given the converted patterns
        restored.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        restored.setPlayHead (&playHead);
        allFxOff (restored);
        const auto r = run (restored, playHead, 0.0, 2.0);
        CHECK (r.allFinite && r.maxAbs > 0.01f && restored.getLivePattern().load() == 2);

        // a session of this version comes back as it was, and is not converted again
        juce::MemoryBlock again;
        restored.getStateInformation (again);
        UltraGateAudioProcessor second;
        second.setStateInformation (again.getData(), static_cast<int> (again.getSize()));
        CHECK (getParam (second, ug::idx::patternStep (2, 3)) > 0.5f && getParam (second, ug::idx::patternStep (4, 11)) > 0.5f && getParam (second, ug::idx::lengthMode) == 1.0f);
    }

    // switching patterns by AUTO or MIDI never makes a program "modified": the patterns are not copied about any more
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        proc.setPlayHead (&playHead);
        setParam (proc, ug::idx::patternMode, 0.75f);                                             // 1 > 4
        CHECK (proc.savePreset ({ "Chain", "Chained" }) && ! proc.isProgramModified());
        run (proc, playHead, 0.0, 16.0);
        settle();   // the timer mirrors the switch to the parameters
        CHECK (proc.getLivePattern().load() != 1 || getParam (proc, ug::idx::activePattern) > 0.0f);   // it did switch
        CHECK (! proc.isProgramModified());
    }
}

// ---- changing the timing re-samples the patterns (0.31.0) --------------------------------------------------------------------------
void testTimingResamplesPatterns (const TestEnv&)
{
    // the re-sampling itself: every step moves to where it was in time
    {
        ug::PresetValues values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = 0.0f;

        for (const int n : { 1, 3, 4, 9 })
            values[static_cast<size_t> (ug::idx::patternStep (2, n))] = 1.0f;
        values[static_cast<size_t> (ug::idx::patternTie (2, 4))] = 1.0f;
        values[static_cast<size_t> (ug::idx::patternStep (4, 16))] = 1.0f;

        auto finer = values;
        ug::resamplePatterns (finer, 2.0, 32);                                                    // 1/16 to 1/32: every step takes twice the room
        const auto on = [] (const ug::PresetValues& v, int p, bool tie, int n) { return v[static_cast<size_t> (tie ? ug::idx::patternTie (p, n) : ug::idx::patternStep (p, n))] > 0.5f; };
        CHECK (on (finer, 2, false, 1) && on (finer, 2, false, 5) && on (finer, 2, false, 7) && on (finer, 2, false, 17) && on (finer, 2, true, 7));
        CHECK (! on (finer, 2, false, 2) && ! on (finer, 2, false, 3) && on (finer, 4, false, 31) && ! on (finer, 4, false, 16));

        auto coarser = finer;
        ug::resamplePatterns (coarser, 0.5, 16);                                                  // and back: nothing lost
        CHECK (coarser == values);

        auto shorter = values;
        ug::resamplePatterns (shorter, 0.5, 8);                                                   // half the length: steps past the new end are dropped, the rest move
        CHECK (on (shorter, 2, false, 1) && on (shorter, 2, false, 2) && on (shorter, 2, false, 5) && ! on (shorter, 4, false, 8));
        CHECK (on (shorter, 2, true, 3));                                                          // (the tie of step 4, at 1.5, goes to 3)

        auto merged = values;
        ug::resamplePatterns (merged, 0.25, 8);                                                   // steps 1, 3, 4 meet on one: a tie is kept
        CHECK (on (merged, 2, false, 1) && on (merged, 2, true, 2) && on (merged, 2, false, 3));
    }

    // in the plug-in: one undo step, the rhythm stays where it was in time
    {
        UltraGateAudioProcessor proc;
        FakePlayHead playHead;                                                                    // 4/4 as the footer shows it, from a block
        proc.prepareToPlay (kSampleRate, kBlock);
        proc.setPlayHead (&playHead);
        run (proc, playHead, 0.0, 0.5);

        const auto on = [&proc] (int p, bool tie, int n) { return getParam (proc, tie ? ug::idx::patternTie (p, n) : ug::idx::patternStep (p, n)) > 0.5f; };
        CHECK (on (1, false, 1) && ! on (1, false, 4) && on (1, false, 6));                      // the factory pattern, 16 steps at 1/16
        proc.undoHistory.clear();

        UltraGateAudioProcessor::TimingChange change;
        change.size = ug::StepSize::thirtySecond;
        CHECK (proc.changePatternTiming (change));
        CHECK (ug::decodeStepSize (getParam (proc, ug::idx::stepSize)) == ug::StepSize::thirtySecond && getParam (proc, ug::idx::lengthMode) == 0.0f);
        CHECK (proc.currentLayout().steps == 32 && proc.currentLayout().exactFit);                // AUTO: the bar now holds 32 steps
        CHECK (on (1, false, 1) && on (1, false, 11) && ! on (1, false, 2) && ! on (1, false, 7) && on (1, false, 13));   // 6 -> 11, 7 -> 13, step 4 was off
        CHECK (proc.undoHistory.getUndoNames().size() == 1 && proc.undoHistory.getUndoNames()[0].startsWith ("Timing: step size 1/32"));
        CHECK (! proc.changePatternTiming (change));                                              // already so: nothing happens

        CHECK (proc.undoHistory.undo());
        CHECK (ug::decodeStepSize (getParam (proc, ug::idx::stepSize)) == ug::StepSize::sixteenth && on (1, false, 7) && on (1, false, 6) && ! on (1, false, 16));
        CHECK (proc.undoHistory.redo() && on (1, false, 11));

        // FREE starts at the length AUTO had, and keeps the pattern
        UltraGateAudioProcessor::TimingChange toFree;
        toFree.freeLength = true;
        CHECK (proc.changePatternTiming (toFree) && getParam (proc, ug::idx::lengthMode) == 1.0f);
        CHECK (ug::decodePatternLength (getParam (proc, ug::idx::patternLength)) == 32 && on (1, false, 11));

        // a new FREE length spreads the steps over it; a new step size takes the length with it so the pattern keeps its duration
        UltraGateAudioProcessor::TimingChange shorter;
        shorter.length = 16;
        CHECK (proc.changePatternTiming (shorter) && ug::decodePatternLength (getParam (proc, ug::idx::patternLength)) == 16);
        CHECK (on (1, false, 6) && on (1, false, 7) && on (1, false, 11) && ! on (1, false, 12));   // the 16 steps of the start again

        UltraGateAudioProcessor::TimingChange coarser;
        coarser.size = ug::StepSize::sixteenth;
        CHECK (proc.changePatternTiming (coarser) && ug::decodePatternLength (getParam (proc, ug::idx::patternLength)) == 8);   // 16 steps of 1/32 = 8 of 1/16
        CHECK (on (1, false, 1) && on (1, false, 4) && ! on (1, false, 3));                      // 16 steps of 1/32 as 8 of 1/16: steps at half positions round up

        // bar fit and feel only change a setting
        UltraGateAudioProcessor::TimingChange fit;
        fit.shortenLast = true;
        fit.feel = ug::StepFeel::triplet;
        CHECK (proc.changePatternTiming (fit) && getParam (proc, ug::idx::barFit) == 1.0f && ug::decodeStepFeel (getParam (proc, ug::idx::stepFeel)) == ug::StepFeel::triplet);
    }
}

// ---- presets of the original format: the flag, converted when loaded, and saving them in the new format (0.32.0) --------------------
void testLegacyFormatPresets (const TestEnv&)
{
    using Lib = ug::PresetLibrary;
    const auto root = Lib::getFolder();
    const auto oldBank = root.getChildFile ("OldBank");
    oldBank.createDirectory();

    // three presets as 0.30 and before wrote them: version 1, the live steps of the active pattern, 16-bit masks for the others
    const auto writeOld = [&oldBank] (const juce::String& name, const juce::String& params)
    {
        oldBank.getChildFile (name + ".ugpreset")
               .replaceWithText ("{ \"format\": \"ultragate-preset\", \"version\": 1, \"id\": \"old-" + name + "\", \"name\": \"" + name + "\", "
                                 "\"metadata\": { \"author\": \"A\", \"category\": \"Drums\", \"tags\": [\"x\"], \"description\": \"d\" }, \"params\": { " + params + " } }");
    };
    writeOld ("One", "\"p001\": 1, \"p002\": 0, \"p003\": 0, \"p041\": 0.1, \"p045\": 0.4");
    writeOld ("Two", "\"p001\": 0, \"p002\": 1, \"p041\": 0.2, \"p054\": 1, \"p045\": 0.6");
    writeOld ("Three", "\"p041\": 0.1, \"p045\": 0.7");

    const auto original = oldBank.getChildFile ("One.ugpreset").loadFileAsString();
    ug::PresetInfo info;
    CHECK (Lib::load ({ "OldBank", "One" }, info) && info.legacy && info.values[ug::idx::patternStep (1, 1)] == 1.0f && info.values[ug::idx::patternStep (1, 2)] == 0.0f);
    CHECK (info.values[1] == 0.0f && std::abs (info.values[45] - 0.4f) < 1.0e-6f);              // converted: the original's parameters are cleared
    const auto scanned = Lib::scanBank ("OldBank");
    CHECK (scanned.has_value() && scanned->presets.size() == 3);
    bool allOld = scanned.has_value();
    for (const auto& preset : scanned->presets)
        allOld = allOld && preset.legacy;
    CHECK (allOld);

    // a preset saved by this version, and a bundle or XML of the original
    ug::PresetValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);
    CHECK (Lib::save ({ "OldBank", "Fresh" }, values) && Lib::load ({ "OldBank", "Fresh" }, info) && ! info.legacy);

    // the marker: a file of this version says formatVersion 2 (next to version, which 0.31 and 0.32 read); the original's has none
    {
        const auto text = oldBank.getChildFile ("Fresh.ugpreset").loadFileAsString();
        CHECK (text.contains ("\"formatVersion\": 2") && text.contains ("\"version\": 2"));
        CHECK (info.formatVersion == 2 && ! original.contains ("formatVersion") && scanned->presets[0].formatVersion == 1);

        int found = 0;
        CHECK (Lib::readFile (oldBank.getChildFile ("Fresh.ugpreset"), nullptr, nullptr, nullptr, &found) && found == 2);
        CHECK (Lib::readFile (oldBank.getChildFile ("One.ugpreset"), nullptr, nullptr, nullptr, &found) && found == 1);

        // a file of 0.31 or 0.32 (only `version`: 2) is the new format, and a marker newer than this version is not read
        const auto middle = oldBank.getChildFile ("Middle.ugpreset");
        middle.replaceWithText ("{ \"format\": \"ultragate-preset\", \"version\": 2, \"name\": \"Middle\", \"params\": {} }");
        CHECK (Lib::readFile (middle, nullptr, nullptr, nullptr, &found) && found == 2);
        middle.replaceWithText ("{ \"format\": \"ultragate-preset\", \"version\": 2, \"formatVersion\": 3, \"name\": \"Middle\", \"params\": {} }");
        CHECK (! Lib::readFile (middle, nullptr, nullptr, nullptr, &found));
        middle.deleteFile();
    }

    CHECK (Lib::remove ({ "OldBank", "Fresh" }));

    Lib::Bundle bundle;
    CHECK (Lib::parseBundle ("{ \"format\": \"ultragate-bank\", \"version\": 1, \"bankMetadata\": { \"name\": \"B1\" }, \"presets\": [ { \"name\": \"P\", \"params\": {} } ] }", bundle)
           && bundle.presets.size() == 1 && bundle.presets[0].legacy);
    CHECK (Lib::parseBundle ("{ \"format\": \"ultragate-bank\", \"version\": 2, \"bankMetadata\": { \"name\": \"B2\" }, \"presets\": [ { \"name\": \"P\", \"params\": {} } ] }", bundle)
           && bundle.presets.size() == 1 && ! bundle.presets[0].legacy);
    const auto xmlFile = oldBank.getChildFile ("Xml.ugpreset");
    xmlFile.replaceWithText ("<UltraGatePreset version=\"1\"><Param id=\"p045\" value=\"0.2\"/></UltraGatePreset>");
    bool xmlOriginal = false;
    CHECK (Lib::readFile (xmlFile, nullptr, nullptr, &xmlOriginal) && xmlOriginal);
    xmlFile.deleteFile();

    // one preset in the new format: a copy next to it, the original untouched, with its own id and the same notes
    const auto copy = Lib::saveAsNewFormat ({ "OldBank", "One" });
    CHECK (copy.has_value() && *copy == (ug::PresetRef { "OldBank", "One (new format)" }));
    CHECK (oldBank.getChildFile ("One.ugpreset").loadFileAsString() == original);
    ug::PresetInfo converted;
    CHECK (Lib::load ({ "OldBank", "One" }, info) && info.legacy);
    // values are written with 6 digits, so they match to that precision
    const auto sameValues = [] (const auto& a, const auto& b)
    {
        for (size_t i = 0; i < a.size(); ++i)
            if (std::abs (a[i] - b[i]) > 1.0e-5)
                return false;
        return a.size() == b.size();
    };
    CHECK (Lib::load (*copy, converted) && ! converted.legacy && sameValues (converted.values, info.values));
    CHECK (converted.meta.id.isNotEmpty() && converted.meta.id != info.meta.id && converted.meta.author == "A" && converted.meta.category == "Drums"
           && converted.meta.tags == juce::StringArray ({ "x" }) && converted.meta.description == "d");
    const auto second = Lib::saveAsNewFormat ({ "OldBank", "One" });
    CHECK (second.has_value() && second->name == "One (new format) (2)");                         // a name that is taken is numbered
    CHECK (! Lib::saveAsNewFormat ({ "OldBank", "Missing" }).has_value());
    CHECK (Lib::remove (*copy) && Lib::remove (*second));

    // a whole bank: a new bank, the same order, everything in the new format, the original bank unchanged
    const auto before = Lib::scanBank ("OldBank");
    const auto newBank = Lib::saveBankAsNewFormat ("OldBank");
    CHECK (newBank == "OldBank (new format)");
    const auto after = Lib::scanBank (newBank);
    CHECK (after.has_value() && after->presets.size() == before->presets.size());
    bool sameOrderAndValues = after.has_value();
    for (size_t i = 0; sameOrderAndValues && i < before->presets.size(); ++i)
        sameOrderAndValues = after->presets[i].ref.name == before->presets[i].ref.name && ! after->presets[i].legacy
                              && sameValues (after->presets[i].values, before->presets[i].values) && after->presets[i].meta.id != before->presets[i].meta.id;
    CHECK (sameOrderAndValues);
    CHECK (Lib::scanBank ("OldBank")->presets[0].legacy && oldBank.getChildFile ("One.ugpreset").loadFileAsString() == original);
    CHECK (Lib::saveBankAsNewFormat ("OldBank") == "OldBank (new format) (2)");
    CHECK (Lib::saveBankAsNewFormat ("NoSuchBank").isEmpty());
    CHECK (Lib::createBank ("EmptyBank") && Lib::saveBankAsNewFormat ("EmptyBank").isEmpty());

    // importing a file of the original format writes the new format
    const auto share = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ultragate_old_" + uniqueSuffix());
    share.createDirectory();
    const auto oldFile = share.getChildFile ("Brought.ugpreset");
    CHECK (oldBank.getChildFile ("Two.ugpreset").copyFileTo (oldFile));
    CHECK (Lib::importFile (oldFile, "Imported old").ok && Lib::load ({ "Imported old", "Brought" }, info) && ! info.legacy);
    CHECK (info.values[ug::idx::patternStep (2, 2)] == 1.0f && ug::decodeStepSize (info.values[ug::idx::stepSize]) == ug::StepSize::thirtySecond);
    share.deleteRecursively();

    // in the plug-in: loaded, converted, and SAVE keeps the original
    {
        UltraGateAudioProcessor proc;
        CHECK (proc.loadPreset ({ "OldBank", "One" }) && proc.isActivePresetLegacy() && ! proc.isProgramModified());
        CHECK (getParam (proc, ug::idx::patternStep (1, 1)) == 1.0f && std::abs (getParam (proc, ug::idx::gateGain) - 0.4f) < 1.0e-5f);
        setParam (proc, ug::idx::gateGain, 0.9f);
        CHECK (proc.isProgramModified() && ! proc.saveActivePreset());                         // not overwritten: the editor opens SAVE AS instead
        CHECK (oldBank.getChildFile ("One.ugpreset").loadFileAsString() == original);

        const auto saved = proc.saveAsNewFormat ({ "OldBank", "Three" });                      // the update of a preset that is not loaded
        CHECK (saved.has_value() && Lib::exists (*saved) && proc.isActivePresetLegacy());      // the loaded preset is still the old one

        CHECK (proc.savePreset ({ "OldBank", "One v2" }));                                     // SAVE AS: the loaded preset is now the new one
        CHECK (! proc.isActivePresetLegacy() && proc.getActivePresetName() == "One v2" && ! proc.isProgramModified());
        setParam (proc, ug::idx::gateGain, 0.8f);
        CHECK (proc.saveActivePreset() && Lib::load ({ "OldBank", "One v2" }, info) && ! info.legacy);   // and SAVE updates it as usual
        CHECK (proc.loadPreset ({ "Starter", "Tight Chop" }) && ! proc.isActivePresetLegacy());
    }

    // a legacy preset has its 16 steps in a time signature other than 4/4: it becomes FREE, once the signature is known
    {
        const auto lengthAfterLoad = [&] (int numerator, int denominator, const ug::PresetRef& preset)
        {
            UltraGateAudioProcessor proc;
            proc.setUsesInternalClock (true);
            proc.prepareToPlay (kSampleRate, kBlock);
            proc.setClockSignature (numerator, denominator);
            CHECK (proc.loadPreset (preset));

            juce::AudioBuffer<float> buffer (2, kBlock);
            juce::MidiBuffer midi;
            buffer.clear();
            proc.processBlock (buffer, midi);                                                   // the footer now knows the signature
            settle();                                                                           // the timer settles it

            struct Result { bool free; int steps; bool modified; };
            return Result { getParam (proc, ug::idx::lengthMode) > 0.5f, proc.currentLayout().steps, proc.isProgramModified() };
        };

        auto result = lengthAfterLoad (4, 4, { "OldBank", "One" });
        CHECK (! result.free && result.steps == 16 && ! result.modified);                       // 4/4: AUTO is the same thing
        result = lengthAfterLoad (3, 4, { "OldBank", "One" });
        CHECK (result.free && result.steps == 16 && ! result.modified);                         // 3/4: 16 steps, not 12
        result = lengthAfterLoad (7, 8, { "OldBank", "Two" });
        CHECK (result.free && result.steps == 16 && ! result.modified);                         // (2x speed was FREE already)
        CHECK (Lib::saveAsNewFormat ({ "OldBank", "One" }).has_value());                         // a preset of the new format follows the bar
        result = lengthAfterLoad (3, 4, { "OldBank", "One (new format)" });
        CHECK (! result.free && result.steps == 12 && ! result.modified);

        // a session of the original, in 3/4
        UltraGateAudioProcessor originalSession;
        setParam (originalSession, ug::idx::step (3), 1.0f);
        juce::MemoryBlock state;
        originalSession.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), static_cast<int> (state.getSize()));
        xml->removeAttribute ("patternFormat");
        juce::MemoryBlock oldState;
        juce::AudioProcessor::copyXmlToBinary (*xml, oldState);

        UltraGateAudioProcessor restored;
        restored.setUsesInternalClock (true);
        restored.prepareToPlay (kSampleRate, kBlock);
        restored.setClockSignature (3, 4);
        restored.setStateInformation (oldState.getData(), static_cast<int> (oldState.getSize()));
        juce::AudioBuffer<float> buffer (2, kBlock);
        juce::MidiBuffer midi;
        buffer.clear();
        restored.processBlock (buffer, midi);
        eventually ([&]
        {
            CHECK (getParam (restored, ug::idx::lengthMode) > 0.5f && restored.currentLayout().steps == 16);
        });
        restored.setClockSignature (4, 4);
    }

    for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
        if (dir.getFileName() != "Starter")
            dir.deleteRecursively();
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false))
        file.deleteFile();
    ug::Settings::setTransport ({});
}

} // namespace

void runPatternTimingTests (const TestEnv& env)
{
    testStepSizesAndLengths (env);
    testLegacyPatternConversion (env);
    testTimingResamplesPatterns (env);
    testLegacyFormatPresets (env);
}
} // namespace ugtest

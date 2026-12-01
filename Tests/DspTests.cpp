// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- parameter smoothing (4.2) ---------------------------------------------------------------------------------------------
void testParameterSmoothing (const TestEnv&)
{
    const double rate = 48000.0;
    ug::BlockTiming timing;
    timing.sampleRate = rate;

    const auto run = [&timing] (ug::ChannelChain& chain, const ug::ChainParams& params, int samples, int block)
    {
        float l = 0.0f, r = 0.0f;
        for (int done = 0; done < samples; done += block)
        {
            chain.beginBlock (params, timing);
            for (int i = 0; i < std::min (block, samples - done); ++i)
                chain.process (0.25f, 0.25f, false, l, r);
        }
    };

    ug::ChainParams a, b;
    a.delayMode = b.delayMode = 1.0f;                                  // free: the delay time is in seconds
    a.delayTime = 0.1f;      b.delayTime = 0.2f;
    a.filterCutoff = 0.2f;   b.filterCutoff = 0.8f;
    a.eqDrive = 0.0f;        b.eqDrive = 0.6f;
    a.modDepth = 0.1f;       b.modDepth = 0.9f;
    a.delayFeedback = 0.1f;  b.delayFeedback = 0.7f;

    // the settings move towards a new value with the time constants (15 ms; 40 ms for the delay time), whatever the block size
    std::array<float, 3> reachedCutoff {}, reachedDelay {};
    int index = 0;
    for (const int block : { 1, 64, 1000 })
    {
        ug::ChannelChain chain;
        chain.prepare (rate);
        run (chain, a, 4800, block);
        CHECK (chain.currentParams().filterCutoff == 0.2f && std::abs (chain.currentDelaySamples() - 4800.0f) < 0.01f);   // the start is not glided to

        run (chain, b, 720, block);                                    // 15 ms: 63 % of the way
        const float cutoff = chain.currentParams().filterCutoff;
        CHECK (cutoff > 0.2f + 0.6f * 0.60f && cutoff < 0.2f + 0.6f * 0.665f);
        CHECK (chain.currentParams().eqDrive > 0.6f * 0.60f && chain.currentParams().eqDrive < 0.6f * 0.665f);
        CHECK (chain.currentParams().modDepth > 0.1f + 0.8f * 0.60f && chain.currentParams().delayFeedback > 0.1f + 0.6f * 0.60f);
        CHECK (chain.currentDelaySamples() > 4800.0f && chain.currentDelaySamples() < 4800.0f + 4800.0f * 0.4f);       // the delay is slower
        reachedCutoff[static_cast<size_t> (index)] = cutoff;

        run (chain, b, 1200, block);                                   // 40 ms from the start of the change
        reachedDelay[static_cast<size_t> (index)] = chain.currentDelaySamples();
        CHECK (reachedDelay[static_cast<size_t> (index)] > 4800.0f + 4800.0f * 0.60f
                && reachedDelay[static_cast<size_t> (index)] < 4800.0f + 4800.0f * 0.665f);                         // 1920 samples = one time constant of 40 ms

        run (chain, b, 24000, block);                                  // half a second later it has arrived
        CHECK (std::abs (chain.currentParams().filterCutoff - 0.8f) < 1.0e-3f);
        CHECK (std::abs (chain.currentDelaySamples() - 9600.0f) < 1.0f);
        ++index;
    }
    CHECK (std::abs (reachedCutoff[0] - reachedCutoff[1]) < 1.0e-4f && std::abs (reachedCutoff[1] - reachedCutoff[2]) < 1.0e-4f);   // block size does not matter
    CHECK (std::abs (reachedDelay[0] - reachedDelay[2]) < 0.5f);

    {   // on / off and type choices still change at once; a reset starts from the settings, not a glide
        ug::ChannelChain chain;
        chain.prepare (rate);
        run (chain, a, 480, 64);
        auto switched = b;
        switched.filterOn = true;
        switched.modType = 0.5f;
        chain.beginBlock (switched, timing);
        CHECK (chain.currentParams().filterOn && chain.currentParams().modType == 0.5f);
        CHECK (chain.currentParams().filterCutoff == a.filterCutoff);  // the knob value has not started to move yet

        chain.reset();
        chain.beginBlock (b, timing);
        CHECK (chain.currentParams().filterCutoff == b.filterCutoff && std::abs (chain.currentDelaySamples() - 9600.0f) < 0.01f);
    }

    // a delay time change glides the read position (a pitch bend) instead of jumping: no jump in the output, and then the
    // output is the input, delayed by the new time
    {
        ug::ChannelChain chain;
        chain.prepare (rate);
        ug::ChainParams delay;
        delay.delayOn = true;
        delay.delayMode = 1.0f;
        delay.delayVolume = 1.0f;
        delay.delayFeedback = 0.0f;
        delay.chanPan = 1.0f;                                          // all of the signal to the left output
        delay.delayTime = 0.1f;

        const auto input = [rate] (int n) { return static_cast<float> (0.5 * std::sin (2.0 * 3.14159265358979 * 440.0 * n / rate)); };
        std::vector<float> out;
        int n = 0;
        const auto play = [&] (int samples)
        {
            for (int done = 0; done < samples; done += 64)
            {
                chain.beginBlock (delay, timing);
                for (int i = 0; i < 64; ++i, ++n)
                {
                    float l, r;
                    chain.process (input (n), input (n), true, l, r);
                    out.push_back (l);
                }
            }
        };

        play (24000);
        const size_t changeAt = out.size();
        delay.delayTime = 0.2f;
        play (48000);

        float biggestStep = 0.0f;
        for (size_t i = changeAt - 100; i + 1 < out.size(); ++i)
            biggestStep = std::max (biggestStep, std::abs (out[i + 1] - out[i]));
        CHECK (biggestStep < 0.15f);                                   // a sine this size has steps up to 0.03; a jump would give up to 1

        // the delay line reads before it writes, so a delay of d samples gives the input d - 1 samples ago (as it always did)
        float error = 0.0f;
        for (size_t i = out.size() - 1000; i < out.size(); ++i)
            error = std::max (error, std::abs (out[i] - input (static_cast<int> (i) - 9599)));
        CHECK (error < 2.0e-3f);
    }

    // the pan jumps when the LFO takes it over from the knob; smoothing the pan itself hides it
    {
        ug::ChannelChain chain;
        chain.prepare (rate);
        ug::ChainParams knob;
        knob.chanPan = 0.2f;
        knob.chanLfoPan = 0.0f;
        auto lfo = knob;
        lfo.chanLfoPan = 0.02f;

        float l = 0.0f, r = 0.0f, previous = 0.0f, biggest = 0.0f;
        const auto play = [&] (const ug::ChainParams& params, int samples)
        {
            chain.beginBlock (params, timing);
            for (int i = 0; i < samples; ++i)
            {
                chain.process (0.5f, 0.5f, false, l, r);
                biggest = std::max (biggest, std::abs (l - previous));
                previous = l;
            }
        };

        play (knob, 4800);
        biggest = 0.0f;
        play (lfo, 4800);
        CHECK (biggest < 0.002f && std::abs (l - 0.25f) < 0.02f);    // from 0.1 to about 0.25 in small steps
    }
}

// ---- crossfades: an effect switched on or off, a filter mode or modulation type changed (4.2) ------------------------------
void testEffectCrossfades (const TestEnv&)
{
    const double rate = 48000.0;
    ug::BlockTiming timing;
    timing.sampleRate = rate;
    const auto input = [rate] (int n) { return static_cast<float> (0.5 * std::sin (2.0 * 3.14159265358979 * 440.0 * n / rate)); };

    struct Player
    {
        ug::ChannelChain chain;
        std::vector<float> out;
        int n = 0;
    };

    const auto play = [&] (Player& player, const ug::ChainParams& params, int samples)
    {
        for (int done = 0; done < samples; done += 64)
        {
            player.chain.beginBlock (params, timing);
            for (int i = 0; i < 64; ++i, ++player.n)
            {
                float l, r;
                player.chain.process (input (player.n), input (player.n), false, l, r);
                player.out.push_back (l);
            }
        }
    };

    const auto biggestStep = [] (const std::vector<float>& out, size_t from)
    {
        float biggest = 0.0f;
        for (size_t i = from; i + 1 < out.size(); ++i)
            biggest = std::max (biggest, std::abs (out[i + 1] - out[i]));
        return biggest;
    };

    const auto rms = [] (const std::vector<float>& out, size_t from, size_t to)
    {
        double sum = 0.0;
        for (size_t i = from; i < to; ++i)
            sum += static_cast<double> (out[i]) * out[i];
        return static_cast<float> (std::sqrt (sum / static_cast<double> (to - from)));
    };

    // a sine of this size has steps up to 0.03; switching something with a level of 0.5 at once would give steps of that size
    constexpr float kNoJump = 0.1f;

    for (const int offset : { 0, 27, 55, 82 })   // the delayed signal is at a different point of its cycle each time
    {   // the delay: switched off, and on again
        Player player;
        player.chain.prepare (rate);
        ug::ChainParams on;
        on.chanPan = 1.0f;
        on.delayOn = true;
        on.delayMode = 1.0f;
        on.delayTime = 0.1f;
        on.delayVolume = 1.0f;
        on.delayFeedback = 0.0f;
        auto off = on;
        off.delayOn = false;

        play (player, on, 24000 + (offset / 64) * 64);
        for (int i = 0; i < offset % 64; ++i, ++player.n)   // a part of a block, to move the switch off the block grid
        {
            float l, r;
            player.chain.process (input (player.n), input (player.n), false, l, r);
            player.out.push_back (l);
        }
        CHECK (player.chain.stageMix (0) == 1.0f);
        const size_t firstChange = player.out.size();
        play (player, off, 4800);
        CHECK (biggestStep (player.out, firstChange - 50) < kNoJump);
        CHECK (player.chain.stageMix (0) == 0.0f);

        bool exactlyDry = true;                                       // an off stage is exactly the input again
        for (size_t i = player.out.size() - 100; i < player.out.size(); ++i)
            exactlyDry = exactlyDry && std::abs (player.out[i] - input (static_cast<int> (i))) < 1.0e-6f;
        CHECK (exactlyDry);

        const size_t secondChange = player.out.size();
        play (player, on, 4800);
        CHECK (biggestStep (player.out, secondChange - 50) < kNoJump && player.chain.stageMix (0) == 1.0f);
    }

    {   // the filter, off and on, and its mode
        Player player;
        player.chain.prepare (rate);
        ug::ChainParams lowPass;
        lowPass.chanPan = 1.0f;
        lowPass.filterOn = true;
        lowPass.filterCutoff = 0.5f;                                  // 2 kHz: passes 440 Hz as a low-pass, blocks it as a high-pass
        lowPass.filterReso = 0.0f;
        lowPass.filterLfo = 0.0f;
        lowPass.filterType = 0.2f;
        auto highPass = lowPass;
        highPass.filterType = 0.5f;
        auto bypassed = lowPass;
        bypassed.filterOn = false;

        play (player, lowPass, 12000);
        const float passed = rms (player.out, 9000, 12000);
        const size_t modeChange = player.out.size();
        play (player, highPass, 12000);
        CHECK (passed > 0.3f && rms (player.out, player.out.size() - 3000, player.out.size()) < 0.12f);
        CHECK (biggestStep (player.out, modeChange - 50) < kNoJump);   // the level fell from 0.35 to about 0.02 without a jump

        const size_t offChange = player.out.size();
        play (player, bypassed, 4800);
        CHECK (biggestStep (player.out, offChange - 50) < kNoJump && player.chain.stageMix (1) == 0.0f);
        CHECK (rms (player.out, player.out.size() - 3000, player.out.size()) > 0.3f);   // the input as it is
    }

    for (const int offset : { 0, 27, 55, 82 })
    {   // modulation: chorus to flanger (the delay line moves), flanger to phaser (another structure), and off
        Player player;
        player.chain.prepare (rate);
        ug::ChainParams chorus;
        chorus.chanPan = 1.0f;
        chorus.modOn = true;
        chorus.modType = 0.2f;
        chorus.modDepth = 0.5f;
        chorus.modRate = 0.3f;
        chorus.modWidth = 0.5f;
        auto flanger = chorus;
        flanger.modType = 0.5f;
        auto phaser = chorus;
        phaser.modType = 0.9f;
        auto off = phaser;
        off.modOn = false;

        play (player, chorus, 24000);
        for (int i = 0; i < offset % 64; ++i, ++player.n)   // a part of a block, to move the switch off the block grid
        {
            float l, r;
            player.chain.process (input (player.n), input (player.n), false, l, r);
            player.out.push_back (l);
        }
        const size_t first = player.out.size();
        play (player, flanger, 24000);
        CHECK (biggestStep (player.out, first - 50) < kNoJump);
        const size_t second = player.out.size();
        play (player, phaser, 24000);
        CHECK (biggestStep (player.out, second - 50) < kNoJump);
        const size_t third = player.out.size();
        play (player, off, 4800);
        CHECK (biggestStep (player.out, third - 50) < kNoJump && player.chain.stageMix (2) == 0.0f);
    }

    {   // the first block, and a reset, take the settings as they are
        ug::ChannelChain chain;
        chain.prepare (rate);
        ug::ChainParams all;
        all.delayOn = all.filterOn = all.modOn = all.eqOn = true;
        chain.beginBlock (all, timing);
        CHECK (chain.stageMix (0) == 1.0f && chain.stageMix (1) == 1.0f && chain.stageMix (2) == 1.0f && chain.stageMix (3) == 1.0f);

        ug::ChainParams none;
        chain.beginBlock (none, timing);
        CHECK (chain.stageMix (0) == 1.0f);                           // switched off: still on until the fade runs
        float l, r;
        chain.process (0.0f, 0.0f, false, l, r);
        CHECK (chain.stageMix (0) < 1.0f && chain.stageMix (0) > 0.9f);
        chain.reset();
        chain.beginBlock (none, timing);
        CHECK (chain.stageMix (0) == 0.0f && chain.stageMix (3) == 0.0f);
    }
}

// ---- the routing is crossfaded (Normal, Passthru, Bypass) ---------------------------------------------------------------
void testRoutingCrossfade (const TestEnv&)
{
    const double frequency = 440.0;
    constexpr int kBlockSize = 64, kSettleBlocks = 8;
    const int switchAt = kSettleBlocks * kBlockSize;                         // the sample at which the routing is changed
    // a sine that is at its peak (0.5) at that sample: with the gate closed an instant switch gives a step of that size
    const double phase0 = 3.14159265358979 / 2.0 - 2.0 * 3.14159265358979 * frequency * switchAt / kSampleRate;
    const auto input = [=] (int n) { return static_cast<float> (0.5 * std::sin (2.0 * 3.14159265358979 * frequency * n / kSampleRate + phase0)); };

    const auto routed = [&] (float from, float to, std::vector<float>& out, float& gain)
    {
        UltraGateAudioProcessor proc;
        setParam (proc, ug::idx::routing, from);                                   // set before the plug-in starts
        proc.prepareToPlay (kSampleRate, kBlockSize);
        FakePlayHead playHead;
        proc.setPlayHead (&playHead);
        allFxOff (proc);
        for (int p = 1; p <= ug::kNumPatterns; ++p)
            for (int n = 1; n <= ug::kMaxSteps; ++n)
            {
                setParam (proc, ug::idx::patternStep (p, n), 0.0f);             // an empty pattern: the gate stays closed
                setParam (proc, ug::idx::patternTie (p, n), 0.0f);
            }
        gain = 2.0f * getParam (proc, ug::idx::gateGain);

        juce::AudioBuffer<float> buffer (2, kBlockSize);
        juce::MidiBuffer midi;
        int n = 0;
        for (int block = 0; block < kSettleBlocks + 40; ++block)                  // 40 blocks after the switch: 53 ms, nine fade time constants
        {
            if (block == kSettleBlocks)
                setParam (proc, ug::idx::routing, to);

            for (int i = 0; i < kBlockSize; ++i, ++n)
            {
                buffer.setSample (0, i, input (n));
                buffer.setSample (1, i, input (n));
            }
            proc.processBlock (buffer, midi);
            for (int i = 0; i < kBlockSize; ++i)
                out.push_back (buffer.getSample (0, i));
        }
        proc.setPlayHead (nullptr);
    };

    const auto biggestStep = [] (const std::vector<float>& out, size_t from)
    {
        float biggest = 0.0f;
        for (size_t i = from; i + 1 < out.size(); ++i)
            biggest = std::max (biggest, std::abs (out[i + 1] - out[i]));
        return biggest;
    };

    const float normal = 0.0f, passthru = 0.5f, bypass = 1.0f;

    {   // Normal to Bypass: the closed gate opens (the signal times the gate gain)
        std::vector<float> out, reference;
        float gain = 0.0f;
        routed (normal, bypass, out, gain);
        routed (bypass, bypass, reference, gain);                                          // what Bypass sounds like from the start
        CHECK (gain > 0.2f);
        CHECK (std::abs (out[static_cast<size_t> (switchAt) - 2]) < 1.0e-6f);              // closed before
        CHECK (biggestStep (out, static_cast<size_t> (switchAt) - 20) < 0.1f);             // no jump to 0.5 * gain
        CHECK (std::abs (reference.back()) > 0.2f && std::abs (out.back() - reference.back()) < 1.0e-4f);   // and the same afterwards
    }

    {   // Normal to Passthru: the ungated input joins the output
        std::vector<float> out;
        float gain = 0.0f;
        routed (normal, passthru, out, gain);
        CHECK (biggestStep (out, static_cast<size_t> (switchAt) - 20) < 0.1f);
        CHECK (std::abs (out.back() - input (static_cast<int> (out.size()) - 1)) < 1.0e-4f);
    }

    {   // and back again: Bypass to Normal, Passthru to Normal
        for (const float from : { bypass, passthru })
        {
            std::vector<float> out;
            float gain = 0.0f;
            routed (from, normal, out, gain);
            CHECK (biggestStep (out, static_cast<size_t> (switchAt) - 20) < 0.1f);
            CHECK (std::abs (out.back()) < 1.0e-4f);
        }
    }

    {   // a routing that is already set when the plug-in starts is used from the first sample, not faded in
        std::vector<float> out;
        float gain = 0.0f;
        routed (passthru, passthru, out, gain);
        CHECK (std::abs (out[3] - input (3)) < 1.0e-4f);
    }
}

// ---- soft clip output (4.3) -----------------------------------------------------------------------------------------------
void testSoftClip (const TestEnv&)
{
    using ug::dsp::softClip;

    // the curve: untouched up to the knee, odd, no corner at the knee, rising, and always below full scale
    bool untouched = true, rising = true, bounded = true;
    for (int i = -70; i <= 70; ++i)
        untouched = untouched && softClip (static_cast<float> (i) * 0.01f) == static_cast<float> (i) * 0.01f;
    float previous = 0.0f;
    for (int i = 1; i < 2000; ++i)
    {
        const float y = softClip (static_cast<float> (i) * 0.01f);
        rising = rising && y >= previous;
        bounded = bounded && y <= 1.0f;
        previous = y;
    }
    CHECK (untouched && rising && bounded);
    CHECK (softClip (-1.5f) == -softClip (1.5f) && softClip (-0.3f) == -0.3f);
    CHECK (std::abs ((softClip (0.701f) - 0.7f) / 0.001f - 1.0f) < 0.01f);   // the slope is 1 just above the knee, as below it: no corner
    CHECK (softClip (1.0f) > 0.92f && softClip (1.0f) < 0.93f && softClip (3.0f) > 0.99f && softClip (3.0f) < 1.0f);

    // in the plug-in: off is the hard clip; on is the soft clip of the same signal, and a quiet signal is the same either way
    const auto loud = [] (bool soft, float amplitude, std::vector<float>& out)
    {
        UltraGateAudioProcessor proc;
        proc.setSoftClip (soft);
        proc.prepareToPlay (kSampleRate, 64);
        FakePlayHead playHead;
        proc.setPlayHead (&playHead);
        allFxOff (proc);
        setParam (proc, ug::idx::routing, 1.0f);                                 // Bypass: the gate is out of the way
        setParam (proc, ug::idx::gateGain, 1.0f);                                // and the gain is at its highest

        juce::AudioBuffer<float> buffer (2, 64);
        juce::MidiBuffer midi;
        int n = 0;
        for (int block = 0; block < 40; ++block)
        {
            for (int i = 0; i < 64; ++i, ++n)
            {
                const auto s = static_cast<float> (amplitude * std::sin (2.0 * 3.14159265358979 * 440.0 * n / kSampleRate));
                buffer.setSample (0, i, s);
                buffer.setSample (1, i, s);
            }
            proc.processBlock (buffer, midi);
            for (int i = 0; i < 64; ++i)
                out.push_back (buffer.getSample (0, i));
        }
        proc.setPlayHead (nullptr);
    };

    std::vector<float> hard, soft;
    loud (false, 0.9f, hard);
    loud (true, 0.9f, soft);

    float hardMost = 0.0f, softMost = 0.0f;
    bool followsCurve = true, gentler = true;
    for (size_t i = 0; i < hard.size(); ++i)
    {
        hardMost = std::max (hardMost, std::abs (hard[i]));
        softMost = std::max (softMost, std::abs (soft[i]));

        if (std::abs (hard[i]) < 0.9999f)                                       // not clamped: this is the signal before the limit
            followsCurve = followsCurve && std::abs (soft[i] - softClip (hard[i])) < 1.0e-5f;
        else
            gentler = gentler && std::abs (soft[i]) > 0.9f && std::abs (soft[i]) <= 1.0f;   // clamped: the soft clip is above the knee, below full scale
    }
    CHECK (hardMost == 1.0f);                                                   // the original: flat at full scale
    CHECK (followsCurve && gentler && softMost > 0.95f && softMost <= 1.0f);

    std::vector<float> quietHard, quietSoft;
    loud (false, 0.1f, quietHard);
    loud (true, 0.1f, quietSoft);
    bool same = quietHard.size() == quietSoft.size();
    float quietMost = 0.0f;
    for (size_t i = 0; same && i < quietHard.size(); ++i)
    {
        same = quietHard[i] == quietSoft[i];
        quietMost = std::max (quietMost, std::abs (quietHard[i]));
    }
    CHECK (same && quietMost > 0.1f && quietMost < 0.7f);                       // below the knee, nothing changes

    // saved with the session, off when a session has no mention of it, not a parameter
    {
        UltraGateAudioProcessor proc, restored;
        CHECK (! proc.getSoftClip());
        proc.setSoftClip (true);
        juce::MemoryBlock saved;
        proc.getStateInformation (saved);
        restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
        CHECK (restored.getSoftClip() && restored.getParameters().size() == ug::kNumParams);

        proc.setSoftClip (false);
        proc.getStateInformation (saved);
        restored.setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
        CHECK (! restored.getSoftClip());
    }

    // the SETTINGS button
    {
        bool state = false;
        ug::SettingsPage::Actions actions;
        actions.isSoftClip = [&state] { return state; };
        actions.toggleSoftClip = [&state] { state = ! state; };
        ug::SettingsPage page (std::move (actions));
        page.setSize (520, 574);

        auto* button = findButton (page, "SOFT CLIP OUTPUT");
        CHECK (button != nullptr);
        if (button != nullptr)
        {
            CHECK (! button->isLitNow());
            button->trigger();
            CHECK (state && button->isLitNow() && page.getLocalBounds().contains (button->getBounds()));
        }
    }
}

// settings: not a parameter, saved with the session, off when a session has no mention of it
void testDriveSetting ()
{
    UltraGateAudioProcessor proc;
    CHECK (! proc.getDriveOversampling());
    proc.setDriveOversampling (true);
    juce::MemoryBlock on;
    proc.getStateInformation (on);

    UltraGateAudioProcessor restored;
    restored.setStateInformation (on.getData(), static_cast<int> (on.getSize()));
    CHECK (restored.getDriveOversampling());
    CHECK (restored.getParameters().size() == ug::kNumParams);   // the parameter map is untouched

    proc.setDriveOversampling (false);
    juce::MemoryBlock off;
    proc.getStateInformation (off);
    restored.setStateInformation (off.getData(), static_cast<int> (off.getSize()));
    CHECK (! restored.getDriveOversampling());                   // a session saved without it turns it off
}

// switching it on and off while audio runs never produces anything but finite, bounded samples
void testDriveSwitchedWhileRunning ()
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    proc.setPlayHead (&playHead);
    allFxOff (proc);
    setParam (proc, ug::idx::fxOn (0, ug::idx::fxEq), 1.0f);
    setParam (proc, ug::idx::chain (0, ug::idx::eqDrive), 0.9f);

    bool finite = true;
    float most = 0.0f;
    double ppq = 0.0;
    for (const bool on : { false, true, false, true, true, false })
    {
        proc.setDriveOversampling (on);
        const auto r = run (proc, playHead, ppq, 0.6);
        ppq += 0.6;
        finite = finite && r.allFinite;
        most = std::max (most, r.maxAbs);
    }
    CHECK (finite && most <= 1.0f && most > 0.1f);
    proc.setPlayHead (nullptr);
}

// the SETTINGS button
void testDriveSettingsButton ()
{
    bool state = false;
    int toggles = 0;
    ug::SettingsPage::Actions actions;
    actions.isOversampleDrive = [&state] { return state; };
    actions.toggleOversampleDrive = [&] { state = ! state; ++toggles; };
    ug::SettingsPage page (std::move (actions));
    page.setSize (520, 574);

    auto* button = findButton (page, "OVERSAMPLE DRIVE (2x)");
    CHECK (button != nullptr);
    if (button != nullptr)
    {
        CHECK (! button->isLitNow());
        button->trigger();
        CHECK (state && toggles == 1 && button->isLitNow());
        CHECK (page.getLocalBounds().contains (button->getBounds()));
    }
}

// the SETTINGS tabs: what is on each, that only one tab shows at a time, and the TRANSPORT tab's controls
void testSettingsTabs ()
{
    using Page = ug::SettingsPage;
    int tabSeen = -1;
    bool standalone = true;
    double tempo = 120.0;
    int numerator = 4, denominator = 4, taps = 5, savedTempos = 0;

    UltraGateAudioProcessor metersProc;
    ug::LevelMeterComponent metersFooter (metersProc.inputMeter, metersProc.outputMeter);

    Page::Actions actions;
    actions.tabChanged = [&tabSeen] (int tab) { tabSeen = tab; };
    actions.isStandalone = [&standalone] { return standalone; };
    actions.getTempo = [&tempo] { return tempo; };
    actions.setTempo = [&] (double bpm, bool save) { tempo = bpm; savedTempos += save ? 1 : 0; };
    actions.getNumerator = [&numerator] { return numerator; };
    actions.getDenominator = [&denominator] { return denominator; };
    actions.setSignature = [&] (int n, int d) { numerator = n; denominator = d; };
    actions.getTapTaps = [&taps] { return taps; };
    actions.setTapTaps = [&taps] (int value) { taps = value; };
    int helpOpened = 0, tutorialOpened = 0;
    actions.showHelp = [&helpOpened] { ++helpOpened; };
    actions.showTutorial = [&tutorialOpened] { ++tutorialOpened; };
    int reportsAsked = 0;
    actions.saveReport = [&reportsAsked] { ++reportsAsked; };
    int projectOpened = 0;
    actions.openProjectPage = [&projectOpened] { ++projectOpened; };
    actions.createMetersView = [&metersFooter] { return std::make_unique<ug::MetersPage> (metersFooter, [] (const ug::MeterSettings&) {}); };

    Page page (std::move (actions));
    page.setSize (620 - 24, 574);

    const auto visible = [&] (const char* name)
    {
        auto* b = findButton (page, name);
        return b != nullptr && b->isVisible();
    };

    // AUDIO is the first tab
    CHECK (page.getTab() == Page::audioTab && visible ("OVERSAMPLE DRIVE (2x)") && visible ("SMOOTH PROGRAM CHANGES") && visible ("KEEP MY PATTERNS"));
    CHECK (! visible ("HIGH CONTRAST") && ! visible ("OPEN HELP GUIDE") && ! visible ("OPEN TUTORIAL"));

    // every tab lays its controls out inside the page, and tabs hide each other's controls
    for (int tab = 0; tab < Page::numTabs; ++tab)
    {
        page.showTab (tab);
        CHECK (page.getTab() == tab && (tab == Page::audioTab || tabSeen == tab));   // no news when it is the tab it already shows

        for (auto* child : page.getChildren())
            if (child->isVisible())
                CHECK (page.getLocalBounds().contains (child->getBounds()));
    }

    page.showTab (Page::interfaceTab);
    CHECK (visible ("HIGH CONTRAST") && visible ("BEAT DIVIDERS") && ! visible ("OVERSAMPLE DRIVE (2x)"));
    CHECK (findButton (page, "FOOTER: LEVEL") == nullptr && findButton (page, "FOOTER: LOUDNESS") == nullptr);   // the footer shows both now

    // METERS shows the meters and their settings on the tab itself (no button that opens another panel); ABOUT has its text, no button
    const auto metersPage = [&page]() -> ug::MetersPage*
    {
        for (auto* child : page.getChildren())
            if (auto* m = dynamic_cast<ug::MetersPage*> (child))
                return m;
        return nullptr;
    };
    CHECK (metersPage() != nullptr && ! metersPage()->isVisible());
    page.showTab (Page::metersTab);
    CHECK (metersPage() != nullptr && metersPage()->isVisible() && page.getLocalBounds().contains (metersPage()->getBounds()) && metersPage()->getHeight() > 380);
    CHECK (findButton (page, "OPEN METERS PANEL") == nullptr);

    page.showTab (Page::helpTab);
    CHECK (! metersPage()->isVisible());
    findButton (page, "OPEN HELP GUIDE")->trigger();
    CHECK (helpOpened == 1 && tutorialOpened == 0 && visible ("OPEN TUTORIAL") && page.getLocalBounds().contains (page.getTutorialButton().getBounds()));
    page.getTutorialButton().trigger();
    CHECK (helpOpened == 1 && tutorialOpened == 1);

    // SAVE DEBUG REPORT is on the HELP tab only, fully inside the page, and asks the editor to save
    CHECK (visible ("SAVE DEBUG REPORT") && page.getLocalBounds().contains (page.getReportButton().getBounds()));
    page.getReportButton().trigger();
    CHECK (reportsAsked == 1);
    page.showTab (Page::aboutTab);
    CHECK (helpOpened == 1 && findButton (page, "OPEN ABOUT") == nullptr && ! visible ("SAVE DEBUG REPORT"));

    // ABOUT has a button for the project's page, inside the page; it only asks the editor to open it, and it is on no other tab
    CHECK (visible ("VIEW SOURCE ON GITHUB") && page.getLocalBounds().contains (page.getProjectButton().getBounds()));
    page.getProjectButton().trigger();
    CHECK (projectOpened == 1);
    page.showTab (Page::helpTab);
    CHECK (! visible ("VIEW SOURCE ON GITHUB"));
    page.showTab (Page::aboutTab);

    // the tab buttons switch tabs, and the one for the current tab is lit
    page.showTab (Page::audioTab);
    findButton (page, "TRANSPORT")->trigger();
    CHECK (page.getTab() == Page::transportTab && findButton (page, "TRANSPORT")->isLitNow() && ! findButton (page, "AUDIO")->isLitNow());

    // TRANSPORT: the Standalone's tempo, signature and tap count
    std::function<juce::Slider* (juce::Component&, const juce::String&)> findSlider = [&findSlider] (juce::Component& root, const juce::String& title) -> juce::Slider*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* s = dynamic_cast<juce::Slider*> (child))
                if (s->getTitle() == title)
                    return s;

            if (auto* found = findSlider (*child, title))
                return found;
        }
        return nullptr;
    };

    auto* tempoSlider = findSlider (page, "Tempo");
    auto* tapSlider = findSlider (page, "Taps averaged");
    CHECK (tempoSlider != nullptr && tapSlider != nullptr && tempoSlider->isEnabled() && tapSlider->isEnabled());

    if (tempoSlider != nullptr && tapSlider != nullptr)
    {
        CHECK (std::abs (tempoSlider->getValue() - 120.0) < 1.0e-9 && std::abs (tapSlider->getValue() - 5.0) < 1.0e-9);
        tempoSlider->setValue (93.5, juce::sendNotificationSync);
        CHECK (std::abs (tempo - 93.5) < 1.0e-9 && savedTempos > 0);
        tapSlider->setValue (8.0, juce::sendNotificationSync);
        CHECK (taps == 8);
        CHECK (tempoSlider->keyPressed (juce::KeyPress (juce::KeyPress::upKey)) && std::abs (tempo - 93.6) < 1.0e-9);   // the keyboard nudges by 0.1 BPM
        CHECK (tempoSlider->keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0)) && std::abs (tempo - 92.6) < 1.0e-9);   // Shift: 1 BPM
        CHECK (tapSlider->keyPressed (juce::KeyPress (juce::KeyPress::leftKey)) && taps == 7);

        // the tempo can be typed, and a drag lands on whole BPM
        std::function<juce::TextEditor* (juce::Component&)> findField = [&findField] (juce::Component& root) -> juce::TextEditor*
        {
            for (auto* child : root.getChildren())
            {
                if (auto* t = dynamic_cast<juce::TextEditor*> (child))
                    if (t->getTitle() == "Tempo value")
                        return t;
                if (auto* found = findField (*child))
                    return found;
            }
            return nullptr;
        };
        auto* field = findField (page);
        CHECK (field != nullptr && field->getText() == "92.6" && field->isEnabled());

        if (field != nullptr)
        {
            field->setText ("101.37", false);
            field->onReturnKey();
            CHECK (std::abs (tempo - 101.4) < 1.0e-9 && field->getText() == "101.4" && std::abs (tempoSlider->getValue() - 101.4) < 1.0e-9);
            field->setText ("99,5 bpm", false);
            field->onReturnKey();
            CHECK (std::abs (tempo - 99.5) < 1.0e-9);
            field->setText ("9999", false);
            field->onReturnKey();
            CHECK (std::abs (tempo - ug::kMaxTempo) < 1.0e-9 && field->getText() == juce::String (ug::kMaxTempo, 1));
            field->setText ("3", false);
            field->onReturnKey();
            CHECK (std::abs (tempo - ug::kMinTempo) < 1.0e-9);
            field->setText ("abc", false);
            field->onReturnKey();
            CHECK (std::abs (tempo - ug::kMinTempo) < 1.0e-9 && field->getText() == juce::String (ug::kMinTempo, 1));   // nothing to read: the tempo stays
            tempoSlider->setValue (100.0, juce::sendNotificationSync);
        }

        if (auto* fine = dynamic_cast<ug::TempoSlider*> (tempoSlider))
        {
            CHECK (fine->snapValue (100.9, juce::Slider::absoluteDrag) == 101.0 && fine->snapValue (99.2, juce::Slider::absoluteDrag) == 99.0);
            CHECK (std::abs (fine->snapValue (100.9, juce::Slider::notDragging) - 100.9) < 1.0e-9);

            juce::MouseWheelDetails wheel {};
            wheel.deltaY = 0.1f;
            const juce::MouseEvent plain (juce::Desktop::getInstance().getMainMouseSource(), {}, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                          fine, fine, juce::Time::getCurrentTime(), {}, juce::Time::getCurrentTime(), 0, false);
            fine->mouseWheelMove (plain, wheel);
            CHECK (std::abs (tempo - 101.0) < 1.0e-9);   // one BPM a notch
            wheel.deltaY = -0.1f;
            fine->mouseWheelMove (plain, wheel);
            fine->mouseWheelMove (plain, wheel);
            CHECK (std::abs (tempo - 99.0) < 1.0e-9);
        }
        else
            CHECK (false);

        if (auto* up = findButton (page, "+"))
        {
            up->trigger();
            CHECK (std::abs (tempo - 99.1) < 1.0e-9);
            findButton (page, "-")->trigger();
            findButton (page, "-")->trigger();
            CHECK (std::abs (tempo - 98.9) < 1.0e-9);
        }
        else
            CHECK (false);
    }

    // a host supplies its own tempo and signature: the controls are off (and the page notices without being rebuilt)
    standalone = false;
    page.showTab (Page::transportTab);
    eventually ([&]
    {
        CHECK (tempoSlider != nullptr && ! tempoSlider->isEnabled() && ! tapSlider->isEnabled());
        CHECK (findButton (page, "4") != nullptr && ! findButton (page, "4")->isEnabled());
    });
}

// ---- Drive oversampling (4.1) ---------------------------------------------------------------------------------------------
void testDriveOversampling (const TestEnv&)
{
    using ug::dsp::HalfbandOversampler;
    const double rate = 48000.0;
    const auto identity = [] (float v) { return v; };

    // with a stage that does nothing it is an all-pass: unity gain at every frequency
    for (const double f : { 200.0, 5000.0, 12000.0, 18000.0 })
    {
        auto os = std::make_unique<HalfbandOversampler>();
        double in2 = 0.0, out2 = 0.0;

        for (int i = 0; i < 48000; ++i)
        {
            const auto x = static_cast<float> (0.5 * std::sin (2.0 * 3.14159265358979 * f * i / rate));
            const float y = os->process (x, identity);
            if (i > 2000) { in2 += static_cast<double> (x) * x; out2 += static_cast<double> (y) * y; }
        }
        CHECK (std::abs (10.0 * std::log10 (out2 / in2)) < 0.02);
    }

    // what the drive creates above the Nyquist frequency is filtered out instead of folded back: a 10 kHz sine through a
    // strong drive has odd harmonics at 30 kHz and 50 kHz, which fold to 18 kHz and 2 kHz at 48 kHz
    const auto level = [] (const std::vector<float>& signal, double f, double sampleRate)
    {
        double re = 0.0, im = 0.0;
        for (size_t i = 0; i < signal.size(); ++i)
        {
            const double phase = 2.0 * 3.14159265358979 * f * static_cast<double> (i) / sampleRate;
            re += signal[i] * std::cos (phase);
            im += signal[i] * std::sin (phase);
        }
        return 20.0 * std::log10 (std::sqrt (re * re + im * im) * 2.0 / static_cast<double> (signal.size()) + 1.0e-12);
    };

    for (const float amount : { 0.1f, 0.2f, 0.4f, 0.8f })
    {
        std::vector<float> plain, oversampled;
        auto os = std::make_unique<HalfbandOversampler>();
        const auto shape = [amount] (float v) { return ug::dsp::drive (v, amount); };

        for (int i = 0; i < 48000; ++i)
        {
            const auto x = static_cast<float> (0.5 * std::sin (2.0 * 3.14159265358979 * 10000.0 * i / rate));
            const float a = shape (x), b = os->process (x, shape);
            if (i >= 4800) { plain.push_back (a); oversampled.push_back (b); }   // 0.9 s: whole cycles of every frequency below
        }

        // moderate drive: the folded-back products are gone; at full drive (a near square wave, with harmonics that fall off
        // slowly) 2x still removes the lowest folded products, but the 9th harmonic and up fold back even at twice the rate
        // (a 4x stage was tried and measured: 1 to 3 dB better than 2x at best, which is not worth three times the CPU)
        const double needed = amount <= 0.4f ? 30.0 : 10.0;
        CHECK (std::abs (level (oversampled, 10000.0, rate) - level (plain, 10000.0, rate)) < 0.3);   // the sound is the same
        CHECK (level (plain, 2000.0, rate) > -40.0 && level (plain, 18000.0, rate) > -40.0);          // the aliasing was there...
        CHECK (level (oversampled, 2000.0, rate) < level (plain, 2000.0, rate) - needed);             // ...and is now gone
        CHECK (level (oversampled, 18000.0, rate) < level (plain, 18000.0, rate) - needed);
    }

    testDriveSetting ();

    testDriveSwitchedWhileRunning ();

    testDriveSettingsButton ();

    testSettingsTabs ();
}

} // namespace

void runDspTests (const TestEnv& env)
{
    testParameterSmoothing (env);
    testEffectCrossfades (env);
    testRoutingCrossfade (env);
    testSoftClip (env);
    testDriveOversampling (env);
}
} // namespace ugtest

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

#include "Dsp.h"
#include "ParameterSpec.h"
#include "Timing.h"

namespace ug
{
/** Block-rate snapshot of one chain's parameters. */
struct ChainParams
{
    bool  delayOn = false, filterOn = false, modOn = false, eqOn = false;

    float syncFactor = 0.25f, delayMode = 0.0f, delayTime = 0.25f, delayFeedback = 0.0f, delayVolume = 0.0f;
    float filterType = 0.25f, filterCutoff = 0.5f, filterReso = 0.0f, filterLfo = 0.0f;
    float modType = 0.0f, modRate = 0.0f, modDepth = 0.0f, modWidth = 0.0f;
    float eqBass = 0.5f, eqMid = 0.5f, eqTreble = 0.5f, eqDrive = 0.0f;
    float chanGain = 0.5f, chanPan = 0.5f, chanLfoPan = 0.0f, chanLfoMode = 1.0f, chanLfoRate = 0.0f;
    bool  oversampleDrive = false;   // not a parameter: a setting of the plug-in instance (see UltraGateAudioProcessor)
};

/** One of the two parallel FX chains: Delay -> Filter -> Mod -> EQ/Drive -> gain/pan (true stereo). */
class ChannelChain
{
public:
    void prepare (double sampleRate);
    void reset();

    /** Call once per block before process(). Real-time safe. */
    void beginBlock (const ChainParams& params, const BlockTiming& timing) noexcept;

    /** For the next `seconds` the continuous settings (delay time, feedback and level, filter, modulation, EQ, drive, pan)
        glide to their new values instead of jumping, so a program change does not click. The glide uses a time constant
        of a fifth of that time. On / off switches and type choices still change at once. Real-time safe.

        Apart from this, every continuous setting always moves towards the value of the latest block with a time constant of
        kKnobSmoothingSeconds (the delay time with kDelaySmoothingSeconds), a sample at a time, so a knob move or host
        automation never steps with the block size. */
    void armSmoothing (double seconds) noexcept
    {
        const double window = std::max (1.0, seconds * static_cast<double> (sampleRate));
        smoothRemaining = static_cast<int> (std::ceil (window));
        smoothCoefficient = static_cast<float> (1.0 - std::exp (-5.0 / window));
    }

    static constexpr double kKnobSmoothingSeconds  = 0.015;
    static constexpr double kDelaySmoothingSeconds = 0.040;
    static constexpr double kFadeSeconds           = 0.006;   // an effect switched on or off, a filter mode or modulation type changed

    /** What the DSP uses right now, for tests: the gliding values trail the latest block's settings. */
    const ChainParams& currentParams() const noexcept   { return p; }
    float currentDelaySamples() const noexcept          { return delaySamples; }
    /** How far each effect is on (0 = bypassed, 1 = on): delay, filter, mod, EQ / drive. */
    float stageMix (int stage) const noexcept           { return stageFade[static_cast<size_t> (stage)].value; }

    /** @param wetOnlyDelay  how much the delay leaves out its dry signal: 1 in the Passthru routing band (the delay emits only
        the wet signal), 0 otherwise, and in between while the routing is being switched. */
    void process (float gatedL, float gatedR, float wetOnlyDelay, float& outL, float& outR) noexcept;

private:
    template <typename Visitor>
    static void forEachGlidingValue (ChainParams& a, const ChainParams& b, Visitor&& visit) noexcept
    {
        visit (a.delayFeedback, b.delayFeedback);  visit (a.delayVolume, b.delayVolume);
        visit (a.filterCutoff, b.filterCutoff);    visit (a.filterReso, b.filterReso);   visit (a.filterLfo, b.filterLfo);
        visit (a.modRate, b.modRate);              visit (a.modDepth, b.modDepth);       visit (a.modWidth, b.modWidth);
        visit (a.eqBass, b.eqBass);                visit (a.eqMid, b.eqMid);             visit (a.eqTreble, b.eqTreble);
        visit (a.eqDrive, b.eqDrive);              visit (a.chanPan, b.chanPan);         visit (a.chanLfoPan, b.chanLfoPan);
    }

    void advanceSmoothing() noexcept;
    void advanceFades() noexcept;

    /** A value that moves to its goal with the fade time constant. */
    struct Fade { float value = 0.0f, goal = 0.0f; };

    ChainParams p;        // what the DSP uses right now; the gliding values trail `target` while smoothing is armed
    ChainParams target;   // the latest block's settings
    float sampleRate = 44100.0f;
    float lfoScale   = 1.0f;

    // per-block derived values
    float delaySamples = 0.0f, delayTarget = 0.0f;
    float modBase = 0.0f, modScale = 0.0f;                          // the chorus / flanger delay line: where it sits and how far it sweeps
    float modBaseGoal = 0.0f, modScaleGoal = 0.0f;                  // they follow the type, gliding there
    std::array<float, 2> modFeedbackScale { 1.0f, 1.0f }, modFeedbackScaleGoal { 1.0f, 1.0f };   // feedback per side, as a fraction of the depth
    float eqK1 = 0.0f, eqK2 = 0.0f, eqK3 = 0.0f;
    bool  lfoSynced = false;
    double syncPhase = 0.0, syncStep = 0.0;

    int smoothRemaining = 0;
    float smoothCoefficient = 0.005f;
    float knobCoefficient = 0.01f, delayCoefficient = 0.001f, fadeCoefficient = 0.02f;   // per sample, from the time constants above
    bool snapNext = true;           // the next block has nothing to glide from (after prepare or a reset)
    float panSmoothed = 0.5f;
    bool panPrimed = false;

    std::array<Fade, 4> stageFade;        // delay, filter, mod, EQ / drive: 0 = bypassed, 1 = on
    std::array<Fade, 3> filterModeFade;   // low-pass, high-pass, band-pass: the weight of each in the output
    Fade phaserFade;                      // 0 = chorus or flanger, 1 = phaser

    // state
    dsp::DelayLine delayL, delayR, modDelayL, modDelayR;
    dsp::StateVariableFilter svfL, svfR;
    dsp::Phaser phaser;
    dsp::Eq3 eqL, eqR;
    dsp::HalfbandOversampler driveOsL, driveOsR;
    bool driveOsRunning = false;      // the oversampler is running (so its state is current); false after a pause, when it is stale
    dsp::ShapedLfo channelLfo, modLfo;
    dsp::Smoother gain;
};
} // namespace ug

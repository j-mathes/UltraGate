// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "ChannelChain.h"

namespace ug
{
namespace
{
constexpr double kMaxDelaySeconds = 2.0;   // the longest delay

// The EQ's one-pole corners are c / sample rate: about 2.1 kHz, 265 Hz and 16.6 Hz.
constexpr float kEqCorner1 = 13312.0f, kEqCorner2 = 1664.0f, kEqCorner3 = 104.0f;

// The LFO increment per sample at 44.1 kHz is rate * slope + offset: the channel LFO and the flanger / phaser share one line, the chorus has its own.
constexpr float kLfoSlope = 1.82e-5f, kLfoOffset = 2.604e-6f;
constexpr float kChorusLfoSlope = 9.03e-5f, kChorusLfoOffset = 1.39e-5f;
}

void ChannelChain::prepare (double sr)
{
    sampleRate = static_cast<float> (sr);
    lfoScale   = static_cast<float> (44100.0 / sr);

    const int maxDelay = static_cast<int> (std::ceil (kMaxDelaySeconds * sr)) + 8;
    delayL.prepare (maxDelay);
    delayR.prepare (maxDelay);
    modDelayL.prepare (maxDelay);
    modDelayR.prepare (maxDelay);

    gain.prepare (sr);
    reset();
}

void ChannelChain::reset()
{
    delayL.reset();
    delayR.reset();
    modDelayL.reset();
    modDelayR.reset();
    svfL.reset();
    svfR.reset();
    phaser.reset();
    eqL.reset();
    eqR.reset();
    driveOsL.reset();
    driveOsR.reset();
    driveOsRunning = false;
    channelLfo.reset();
    modLfo.reset();
    syncPhase = 0.0;
    smoothRemaining = 0;
    snapNext = true;      // the next block's settings are taken as they are, not glided to
    panPrimed = false;
    gain.snap (2.0f * p.chanGain);
}

void ChannelChain::advanceSmoothing() noexcept
{
    if (smoothRemaining > 0)
    {
        // A program or preset was loaded: glide for the time that was asked for (see armSmoothing).
        const float a = smoothCoefficient;

        if (--smoothRemaining > 0)
        {
            forEachGlidingValue (p, target, [a] (float& current, float goal) { current += (goal - current) * a; });
            delaySamples += (delayTarget - delaySamples) * a;
        }
        else
        {
            forEachGlidingValue (p, target, [] (float& current, float goal) { current = goal; });
            delaySamples = delayTarget;
            smoothRemaining = 0;
        }
        return;
    }

    // Always on: every sample each continuous setting moves a little towards the value the block asked for, so a knob move or
    // an automation ramp never steps with the block size. The delay time slides more slowly, which bends the pitch of what is
    // in the delay line (like a tape delay) instead of jumping to a new place in it.
    const float a = knobCoefficient;
    forEachGlidingValue (p, target, [a] (float& current, float goal)
    {
        const float distance = goal - current;
        current = std::abs (distance) < 1.0e-6f ? goal : current + distance * a;
    });

    // the pan is smoothed once, after it is worked out (see process), not twice
    p.chanPan = target.chanPan;
    p.chanLfoPan = target.chanLfoPan;

    const float distance = delayTarget - delaySamples;
    delaySamples = std::abs (distance) < 1.0e-3f ? delayTarget : delaySamples + distance * delayCoefficient;
}

void ChannelChain::beginBlock (const ChainParams& params, const BlockTiming& t) noexcept
{
    const ChainParams previous = p;
    target = params;
    p = params;

    // The continuous settings carry on from where they are; on / off and types are the goal of a short fade (see advanceFades).
    // The first block after prepare or a reset has nothing to carry on from and takes its settings as they are.
    const bool snap = snapNext;
    snapNext = false;
    if (! snap)
        forEachGlidingValue (p, previous, [] (float& current, float old) { current = old; });

    sampleRate = static_cast<float> (t.sampleRate);
    lfoScale   = static_cast<float> (44100.0 / t.sampleRate);
    knobCoefficient  = static_cast<float> (1.0 - std::exp (-1.0 / (kKnobSmoothingSeconds * t.sampleRate)));
    delayCoefficient = static_cast<float> (1.0 - std::exp (-1.0 / (kDelaySmoothingSeconds * t.sampleRate)));
    fadeCoefficient  = static_cast<float> (1.0 - std::exp (-1.0 / (kFadeSeconds * t.sampleRate)));

    // Delay time in seconds: tempo-synced = time * 60 / tempo * (4 * factor); free = time.
    const bool synced = p.delayMode < 0.5f;
    const double seconds = synced ? static_cast<double> (p.delayTime) * 60.0 / t.tempo
                                    * static_cast<double> (decodeDelayMultiplier (p.syncFactor))
                                  : static_cast<double> (p.delayTime);
    delayTarget = static_cast<float> (seconds * t.sampleRate);
    if (snap)
        delaySamples = delayTarget;

    // Chorus: 25 ms +/- 10 ms, flanger: 6 ms +/- 5 ms (the phaser's fade uses the flanger's)
    const bool chorus = decodeModType (p.modType) == ModType::chorus;
    modBaseGoal = (chorus ? 0.025f : 0.006f) * sampleRate;
    modScaleGoal = (chorus ? 0.010f : 0.005f) * sampleRate;
    modFeedbackScaleGoal[0] = chorus ? 0.1f : 1.0f;
    modFeedbackScaleGoal[1] = chorus ? 0.3f : 1.0f;

    // What is on, and which filter mode and modulation type: these fade (a few milliseconds) instead of switching, so they do not click.
    stageFade[0].goal = p.delayOn ? 1.0f : 0.0f;
    stageFade[1].goal = p.filterOn ? 1.0f : 0.0f;
    stageFade[2].goal = p.modOn ? 1.0f : 0.0f;
    stageFade[3].goal = p.eqOn ? 1.0f : 0.0f;
    const int filterKind = static_cast<int> (decodeFilterMode (p.filterType));
    for (int i = 0; i < 3; ++i)
        filterModeFade[i].goal = i == filterKind ? 1.0f : 0.0f;
    phaserFade.goal = decodeModType (p.modType) == ModType::phaser ? 1.0f : 0.0f;

    if (snap)
    {
        for (auto& f : stageFade) f.value = f.goal;
        for (auto& f : filterModeFade) f.value = f.goal;
        phaserFade.value = phaserFade.goal;
        modBase = modBaseGoal;
        modScale = modScaleGoal;
        modFeedbackScale = modFeedbackScaleGoal;
    }

    // EQ one-pole corners (c / SR); clamp keeps low sample rates stable.
    eqK1 = std::min (kEqCorner1 / sampleRate, 0.9f);
    eqK2 = std::min (kEqCorner2 / sampleRate, 0.9f);
    eqK3 = std::min (kEqCorner3 / sampleRate, 0.9f);

    gain.setTarget (2.0f * p.chanGain);

    // Bar-synced channel LFO: locked to the host PPQ when playing, free-running otherwise.
    lfoSynced = p.chanLfoMode < 0.5f;
    const double bars = static_cast<double> (decodeLfoSyncBars (p.chanLfoRate));
    syncStep = 1.0 / (std::max (1.0, t.samplesPerBar) * bars);
    if (lfoSynced && t.playing)
    {
        const double cycles = t.ppq / t.barQuarters / bars;
        syncPhase = cycles - std::floor (cycles);
    }
}

void ChannelChain::advanceFades() noexcept
{
    const float a = fadeCoefficient;
    const auto approach = [a] (Fade& f)
    {
        const float distance = f.goal - f.value;
        f.value = std::abs (distance) < 2.0e-3f ? f.goal : f.value + distance * a;
    };

    for (auto& f : stageFade) approach (f);
    for (auto& f : filterModeFade) approach (f);
    approach (phaserFade);

    // the modulation depth of the delay line follows the type, as a glide for the base (a pitch bend) and quicker for the rest
    const auto slide = [] (float& current, float goal, float coefficient)
    {
        const float distance = goal - current;
        current = std::abs (distance) < 1.0e-4f ? goal : current + distance * coefficient;
    };
    slide (modBase, modBaseGoal, delayCoefficient);
    slide (modScale, modScaleGoal, knobCoefficient);
    slide (modFeedbackScale[0], modFeedbackScaleGoal[0], knobCoefficient);
    slide (modFeedbackScale[1], modFeedbackScaleGoal[1], knobCoefficient);
}

void ChannelChain::process (float gl, float gr, float wetOnly, float& outL, float& outR) noexcept
{
    advanceSmoothing();
    advanceFades();

    // --- LFOs ---------------------------------------------------------------
    float lfoCh;
    if (lfoSynced)
    {
        lfoCh = static_cast<float> (std::sin (dsp::kTwoPiD * syncPhase));
        syncPhase += syncStep;
        if (syncPhase >= 1.0)
            syncPhase -= 1.0;
    }
    else
    {
        lfoCh = channelLfo.tick ((kLfoSlope * p.chanLfoRate + kLfoOffset) * lfoScale);
    }

    const ModType modKind = decodeModType (p.modType);
    float modLfoValue = 0.0f;
    if (modKind != ModType::phaser || phaserFade.value < 1.0f)   // advanced every sample, even while the stage is bypassed
    {
        const float inc = (modKind == ModType::chorus ? kChorusLfoSlope * p.modRate + kChorusLfoOffset
                                                      : kLfoSlope * p.modRate + kLfoOffset) * lfoScale;
        modLfoValue = modLfo.tick (inc);
    }

    // Each stage below is on, off, or on its way to one of them (a crossfade of a few milliseconds); an off stage does not run.
    const auto blend = [] (float dry, float wet, float mix) noexcept { return mix >= 1.0f ? wet : dry + (wet - dry) * mix; };

    // --- Delay (true stereo) ------------------------------------------------
    float dL = gl, dR = gr;
    if (stageFade[0].value > 0.0f)
    {
        const float fb = std::min (p.delayFeedback, 0.995f);
        const float yL = delayL.processHermite (gl, fb, delaySamples);
        const float yR = delayR.processHermite (gr, fb, delaySamples);
        dL = blend (gl, yL * p.delayVolume + (1.0f - wetOnly) * gl, stageFade[0].value);
        dR = blend (gr, yR * p.delayVolume + (1.0f - wetOnly) * gr, stageFade[0].value);
    }

    // --- Filter (Chamberlin SVF, cutoff 4 kHz * P, modulated by the channel LFO) -------
    float fL = dL, fR = dR;
    if (stageFade[1].value > 0.0f)
    {
        const float cutoff = std::max (0.01f, p.filterCutoff + p.filterLfo * lfoCh);
        const float g = std::min (cutoff * 4000.0f * dsp::kTwoPi / sampleRate, 0.9f);
        const float q = 2.0f * (1.0f - p.filterReso);
        float lowL, highL, bandL, lowR, highR, bandR;
        svfL.processAll (dL, g, q, lowL, highL, bandL);
        svfR.processAll (dR, g, q, lowR, highR, bandR);

        const float wl = filterModeFade[0].value, wh = filterModeFade[1].value, wb = filterModeFade[2].value;
        const auto pick = [wl, wh, wb] (float lo, float hi, float ba) noexcept
        {
            return wl >= 1.0f ? lo : (wh >= 1.0f ? hi : (wb >= 1.0f ? ba : wl * lo + wh * hi + wb * ba));
        };
        fL = blend (dL, pick (lowL, highL, bandL), stageFade[1].value);
        fR = blend (dR, pick (lowR, highR, bandR), stageFade[1].value);
    }

    // --- Modulation: chorus / flanger / phaser --------------------------------------
    float mL = fL, mR = fR;
    if (stageFade[2].value > 0.0f)
    {
        const float phaserMix = phaserFade.value;
        float wetL = 0.0f, wetR = 0.0f;

        if (phaserMix > 0.0f)
        {
            float pl, pr;
            phaser.process (fL, fR, p.modRate, p.modWidth, p.modDepth, sampleRate, lfoScale, pl, pr);
            wetL += phaserMix * pl;
            wetR += phaserMix * pr;
        }

        if (phaserMix < 1.0f)
        {
            const float sweep = p.modWidth * modScale * modLfoValue;
            const float fbL = std::min (modFeedbackScale[0] * p.modDepth, 0.95f);
            const float fbR = std::min (modFeedbackScale[1] * p.modDepth, 0.95f);
            const float yL = modDelayL.processLinear (fL, fbL, modBase + sweep);
            const float yR = modDelayR.processLinear (fR, fbR, modBase - sweep);
            wetL += (1.0f - phaserMix) * (yL * p.modDepth + fL);
            wetR += (1.0f - phaserMix) * (yR * p.modDepth + fR);
        }

        mL = blend (fL, wetL, stageFade[2].value);
        mR = blend (fR, wetR, stageFade[2].value);
    }

    // --- EQ + drive (true stereo: separate state per side) ----------------------------
    float eL = mL, eR = mR;
    if (stageFade[3].value > 0.0f)
    {
        const float gb = 2.0f * p.eqBass, gm = 2.0f * p.eqMid, gt = 2.0f * p.eqTreble;
        const float sL = eqL.process (mL, eqK1, eqK2, eqK3, gb, gm, gt);
        const float sR = eqR.process (mR, eqK1, eqK2, eqK3, gb, gm, gt);

        // Drive at twice the sample rate, so what it creates above the Nyquist frequency is filtered out, not folded back.
        // The oversampler starts from silence when the stage starts. With no drive it still runs (as an all-pass), so turning
        // Drive up or down never changes the phase.
        float wetL, wetR;
        if (p.oversampleDrive)
        {
            if (! driveOsRunning)
            {
                driveOsL.reset();
                driveOsR.reset();
                driveOsRunning = true;
            }

            const float amount = p.eqDrive;
            const auto shape = [amount] (float v) noexcept { return dsp::drive (v, amount); };
            wetL = driveOsL.process (sL, shape);
            wetR = driveOsR.process (sR, shape);
        }
        else
        {
            driveOsRunning = false;
            wetL = dsp::drive (sL, p.eqDrive);
            wetR = dsp::drive (sR, p.eqDrive);
        }

        eL = blend (mL, wetL, stageFade[3].value);
        eR = blend (mR, wetR, stageFade[3].value);
    }
    else
    {
        driveOsRunning = false;   // stale after a pause: start again from silence
    }

    // --- Channel gain and pan (linear: left weight = pan, right weight = 1 - pan) --------
    // The pan is smoothed after it is worked out, because it jumps when the LFO depth crosses its threshold (the LFO then
    // replaces the knob), which no smoothing of the two settings alone would hide.
    const float panWanted = std::clamp (p.chanLfoPan > 0.01f ? 0.5f * lfoCh * p.chanLfoPan + 0.5f : p.chanPan, 0.0f, 1.0f);
    if (! panPrimed)
    {
        panSmoothed = panWanted;
        panPrimed = true;
    }
    panSmoothed += (panWanted - panSmoothed) * knobCoefficient;
    const float pan = panSmoothed;
    const float g = gain.next();
    outL = eL * g * pan;
    outR = eR * g * (1.0f - pan);

    if (! std::isfinite (outL) || ! std::isfinite (outR))
    {
        outL = outR = 0.0f;
        reset();
    }
}
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "GateSequencer.h"

#include <algorithm>
#include <cmath>

namespace ug
{
namespace
{
constexpr double kGateOpenSeconds = 0.006;       // the gate opens over 6 ms when the transport stops
constexpr double kMinEnvelopeSeconds = 0.005;    // the shortest attack or decay (a 5 ms floor)
}

void GateSequencer::prepare (double sr)
{
    sampleRate = sr;
    reset();
}

void GateSequencer::reset() noexcept
{
    freePosition = 0.0;
    currentStep = 1;
    lastStep = -1;
    patternNumber = 0;
    previousPattern = 0;
    playingPattern = 0;
    tied = false;
    decayCounter = attackCounter = startOffset = lastEnvelope = 0.0f;
    wasPlaying = false;
}

int GateSequencer::playedPattern() const noexcept
{
    // before the first pattern evaluation of a run, the selected pattern is the one that plays
    return playingPattern >= 1 ? playingPattern : std::clamp (mem.activePattern.load (std::memory_order_relaxed), 1, kNumPatterns);
}

bool GateSequencer::stepOn (int step) const noexcept
{
    return ((mem.stepMasks[static_cast<size_t> (playedPattern() - 1)].load (std::memory_order_relaxed) >> (step - 1)) & 1u) != 0u;
}

bool GateSequencer::tieOn (int step) const noexcept
{
    return ((mem.tieMasks[static_cast<size_t> (playedPattern() - 1)].load (std::memory_order_relaxed) >> (step - 1)) & 1u) != 0u;
}

void GateSequencer::seedPatternChain (PatternMode mode) noexcept
{
    // The chain advances before it plays, so seeding the last pattern of the range makes the next evaluation
    // land on the first one (1>2: 2 -> 1, 3>4: 4 -> 3, 1>4: 4 -> 1).
    if (mode != PatternMode::selected)
        patternNumber = (mode == PatternMode::oneToTwo) ? 2 : 4;
}

void GateSequencer::beginBlock (const BlockTiming& t, const GateBlockParams& p) noexcept
{
    params = p;
    sampleRate = t.sampleRate;
    playing = t.playing;
    parked = t.parked && ! t.playing;
    jumped = false;
    openStep = static_cast<float> (1.0 / std::max (1.0, kGateOpenSeconds * t.sampleRate));

    // After a state restore the patterns may be other ones: forget which was playing.
    if (mem.resync.exchange (false))
    {
        previousPattern = 0;
        playingPattern = 0;
    }

    // After a program load with "restart on program change": the next cycle's pattern evaluation lands on the
    // first pattern of the selected range.
    if (mem.restart.exchange (false))
    {
        previousPattern = 0;
        playingPattern = 0;
        seedPatternChain (p.patternMode);
    }

    // Transport start: restart the step counter and seed the pattern chain so the first evaluation
    // lands on the first pattern of the selected range.
    if (playing && ! wasPlaying)
    {
        lastStep = -1;
        seedPatternChain (p.patternMode);
    }
    // A loop or a jump (the position is not where the last block left it): play the step that is current again, and start the
    // pattern chain over at its first pattern at the next cycle.
    else if (playing && t.numSamples > 0)
    {
        const double blockQuarters = static_cast<double> (t.numSamples) * t.tempo / 60.0 / t.sampleRate;
        if (std::abs (t.ppq - expectedPpq) > 0.01 + 0.25 * blockQuarters)
        {
            jumped = true;
            lastStep = -1;
            seedPatternChain (p.patternMode);
        }
    }

    if (playing)
        expectedPpq = t.ppq + static_cast<double> (t.numSamples) * t.tempo / 60.0 / t.sampleRate;

    wasPlaying = playing;

    samplesPerBar = std::max (16.0, t.samplesPerBar);
    const double samplesPerQuarter = samplesPerBar / t.barQuarters;

    layout = computePatternLayout (p.autoLength, p.length, p.stepQuarters, t.barQuarters, p.shortenLast);
    cycleLength = layout.followsBar ? samplesPerBar : std::max (16.0, layout.cycleQuarters * samplesPerQuarter);
    stepLengthExact = layout.exactFit ? cycleLength / static_cast<double> (layout.steps) : std::max (1.0, layout.stepQuarters * samplesPerQuarter);
    stepLength = std::max (1.0, std::round (stepLengthExact));
    halfStep = std::floor (stepLength * 0.5);

    const double minLength = std::max (1.0, std::round (kMinEnvelopeSeconds * sampleRate));
    const float newAttackLength = static_cast<float> (stepLength * p.attack + minLength);
    const float newDecayLength  = static_cast<float> (2.0 * stepLength * p.decay + minLength);

    // The counters run in samples, so a new length would rescale the envelope at once (a jump in the gain). Rescale
    // them with the lengths instead: the level stays where it is and only the speed of the ramp changes.
    if (newAttackLength != attackLength)
        attackCounter = std::min (newAttackLength, attackCounter * (newAttackLength / attackLength));
    if (newDecayLength != decayLength)
        decayCounter = std::min (newDecayLength, decayCounter * (newDecayLength / decayLength));
    attackLength = newAttackLength;
    decayLength  = newDecayLength;
    shuffleOffset = p.shuffle > 0.0f ? halfStep * static_cast<double> (p.shuffle) : 0.0;

    if (playing)
    {
        if (layout.followsBar)
        {
            barsBase = t.quartersIntoBar() / t.barQuarters * samplesPerBar;   // position inside the bar, in samples
        }
        else
        {
            // FREE: the cycle is counted from the start of the project, so a loop or a locate always lands on the same step
            double quarters = std::fmod (t.ppq, layout.cycleQuarters);
            if (quarters < 0.0)
                quarters += layout.cycleQuarters;
            barsBase = quarters * samplesPerQuarter;
        }
    }
}

void GateSequencer::evaluatePattern() noexcept
{
    const int active = mem.activePattern.load (std::memory_order_relaxed);

    if (params.patternMode == PatternMode::selected || params.autoSwitchDisabled)
    {
        patternNumber = active;
    }
    else
    {
        if (patternNumber < 1) patternNumber = 1;

        switch (params.patternMode)
        {
            case PatternMode::oneToTwo:    patternNumber = (patternNumber == 1) ? 2 : 1;    break;
            case PatternMode::threeToFour: patternNumber = (patternNumber <= 3) ? 4 : 3;    break;
            case PatternMode::oneToFour:   patternNumber = patternNumber % 4 + 1;           break;
            case PatternMode::selected:    break;
        }
    }

    patternNumber = std::clamp (patternNumber, 1, kNumPatterns);
    playingPattern = patternNumber;

    if (patternNumber == previousPattern)
        return;

    // First evaluation: the selected pattern is the one that has been playing.
    if (previousPattern == 0)
    {
        previousPattern = std::clamp (active, 1, kNumPatterns);
        mem.livePattern.store (previousPattern);
        if (patternNumber == previousPattern)
            return;
    }

    previousPattern = patternNumber;
    mem.livePattern.store (patternNumber);
    mem.activePattern.store (patternNumber);   // the selection follows the chain; the timer publishes it to the parameter
    mem.dirty.store (true);
}

float GateSequencer::tick (int i) noexcept
{
    // The Standalone transport is stopped: the gate holds still, standing open, and the pattern waits at its start.
    if (parked)
    {
        lastEnvelope = std::min (1.0f, lastEnvelope + openStep);
        decayCounter = lastEnvelope * decayLength;   // the pattern carries on from this level when the transport starts
        attackCounter = 0.0f;
        freePosition = 0.0;
        lastStep = -1;
        currentStep = 0;
        return lastEnvelope;
    }

    // --- position inside the pattern cycle --------------------------------------
    double position;
    if (playing)
    {
        // The bar line can fall inside a block: wrap, so that the shuffle below never pulls the first step of the next bar back into the
        // last step of this one (which would run the step change, and the pattern chain, over and over)
        position = std::fmod (barsBase + static_cast<double> (i), cycleLength);
        freePosition = position;
    }
    else
    {
        freePosition += 1.0;
        if (freePosition > cycleLength)
            freePosition = 0.0;
        position = freePosition;
    }

    // --- shuffle: odd steps run long, even steps start late ----------------------------
    double effective = position;
    if ((currentStep & 1) == 1)
    {
        const double threshold = (currentStep - 1) * stepLength + halfStep;
        if (threshold < position)
            effective = position - shuffleOffset;
    }

    // --- which step: the steps fill the cycle, or (a bar that is not a whole number of steps) leave a silent end ----------
    const int steps = layout.steps;
    int step;

    if (layout.exactFit)
    {
        const int index = static_cast<int> (std::floor (effective / cycleLength * static_cast<double> (steps)));
        step = ((index % steps) + steps) % steps + 1;
    }
    else
    {
        double inCycle = std::fmod (effective, cycleLength);
        if (inCycle < 0.0)
            inCycle += cycleLength;

        const int index = static_cast<int> (std::floor (inCycle / stepLengthExact));
        step = index >= steps ? (layout.lastStepShortened ? steps : 0) : index + 1;
    }

    // --- step change: pattern switch first (so step 1 uses the new pattern), then trigger ------
    if (step != lastStep)
    {
        if (step == 1)
            evaluatePattern();

        if (step >= 1)
        {
            if (stepOn (step))
            {
                decayCounter = decayLength;
                attackCounter = attackLength;
                startOffset = 1.0f - lastEnvelope;   // attack ramps from the level we are leaving
            }
            tied = tieOn (step);
        }
        else
        {
            tied = false;   // the silent end of the bar: whatever played dies away
        }

        lastStep = step;
    }
    currentStep = step;

    // --- envelope: linear attack from the previous level, then linear decay -------------------
    const float envelope = std::clamp (decayCounter / decayLength - (attackCounter / attackLength) * startOffset, 0.0f, 1.0f);
    lastEnvelope = envelope;

    if (! tied)
        decayCounter = std::max (0.0f, decayCounter - 1.0f);
    attackCounter = std::max (0.0f, attackCounter - 1.0f);

    return envelope;
}
} // namespace ug

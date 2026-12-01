// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <atomic>
#include <cstdint>

#include "ParameterSpec.h"
#include "PatternLayout.h"
#include "Timing.h"

namespace ug
{
/** Pattern state shared between the audio thread, the parameter listener and the UI-mirroring timer.
    Everything is a lock-free atomic. The step and tie bit masks of the four patterns (bit n-1 = step n, up to kMaxSteps) are what
    the audio thread plays; the parameters of the cells are their source of truth and the listener keeps the masks in step. */
struct PatternMemory
{
    std::array<std::atomic<uint32_t>, kNumPatterns> stepMasks {}, tieMasks {};
    std::atomic<int>  activePattern { 1 };                // 1..4, mirrored to parameter 41 (value n / 10): the pattern asked for
    std::atomic<int>  livePattern { 1 };                  // 1..4: the pattern the sequencer plays. It follows activePattern when the
                                                          // sequencer switches, at the start of the next cycle, so the two differ for
                                                          // up to one cycle after a pattern is selected
    std::atomic<bool> dirty { false };                    // audio thread changed the active pattern: the UI/host should see it
    std::atomic<bool> resync { true };                    // set after state restore: forget which pattern was playing
    std::atomic<bool> restart { false };                  // start the pattern chain over at the next cycle (set after a program load)

    PatternMemory()
    {
        for (auto& v : stepMasks) v.store (0);
        for (auto& v : tieMasks)  v.store (0);
    }
};

struct GateBlockParams
{
    bool   autoLength = true;           // the pattern follows the bar (AUTO) or has the length below (FREE)
    int    length = kNumSteps;          // steps, FREE only
    double stepQuarters = 0.25;         // the length of one step, in quarter notes
    bool   shortenLast = false;         // AUTO: a bar that is not a whole number of steps ends with a shorter step (else: silence)
    float  attack = 0.0f, decay = 0.3f, shuffle = 0.0f;
    PatternMode patternMode = PatternMode::selected;
    bool   autoSwitchDisabled = false;
};

/** Gate sequencer with up to 32 steps, ties, shuffle, attack/decay envelope and four switchable patterns (the step size, the length and the time signature are free, see PatternLayout). */
class GateSequencer
{
public:
    explicit GateSequencer (PatternMemory& memory) : mem (memory) {}

    void prepare (double sampleRate);
    void reset() noexcept;

    /** Per block. Safe with any timing (stopped transport, missing PPQ, odd tempos). */
    void beginBlock (const BlockTiming& timing, const GateBlockParams& params) noexcept;

    /** Advance one sample (sampleIndex = index inside the current block); returns the gate envelope 0..1. */
    float tick (int sampleIndex) noexcept;

    /** The step that plays (1..kMaxSteps), or 0 while the transport is stopped and in the silent end of a bar. */
    int getCurrentStep() const noexcept { return currentStep; }

    /** How the pattern is laid out for the block that was begun last. */
    const PatternLayout& getLayout() const noexcept { return layout; }

    /** True if the block that was begun last started after a loop or a jump of the position (not at a transport start). */
    bool jumpedInBlock() const noexcept { return jumped; }

private:
    void evaluatePattern() noexcept;
    void seedPatternChain (PatternMode mode) noexcept;
    int playedPattern() const noexcept;
    bool stepOn (int step) const noexcept;
    bool tieOn (int step) const noexcept;

    PatternMemory& mem;
    GateBlockParams params;
    PatternLayout layout;

    // per-block derived values
    double sampleRate = 44100.0;
    double barsBase = 0.0;      // position in the cycle, in samples, at the start of the block (playing)
    double samplesPerBar = 88200.0, cycleLength = 88200.0, stepLengthExact = 5512.5;
    double stepLength = 5512.0, halfStep = 2756.0, shuffleOffset = 0.0;
    float  attackLength = 220.0f, decayLength = 220.0f;
    bool   playing = false, wasPlaying = false, parked = false, jumped = false;
    float  openStep = 0.01f;
    double expectedPpq = 0.0;   // where the position should be at the start of the next block if the transport runs on

    // state
    double freePosition = 0.0;
    int    currentStep = 1, lastStep = -1;
    int    patternNumber = 0, previousPattern = 0, playingPattern = 0;   // the chain, the one that was last evaluated, the one that plays
    bool   tied = false;
    float  decayCounter = 0.0f, attackCounter = 0.0f, startOffset = 0.0f, lastEnvelope = 0.0f;
};
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <utility>

#include <juce_core/juce_core.h>

#include "Macros.h"

namespace ug
{
/** The animator (PLAN_generators.md 6.3): it moves the morph puck along a path, so the macros move over time. A path is a closed curve over the pad, described by a PHASE from 0 to 1 (one
    trip round it); the puck is where the phase says. What decides the phase is the AnimatorEngine below, which the audio thread runs once per block. No JUCE objects other than strings. */
namespace animator
{
constexpr float kMinHz = 0.02f;
constexpr float kMaxHz = 5.0f;

/** "Square", "Circle", ... (path 0 to kNumAnimatorPaths - 1). */
juce::String pathName (int path);

/** The puck at a phase of a path: x and y from 0 to 1 (0, 0 is the top left corner). The phase wraps (any value is fine); every path is continuous, so phase 1 is where phase 0 was. */
std::pair<float, float> pointAt (int path, double phase) noexcept;

/** The puck for the settings: the path as shaped by the settings (see Shape), run backwards when `reverse` is set. */
std::pair<float, float> position (const AnimatorSettings& settings, double phase) noexcept;

/** The settings with every value limited to its range and kept to four decimals (as the preset file keeps them). */
AnimatorSettings sanitised (AnimatorSettings settings) noexcept;

constexpr float kMinSize = 0.05f;
constexpr float kMaxStretch = 0.9f;

/** The shape of the path on the pad, worked out from the settings (makeShape). The path is drawn on the pad (the base curve, centred on the middle of the pad), flipped, made wider or taller
    (stretch), made smaller (size), turned (rotate) and moved, in that order, and it never leaves the pad:
    - SIZE is a share of the largest the path can be at this stretch and rotation (100 % touches the pad's edges: a turned square shrinks to fit, so it stays at 100 %);
    - MOVE is a share of the room the path has left on each side (0 centred, 1 or -1 against that edge), so there is none at 100 %.
    It is cheap to use (`at`) and a little dearer to make (a few hundred points), so it is made when the settings change. */
struct Shape
{
    int path = 0;
    bool reverse = false, flip = false, plain = true;   // plain: no size, stretch, rotation, move or flip: the path is as it is drawn
    double start = 0.0;                                 // how far along the path a trip begins (0 to 1)

    float m00 = 1.0f, m01 = 0.0f, m10 = 0.0f, m11 = 1.0f;   // from a point of the path (relative to the middle of the pad) to where it is, relative to `centre`
    float centreX = 0.5f, centreY = 0.5f;                   // where the middle of the shape is on the pad
    float cosA = 1.0f, sinA = 0.0f;                         // the rotation
    float halfX = 0.5f, halfY = 0.5f;                       // the frame round the path: half its width and height in its own (turned) axes
    float baseHalfX = 0.5f, baseHalfY = 0.5f;               // the same for the path as it is drawn
    float fit = 1.0f;                                       // 1 or less: what keeps it inside the pad at SIZE 100 %
    float roomPosX = 0.0f, roomNegX = 0.0f, roomPosY = 0.0f, roomNegY = 0.0f;   // how far it can move to the right, left, down and up

    /** The puck at a phase of a trip (0 to 1, any value wraps): REVERSE and START applied, then the shape. Inside the pad. */
    std::pair<float, float> at (double phase) const noexcept;
    /** The place on the pad of a point of the frame (lx and ly from the middle of the frame, in its own axes, in pad units). */
    std::pair<float, float> framePoint (float lx, float ly) const noexcept;
};

Shape makeShape (const AnimatorSettings& settings) noexcept;

/** What the settings become when the shape's middle is put at a place of the pad (x and y 0 to 1); when it is turned so that its rotation handle (above the frame) points at a place of
    the pad, optionally in steps of `snapDegrees` (0: any angle); and when the frame's lower right corner is pulled to a place of the pad (`keepRatio`: only SIZE changes, else the stretch follows too). */
AnimatorSettings movedTo (const AnimatorSettings& settings, float padX, float padY) noexcept;
AnimatorSettings rotatedTo (const AnimatorSettings& settings, float padX, float padY, float snapDegrees = 0.0f) noexcept;
AnimatorSettings scaledTo (const AnimatorSettings& settings, float padX, float padY, bool keepRatio) noexcept;
/** The shape put back to how the path is drawn (the path, direction, speed and mode stay; so does where a trip starts unless `includeStart`). */
AnimatorSettings plainShape (AnimatorSettings settings, bool includeStart = false) noexcept;

/** How many bars a trip takes for a trip length (index 0 to kNumTripLengths - 1): 1/4, 1/2, 1, 2, 4, 8, 16 and 32. */
double tripBars (int index) noexcept;
/** "1/4 bar", "1 bar", "4 bars". */
juce::String tripText (int index);
/** "0.25 Hz". */
juce::String hzText (float hz);
/** The speed as the slider shows it (the trip length when synced, else the rate). */
juce::String speedText (const AnimatorSettings& settings);
/** A rate kept to four decimals (as the preset file keeps it) and within range. */
float quantisedHz (float hz) noexcept;

/** What the animator needs to know about a block of audio. */
struct Block
{
    bool playing = false;       // the host (or the Standalone's transport) is running and gave a position
    double bars = 0.0;          // the position at the start of the block, in bars of the time signature (valid when playing)
    double blockBars = 0.0;     // the length of the block in bars (at the tempo and signature)
    double blockSeconds = 0.0;  // the length of the block in seconds
    int pattern = 1;            // the pattern that plays now (1 to 4)
};

/** The animator's clock. The phase is a pure function of the block's position while the host plays (FOLLOW: bars / trip length), so a loop, a jump or an offline render always gives the same
    puck; while it is stopped, or when the trip is free (Hz), a clock counts on instead. RETRIGGER measures from the moment the pattern changed or the transport started; FREEZE holds the phase
    it had. Audio thread; no allocation. */
class Engine
{
public:
    /** Moves on by one block and returns the phase (0 to 1, before REVERSE). While `enabled` is false nothing moves and the last phase is returned. */
    double advance (const AnimatorSettings& settings, const Block& block, bool enabled) noexcept;

    double getPhase() const noexcept { return current; }
    void reset() noexcept { *this = Engine(); }

private:
    bool primed = false, wasOn = false, wasPlaying = false, wasFrozen = false;
    int lastPattern = 0;
    AnimatorMode lastMode = AnimatorMode::follow;
    double anchorBars = 0.0;     // RETRIGGER: where, in bars, the path started
    double clockBars = 0.0;      // the clock of a synced trip while stopped (bars since the start)
    double clockSeconds = 0.0;   // the clock of a free trip
    double held = 0.0;           // FREEZE: the phase that is held
    double current = 0.0;
};
} // namespace animator
} // namespace ug

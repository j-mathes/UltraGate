// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <vector>

#include <juce_core/juce_core.h>

#include "ParameterSpec.h"

namespace ug
{
/** The macros (PLAN_generators.md section 6.1): eight knobs, each driving any number of controls. The value of a macro is a parameter (p374 to p381); what it drives is
    the MACRO LAYER, which belongs to the preset: the names of the macros and the assignments (a control, the macro that drives it and an amount).

    A macro is a modulation on top of the stored value: `effective = clamp (stored + amount * macro)`. A macro at 0 leaves the sound as it is stored, so a preset with
    no macros plays as it always did, and assigning a control changes nothing you hear. A control has at most one macro. No JUCE objects other than the string and
    var types: this is the same in the plug-in, in a preset file and in the tests. */

struct MacroAssignment
{
    int param = 0;          // the control (a parameter index; see macros::isTarget)
    int macro = 0;          // 0 to kNumMacros - 1
    float amount = 0.0f;    // -1 to 1: how far the macro at 1 moves the control, as a share of its travel (the sign is the direction)

    bool operator== (const MacroAssignment& o) const noexcept { return param == o.param && macro == o.macro && amount == o.amount; }
};

constexpr int kNumCorners = 4;   // the corners of the morph pad: 1 top left, 2 top right, 3 bottom left, 4 bottom right

/** The morph (PLAN_generators.md 6.2): four snapshots of the eight macro values, one in each corner of a pad, and a puck (the parameters Morph X and Y) that blends them. A macro that the
    puck drives has the value the puck makes of its four corner values, whatever its own dial says; the others keep their dials. Off, nothing is morphed. It belongs to the macro layer, so
    it is saved with the preset and the session and is one undo step like the rest. The puck's place is not here: it is two parameters (a host can automate it). */
struct MorphSettings
{
    bool enabled = false;                 // the puck drives the macros in `mask`
    uint32_t mask = (1u << kNumMacros) - 1u;   // which macros it drives (a bit for each; the morph switches of the panel)
    std::array<std::array<float, kNumMacros>, kNumCorners> snapshot {};   // snapshot[corner][macro], 0 to 1

    /** True when it is as a new preset has it: off, every macro switched on, every snapshot at 0. */
    bool isDefault() const noexcept;
    bool drives (int macro) const noexcept   { return enabled && macro >= 0 && macro < kNumMacros && ((mask >> macro) & 1u) != 0u; }

    bool operator== (const MorphSettings& o) const noexcept { return enabled == o.enabled && mask == o.mask && snapshot == o.snapshot; }
    bool operator!= (const MorphSettings& o) const noexcept { return ! (*this == o); }
};

/** How the animator keeps time (PLAN_generators.md 6.3). FOLLOW runs on, locked to the host's bar position while the host plays (and free while it is stopped). RETRIGGER starts the
    path again when the pattern changes or the transport starts. FREEZE holds the puck where it is. */
enum class AnimatorMode { follow, retrigger, freeze };

constexpr int kNumAnimatorPaths = 12;
constexpr int kNumTripLengths = 8;   // the lengths of a trip round a path that SYNC offers, in bars (see animator::tripBars)

/** The animator's settings (the on / off switch is the parameter Animator): the path the puck travels, which way, how fast, and the SHAPE of the path on the pad (its size, stretch, rotation,
    place and where a trip starts). They belong to the macro layer, so they are saved with the preset and the session and are one undo step like the rest. */
struct AnimatorSettings
{
    int path = 1;                           // 0 to kNumAnimatorPaths - 1 (animator::pathName)
    bool reverse = false;
    bool sync = true;                       // a trip takes a number of bars of the time signature (`bars`), or runs free at `hz`
    int bars = 4;                           // index of the trip lengths: 1/4, 1/2, 1, 2, 4, 8, 16 and 32 bars
    float hz = 0.25f;                       // free: trips per second, 0.02 to 5
    AnimatorMode mode = AnimatorMode::follow;

    // The shape (animator::Shape): the path is made smaller, stretched, turned and moved on the pad, and always stays inside it.
    float size = 1.0f;                      // 0.05 to 1: how large, of the largest the path can be at this stretch and rotation
    float stretch = 0.0f;                   // -0.9 to 0.9: above 0 it is wider than tall, below 0 taller than wide (before it is turned)
    float rotate = 0.0f;                    // degrees, -180 to 180, clockwise
    float moveX = 0.0f, moveY = 0.0f;       // -1 to 1: where it sits in the room it has on the pad (0 centred, 1 or -1 against an edge)
    float start = 0.0f;                     // 0 to 1: how far along the path a trip begins
    bool flip = false;                      // mirrored left to right
    bool locked = false;                    // the shape is locked: nothing on the pad or in the panel changes it

    /** True when it is as a new preset has it. */
    bool isDefault() const noexcept;
    /** True when the path is as it is drawn (no size, stretch, rotation, move or flip; where it starts is not part of this). */
    bool isPlainShape() const noexcept { return size == 1.0f && stretch == 0.0f && rotate == 0.0f && moveX == 0.0f && moveY == 0.0f && ! flip; }

    bool operator== (const AnimatorSettings& o) const noexcept
    {
        return path == o.path && reverse == o.reverse && sync == o.sync && bars == o.bars && hz == o.hz && mode == o.mode && size == o.size && stretch == o.stretch
               && rotate == o.rotate && moveX == o.moveX && moveY == o.moveY && start == o.start && flip == o.flip && locked == o.locked;
    }
    bool operator!= (const AnimatorSettings& o) const noexcept { return ! (*this == o); }
};

struct MacroLayer
{
    std::array<juce::String, kNumMacros> names;   // an empty name is the default, "Macro n"
    std::vector<MacroAssignment> assignments;     // at most one for a control; kept in the order they were made
    MorphSettings morph;                          // the morph pad (see above)
    AnimatorSettings animator;                    // what moves the puck (see above)

    bool isEmpty() const noexcept;
    /** The assignment of a control, or nullptr. */
    const MacroAssignment* find (int param) const noexcept;
    /** How many controls a macro drives. */
    int countFor (int macro) const noexcept;

    bool operator== (const MacroLayer& o) const noexcept { return names == o.names && assignments == o.assignments && morph == o.morph && animator == o.animator; }
    bool operator!= (const MacroLayer& o) const noexcept { return ! (*this == o); }
};

namespace macros
{
constexpr int kMaxNameLength = 16;

/** Whether a macro can drive this control: the continuous knobs (the gate's attack, decay, shuffle and gain, and for each channel the delay feedback and level, the
    filter cutoff, resonance and LFO depth, the mod rate, depth and width, the four EQ settings, the channel gain, pan and LFO to pan). Types, switches, the
    pattern and the delay time and LFO rate (which are steps while they are synced) are not. */
bool isTarget (int param) noexcept;

/** "Macro 3". */
juce::String defaultName (int macro);
/** The macro's own name, or the default one. */
juce::String displayName (const MacroLayer& layer, int macro);
/** A name as it is kept: trimmed and limited in length. */
juce::String cleanName (const juce::String& name);

/** What a macro at `macro` (0 to 1) makes of a stored value. */
float effective (float stored, float amount, float macro) noexcept;

/** The amount a new assignment starts with: the macro at 1 takes the control from its stored value to the far end of its travel (up, unless it is already in the upper half). */
float defaultAmount (float stored) noexcept;

/** Assigns the control to a macro with an amount (replacing what the control had). False if the control is not a target or the macro is out of range. */
bool assign (MacroLayer& layer, int param, int macro, float amount);
/** True if the control had an assignment and it was removed. */
bool unassign (MacroLayer& layer, int param);
/** Removes everything a macro drives; true if there was something. */
bool clearMacro (MacroLayer& layer, int macro);

/** The default set: eight macros named for what they drive, assigned over the controls of the sound with the amounts that go with their stored values. */
MacroLayer defaultLayer (const std::array<float, kNumParams>& stored);
/** The controls of the default set, one for each macro (see defaultLayer). */
const std::array<int, kNumMacros>& defaultTargets() noexcept;

/** "Decay, Ch1 Filter Cutoff, ..." for the status line: the names of what a macro drives, at most `limit` of them (and "and n more"). */
juce::String describeTargets (const MacroLayer& layer, int macro, int limit = 4);

/** The layer as the preset file keeps it (`names` only when one is set, `assignments` with the control's id, the macro 1 to 8 and the amount, `morph` when it is not the default), or void when it is empty. */
juce::var toVar (const MacroLayer& layer);
/** Reads it back; what is not valid (an unknown control, a macro out of range, a second assignment of a control) is left out. Returns false for something that is not a layer. */
bool fromVar (const juce::var& value, MacroLayer& layer);
} // namespace macros

/** The morph pad's arithmetic and the snapshots' edits (no JUCE objects beyond the var type). */
namespace morph
{
/** The place of a corner (0 to 3) on the pad: x and y are 0 or 1 (corner 0 is the top left, 1 the top right, 2 the bottom left, 3 the bottom right). */
constexpr float cornerX (int corner) noexcept { return static_cast<float> (corner % 2); }
constexpr float cornerY (int corner) noexcept { return static_cast<float> (corner / 2); }

/** How much each corner counts at a place of the pad (x and y 0 to 1; limited to that): the bilinear weights (1-x)(1-y), x(1-y), (1-x)y and xy. They are never negative and add up to 1,
    and at a corner that corner counts fully. */
std::array<float, kNumCorners> weights (float x, float y) noexcept;

/** The value of a macro at a place of the pad: the corners' values weighted by `weights`. */
float blend (const MorphSettings& morph, int macro, float x, float y) noexcept;

/** Gives a snapshot new random values (all eight, whether the macros are switched on or not): each a hash of the seed, 0 to 1. The same seed gives the same snapshot. */
void randomise (MorphSettings& morph, int corner, uint64_t seed) noexcept;
/** Stores the eight values in a snapshot. */
void store (MorphSettings& morph, int corner, const std::array<float, kNumMacros>& values) noexcept;
/** Puts every snapshot back to 0. */
void clearSnapshots (MorphSettings& morph) noexcept;
} // namespace morph
} // namespace ug

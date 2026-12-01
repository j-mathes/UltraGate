// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>

#include <juce_core/juce_core.h>

// Parameter model for UltraGate.
//
// Every parameter is a normalised 0..1 value. Index N is exposed to the host
// as the parameter id "pNNN" (e.g. "p045" = Gate Gain). Switches are bool
// parameters; enumerations keep their fixed 0.25 / 0.5 / 0.75 codes and are
// decoded with ONE consistent set of thresholds (the decoders below).
namespace ug
{
inline constexpr int kNumLegacyParams = 113;     // p000..p112: the gate and effect parameters (the legacy set), their ids never change
inline constexpr int kNumSteps    = 16;          // steps of the legacy patterns, and the cells of one grid row
inline constexpr int kMaxSteps    = 32;          // steps in a pattern (ids for 33..64 are left for a later release)
inline constexpr int kNumPatterns = 4;
inline constexpr int kPatternBlock = 2 * kMaxSteps;   // the parameters of one pattern: its steps, then its ties
inline constexpr int kFirstCellParam = 118;
inline constexpr int kFirstMacroParam = kFirstCellParam + kNumPatterns * kPatternBlock;   // 374: after the cells of the patterns
inline constexpr int kNumMacros   = 8;                 // the macros (Macros.h): their values are parameters p374..p381
inline constexpr int kFirstPuckParam = kFirstMacroParam + kNumMacros;   // 382: the morph puck's X and Y (Macros.h, the morph)
inline constexpr int kNumParams   = kFirstPuckParam + 3;   // 385: Morph X, Morph Y and the animator's on / off

namespace idx
{
    inline constexpr int activePattern     = 41;
    inline constexpr int attack            = 42;
    inline constexpr int decay             = 43;
    inline constexpr int shuffle           = 44;
    inline constexpr int gateGain          = 45;
    inline constexpr int routing           = 46;
    inline constexpr int patternMode       = 47;
    inline constexpr int midiSwitching     = 48;
    inline constexpr int disableAutoSwitch = 49;
    inline constexpr int doubleSpeed       = 54;   // the legacy 2x speed: no longer used, a legacy preset is converted (see convertLegacyPatterns)

    // The pattern timing (after the 113 legacy parameters): the size of a step, its feel, whether the length follows the bar, the length and what
    // happens to a bar that is not a whole number of steps.
    inline constexpr int stepSize          = 113;
    inline constexpr int stepFeel          = 114;
    inline constexpr int lengthMode        = 115;  // 0 = AUTO (as many steps as fit the bar), 1 = FREE
    inline constexpr int patternLength     = 116;
    inline constexpr int barFit            = 117;  // 0 = whole steps only, 1 = the last step is cut at the bar line

    // The steps and ties of the four patterns: 118..373, 64 per pattern (32 steps, then 32 ties).
    constexpr int patternStep (int p, int n) noexcept { return kFirstCellParam + (p - 1) * kPatternBlock + (n - 1); }              // p = 1..4, n = 1..32
    constexpr int patternTie (int p, int n) noexcept  { return kFirstCellParam + (p - 1) * kPatternBlock + kMaxSteps + (n - 1); }

    // The macro values (0..1): macro n = 1..8. A macro at 0 changes nothing (see Macros.h).
    constexpr int macro (int n) noexcept { return kFirstMacroParam + (n - 1); }

    // The morph puck (0..1 on both axes; the corners are 1 top left, 2 top right, 3 bottom left, 4 bottom right): where it is on the pad. At the top left is its default.
    inline constexpr int puckX = kFirstPuckParam;
    inline constexpr int puckY = kFirstPuckParam + 1;
    // The animator (Animator.h): on or off. While it is on it moves the puck along a path and the puck parameters are not used.
    inline constexpr int animatorOn = kFirstPuckParam + 2;

    // The original's way of keeping the patterns (16-bit masks), which only presets and sessions of the original format still use.
    constexpr int step (int n) noexcept       { return n; }        // n = 1..16
    constexpr int tie (int n) noexcept        { return 16 + n; }   // n = 1..16
    constexpr int savedSteps (int p) noexcept { return 32 + p; }   // pattern p = 1..4
    constexpr int savedTies (int p) noexcept  { return 36 + p; }   // pattern p = 1..4

    enum Fx : int { fxDelay = 0, fxFilter = 1, fxMod = 2, fxEq = 3 };
    constexpr int fxOn (int chain, int fx) noexcept { return (chain == 0 ? 50 : 55) + fx; }

    // Offsets inside a chain block (chain 0 = indices 60..81, chain 1 = 90..111).
    enum ChainOffset : int
    {
        syncFactor = 0,   delayMode,   delayTime,   delayFeedback,  delayVolume,
        filterType,       filterCutoff, filterReso,  filterLfo,
        modType,          modRate,      modDepth,    modWidth,
        eqBass,           eqMid,        eqTreble,    eqDrive,
        chanGain,         chanPan,      chanLfoPan,  chanLfoMode,    chanLfoRate
    };
    constexpr int chain (int c, int offset) noexcept { return (c == 0 ? 60 : 90) + offset; }
}

// ---------------------------------------------------------------------------
// Enumerations and their decoders
// ---------------------------------------------------------------------------
enum class RoutingMode { normal, passthru, bypass };
enum class PatternMode { selected, oneToTwo, threeToFour, oneToFour };
enum class FilterMode  { lowPass, highPass, bandPass };
enum class ModType     { chorus, flanger, phaser };

constexpr RoutingMode decodeRouting (float v) noexcept
{
    return v < 0.4f ? RoutingMode::normal : (v < 0.6f ? RoutingMode::passthru : RoutingMode::bypass);
}

constexpr PatternMode decodePatternMode (float v) noexcept
{
    return v < 0.2f ? PatternMode::selected
         : v < 0.4f ? PatternMode::oneToTwo
         : v < 0.6f ? PatternMode::threeToFour : PatternMode::oneToFour;
}

constexpr FilterMode decodeFilterMode (float v) noexcept
{
    return v < 0.35f ? FilterMode::lowPass : (v < 0.65f ? FilterMode::highPass : FilterMode::bandPass);
}

constexpr ModType decodeModType (float v) noexcept
{
    return v < 0.4f ? ModType::chorus : (v < 0.6f ? ModType::flanger : ModType::phaser);
}

/** Active-pattern value (n / 10) -> pattern number 1..4. */
constexpr int decodePatternNumber (float v) noexcept
{
    const int n = static_cast<int> (v * 10.0f + 0.5f);
    return n < 1 ? 1 : (n > 4 ? 4 : n);
}

/** Channel LFO sync length in bars (nearest of the 0.25 / 0.5 / 0.75 / 1.0 codes -> 1, 2, 4, 8). */
constexpr int decodeLfoSyncBars (float v) noexcept
{
    return v < 0.375f ? 1 : (v < 0.625f ? 2 : (v < 0.875f ? 4 : 8));
}

/** Delay sync factor: codes 0.25 / 0.375 / 0.5 / 0.75 give x1 / x1.5 / x2 / x3 (= 4 * value). */
constexpr float decodeDelayMultiplier (float v) noexcept { return 4.0f * v; }

// --- The pattern timing -------------------------------------------------------------------------------------------------------------
enum class StepSize { quarter, eighth, sixteenth, thirtySecond, sixtyFourth };
enum class StepFeel { straight, triplet, dotted };

constexpr int decodeStepSizeIndex (float v) noexcept { return v < 0.125f ? 0 : (v < 0.375f ? 1 : (v < 0.625f ? 2 : (v < 0.875f ? 3 : 4))); }
constexpr StepSize decodeStepSize (float v) noexcept { return static_cast<StepSize> (decodeStepSizeIndex (v)); }
constexpr float encodeStepSize (StepSize size) noexcept { return 0.25f * static_cast<float> (static_cast<int> (size)); }

constexpr StepFeel decodeStepFeel (float v) noexcept { return v < 0.25f ? StepFeel::straight : (v < 0.75f ? StepFeel::triplet : StepFeel::dotted); }
constexpr float encodeStepFeel (StepFeel feel) noexcept { return 0.5f * static_cast<float> (static_cast<int> (feel)); }

/** The length of a step in quarter notes: 1/16 is 0.25, a triplet takes two thirds of that and a dotted step one and a half times. */
constexpr double stepLengthInQuarters (StepSize size, StepFeel feel) noexcept
{
    const double base = size == StepSize::quarter ? 1.0 : size == StepSize::eighth ? 0.5 : size == StepSize::sixteenth ? 0.25
                      : size == StepSize::thirtySecond ? 0.125 : 0.0625;
    return feel == StepFeel::triplet ? base * 2.0 / 3.0 : (feel == StepFeel::dotted ? base * 1.5 : base);
}

/** The pattern length 1..kMaxSteps (FREE mode) as a parameter value and back. */
constexpr int decodePatternLength (float v) noexcept
{
    const int n = 1 + static_cast<int> (v * static_cast<float> (kMaxSteps - 1) + 0.5f);
    return n < 1 ? 1 : (n > kMaxSteps ? kMaxSteps : n);
}

constexpr float encodePatternLength (int n) noexcept
{
    return static_cast<float> (n < 1 ? 0 : (n > kMaxSteps ? kMaxSteps - 1 : n - 1)) / static_cast<float> (kMaxSteps - 1);
}

// "Cycler" helpers used by the editor (the click-to-cycle state machines of the delay time and the LFO rate)
float nextCycleCode (float v) noexcept;            // 0.25 -> 0.5 -> 0.75 -> 1.0 -> 0.25 (delay time, LFO rate)
float nextRoutingCode (float v) noexcept;          // Normal -> Passthru -> Bypass -> Normal
float nextPatternModeCode (float v) noexcept;      // Selected -> 1>2 -> 3>4 -> 1>4 -> Selected

struct MultiplierBits { bool dotted; bool doubled; };
MultiplierBits decodeMultiplierBits (float v) noexcept;
float encodeMultiplierBits (bool dotted, bool doubled) noexcept;   // 0.25 / 0.375 / 0.5 / 0.75

// ---------------------------------------------------------------------------
// Parameter plumbing
// ---------------------------------------------------------------------------
juce::String paramId (int index);
int indexFromId (const juce::String& id) noexcept;                  // -1 if not a UltraGate id
/** The value a setting has in "Init". The legacy pattern parameters 1..40 and the 2x speed are not used any more, so they
    start at 0; the factory pattern lives in the pattern parameters. */
float defaultValue (int index) noexcept;
/** The value a missing setting had in the original format (the factory "program 1"): only used to read a preset or session of that format. */
float legacyDefaultValue (int index) noexcept;
bool isBoolParameter (int index) noexcept;
/** Reserved indices carry no user-visible setting (they keep the program layout compatible). */
bool isReservedParameter (int index) noexcept;

/** Whether an index is a setting of one of the two effect chains (22 settings each): which chain (0 or 1) and which setting of it (the offsets of idx::chain). */
bool chainOf (int index, int& chain, int& offset) noexcept;

/** The steps and ties of the four patterns (indices 118 and up). */
constexpr bool isCellParameter (int index) noexcept       { return index >= kFirstCellParam && index < kFirstMacroParam; }
/** The values of the eight macros. */
constexpr bool isMacroParameter (int index) noexcept      { return index >= kFirstMacroParam && index < kFirstPuckParam; }
/** The morph puck's two coordinates. */
constexpr bool isPuckParameter (int index) noexcept       { return index == idx::puckX || index == idx::puckY; }
/** The animator's on / off switch. */
constexpr bool isAnimatorParameter (int index) noexcept   { return index == idx::animatorOn; }
/** The legacy pattern parameters (live steps and ties, the stored patterns, and 2x speed). They are still parameters, so the
    ids stay, but nothing in the plug-in uses them any more: a preset or session in the original format is converted when it is
    read (convertLegacyPatterns) and they are 0 afterwards. */
constexpr bool isLegacyPatternParameter (int index) noexcept { return (index >= 1 && index <= 40) || index == idx::doubleSpeed; }

/** Which cell a pattern parameter is: its pattern (1..4), whether it is a tie and its number (1..kMaxSteps). */
struct CellRef { int pattern; bool isTie; int number; };
constexpr CellRef cellOf (int index) noexcept
{
    const int offset = index - kFirstCellParam;
    const int inPattern = offset % kPatternBlock;
    return { offset / kPatternBlock + 1, inPattern >= kMaxSteps, inPattern % kMaxSteps + 1 };
}

/** The step pattern: the steps and ties of the four patterns, which one is active and the timing they are played at. These are the
    values "keep my patterns" leaves alone when a preset is loaded. */
constexpr bool isPatternParameter (int index) noexcept
{
    return isCellParameter (index) || index == idx::activePattern || (index >= idx::stepSize && index <= idx::barFit);
}

/** Turns the values of a preset or session in the original format (16 steps, kept in the live steps and ties of the active pattern
    and 16-bit masks of the others, and 2x speed) into the pattern parameters: every pattern gets its steps and ties, the step size is 1/16
    (1/32 with 2x speed), the length is AUTO (FREE, 16 steps, with 2x speed), and the legacy parameters are cleared. */
void convertLegacyPatterns (std::array<float, kNumParams>& values) noexcept;

/** Makes the values of a preset or session in the original format complete: the original parameters that are missing get the factory values. */
void setLegacyDefaults (std::array<float, kNumParams>& values) noexcept;

/** Spreads the steps and ties of all four patterns over a new grid: the step with index i (from 0) moves to round (i * factor), and the
    steps that land past newSteps are dropped. Several steps landing on one become one (a tie is kept). Used when the user changes the
    step size (factor = old step / new step, which keeps every step where it is in time) or the length (factor = new length / old length). */
void resamplePatterns (std::array<float, kNumParams>& values, double factor, int newSteps) noexcept;
juce::String parameterName (int index);

/** Clean, human readable text for a parameter value (also used by the editor).
    freeRunning only matters for the delay time and the channel LFO rate: when their sync mode is "free" the value is
    shown in seconds / as a plain percentage instead of as a tempo or bar label. */
juce::String formatParameterValue (int index, float value, bool freeRunning = false);
/** Compact variant for dial readouts (falls back to the full text). */
juce::String formatParameterValueShort (int index, float value);
juce::String beatLabel (float delayTimeValue);     // "1/4", "1/2", "3/4", "1"
juce::String barsLabel (float lfoRateValue);       // "1 Bar", "2 Bars", ...
} // namespace ug

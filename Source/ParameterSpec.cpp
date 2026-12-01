// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "ParameterSpec.h"

#include <cmath>

#include <juce_audio_basics/juce_audio_basics.h>

namespace ug
{
namespace
{
    // Default values of the 113 legacy parameters (indices 0..112). Only the legacy format uses them as such;
    // see legacyDefaultValue and defaultValue.
    constexpr float kDefaults[kNumLegacyParams] =
    {
        // 0 reserved, 1..16 steps
        0.0f,
        1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f,
        // 17..32 ties
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        // 33..40 pattern memory (step masks 1..4, tie masks 1..4, value = mask / 100000)
        0.00001f, 0.30583f, 0.23405f, 0.17553f, 0.0f, 0.17476f, 0.2048f, 0.07168f,
        // 41 active pattern, 42 attack, 43 decay, 44 shuffle, 45 gain, 46 routing, 47 pattern mode,
        // 48 midi switching, 49 disable auto switching
        0.1f, 0.0f, 0.3f, 0.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f,
        // 50..53 chain-1 FX on, 54 double speed, 55..58 chain-2 FX on, 59 reserved
        1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,
        // 60..81 chain 1
        0.25f, 0.0f, 0.25f, 0.25f, 0.15f, 0.25f, 0.12f, 0.0f, 0.05f, 0.0f, 0.3f,
        0.5f, 0.6f, 0.0f, 0.4f, 0.55f, 0.03f, 0.6f, 0.0f, 0.0f, 0.0f, 0.25f,
        // 82..89 reserved
        0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
        // 90..111 chain 2
        0.25f, 0.0f, 0.5f, 0.25f, 0.4f, 0.5f, 0.5f, 0.0f, 0.0f, 0.75f, 0.07f,
        0.05f, 0.87f, 0.5f, 0.5f, 0.5f, 0.0f, 0.6f, 0.99f, 0.0f, 0.0f, 0.5f,
        // 112 reserved
        0.0f
    };

    bool isReserved (int index) noexcept
    {
        return index == 0 || index == 59 || (index >= 82 && index <= 89) || index == 112;
    }

    juce::String percent (float v)
    {
        return juce::String (juce::roundToInt (v * 100.0f)) + " %";
    }

    juce::String gainDb (float linearGain)
    {
        if (linearGain < 0.0005f)
            return "-inf dB";

        return juce::String (juce::Decibels::gainToDecibels (linearGain), 1) + " dB";
    }

    /** 2 -> "2", 1.5 -> "1.5" */
    juce::String trimmedNumber (float v)
    {
        auto s = juce::String (v, 2);
        while (s.endsWithChar ('0'))
            s = s.dropLastCharacters (1);
        if (s.endsWithChar ('.'))
            s = s.dropLastCharacters (1);
        return s;
    }

    juce::String patternModeText (PatternMode m)
    {
        switch (m)
        {
            case PatternMode::selected:    return "Selected";
            case PatternMode::oneToTwo:    return juce::String (juce::CharPointer_UTF8 ("1 \xE2\x86\x92 2"));
            case PatternMode::threeToFour: return juce::String (juce::CharPointer_UTF8 ("3 \xE2\x86\x92 4"));
            case PatternMode::oneToFour:   return juce::String (juce::CharPointer_UTF8 ("1 \xE2\x86\x92 4"));
        }
        return {};
    }

    const char* const kChainNames[22] =
    {
        "Delay Sync Factor", "Delay Time Mode", "Delay Time", "Delay Feedback", "Delay Volume",
        "Filter Type", "Filter Cutoff", "Filter Resonance", "Filter LFO Depth",
        "Mod Type", "Mod Rate", "Mod Depth", "Mod Width",
        "EQ Bass", "EQ Mid", "EQ Treble", "EQ Drive",
        "Channel Gain", "Channel Pan", "Channel LFO to Pan", "Channel LFO Mode", "Channel LFO Rate"
    };
} // namespace

bool chainOf (int index, int& chain, int& offset) noexcept
{
    if (index >= 60 && index <= 81)  { chain = 0; offset = index - 60; return true; }
    if (index >= 90 && index <= 111) { chain = 1; offset = index - 90; return true; }
    return false;
}

// ---------------------------------------------------------------------------
// Cycler / encoding helpers
// ---------------------------------------------------------------------------
float nextCycleCode (float v) noexcept
{
    const int current = juce::jlimit (0, 3, juce::roundToInt (v * 4.0f) - 1);
    return 0.25f * static_cast<float> (((current + 1) % 4) + 1);
}

float nextRoutingCode (float v) noexcept
{
    const int next = (static_cast<int> (decodeRouting (v)) + 1) % 3;
    return 0.25f * static_cast<float> (next + 1);
}

float nextPatternModeCode (float v) noexcept
{
    const int next = (static_cast<int> (decodePatternMode (v)) + 1) % 4;
    return 0.25f * static_cast<float> (next);
}

MultiplierBits decodeMultiplierBits (float v) noexcept
{
    if (v < 0.3f) return { false, false };
    if (v < 0.4f) return { true,  false };
    if (v < 0.6f) return { false, true };
    return { true, true };
}

float encodeMultiplierBits (bool dotted, bool doubled) noexcept
{
    return doubled ? (dotted ? 0.75f : 0.5f) : (dotted ? 0.375f : 0.25f);
}

// ---------------------------------------------------------------------------
// Ids, names, defaults
// ---------------------------------------------------------------------------
juce::String paramId (int index)
{
    return "p" + juce::String (index).paddedLeft ('0', 3);
}

int indexFromId (const juce::String& id) noexcept
{
    if (id.length() != 4 || id[0] != 'p')
        return -1;

    int value = 0;
    for (int i = 1; i < 4; ++i)
    {
        const auto c = id[i];
        if (c < '0' || c > '9')
            return -1;
        value = value * 10 + (c - '0');
    }
    return value < kNumParams ? value : -1;
}

namespace
{
    // The stored patterns of "program 1" (16-bit masks, as the legacy format kept them): pattern 1 is the live steps, 2 to 4 the stored ones.
    constexpr uint32_t kFactorySteps[kNumPatterns] = { 0, 30583, 23405, 17553 };   // pattern 1: see kDefaults 1..16
    constexpr uint32_t kFactoryTies[kNumPatterns]  = { 0, 17476, 20480, 7168 };

    bool factoryCell (const CellRef& cell) noexcept
    {
        if (cell.number > kNumSteps)
            return false;

        const int bit = cell.number - 1;

        if (cell.pattern == 1)
            return ! cell.isTie && kDefaults[idx::step (cell.number)] > 0.5f;

        const uint32_t mask = (cell.isTie ? kFactoryTies : kFactorySteps)[cell.pattern - 1];
        return ((mask >> bit) & 1u) != 0u;
    }
}

float legacyDefaultValue (int index) noexcept
{
    return (index >= 0 && index < kNumLegacyParams) ? kDefaults[index] : 0.0f;
}

float defaultValue (int index) noexcept
{
    if (index < 0 || index >= kNumParams)
        return 0.0f;

    if (isCellParameter (index))
        return factoryCell (cellOf (index)) ? 1.0f : 0.0f;

    if (isMacroParameter (index) || isPuckParameter (index) || isAnimatorParameter (index))
        return 0.0f;   // a macro at 0 changes nothing; the puck starts at the first corner; the animator is off

    if (isLegacyPatternParameter (index))
        return 0.0f;

    switch (index)
    {
        case idx::stepSize:      return encodeStepSize (StepSize::sixteenth);
        case idx::stepFeel:      return encodeStepFeel (StepFeel::straight);
        case idx::lengthMode:    return 0.0f;
        case idx::patternLength: return encodePatternLength (16);
        case idx::barFit:        return 0.0f;
        default: break;
    }

    return kDefaults[index];
}

void setLegacyDefaults (std::array<float, kNumParams>& values) noexcept
{
    for (int i = 0; i < kNumLegacyParams; ++i)
        if (isLegacyPatternParameter (i))
            values[static_cast<size_t> (i)] = kDefaults[i];
}

void convertLegacyPatterns (std::array<float, kNumParams>& values) noexcept
{
    const auto at = [&values] (int index) -> float& { return values[static_cast<size_t> (index)]; };
    const auto stored = [&] (int index) { return static_cast<uint32_t> (std::lround (at (index) * 100000.0f)) & 0xFFFFu; };

    // The legacy format kept the steps of the active pattern as the live steps and ties, and the others as 16-bit masks.
    const int active = decodePatternNumber (at (idx::activePattern));

    for (int p = 1; p <= kNumPatterns; ++p)
    {
        uint32_t steps = 0, ties = 0;

        if (p == active)
        {
            for (int n = 1; n <= kNumSteps; ++n)
            {
                if (at (idx::step (n)) > 0.5f) steps |= 1u << (n - 1);
                if (at (idx::tie (n)) > 0.5f)  ties  |= 1u << (n - 1);
            }
        }
        else
        {
            steps = stored (idx::savedSteps (p));
            ties = stored (idx::savedTies (p));
        }

        for (int n = 1; n <= kMaxSteps; ++n)
        {
            at (idx::patternStep (p, n)) = n <= kNumSteps && ((steps >> (n - 1)) & 1u) != 0u ? 1.0f : 0.0f;
            at (idx::patternTie (p, n))  = n <= kNumSteps && ((ties >> (n - 1)) & 1u) != 0u ? 1.0f : 0.0f;
        }
    }

    // 2x speed played the 16 steps twice per bar: sixteen 1/32 steps, starting from the beginning of the project.
    const bool doubled = at (idx::doubleSpeed) > 0.5f;
    at (idx::stepSize) = encodeStepSize (doubled ? StepSize::thirtySecond : StepSize::sixteenth);
    at (idx::stepFeel) = encodeStepFeel (StepFeel::straight);
    at (idx::lengthMode) = doubled ? 1.0f : 0.0f;
    at (idx::patternLength) = encodePatternLength (16);
    at (idx::barFit) = 0.0f;

    for (int i = 0; i < kNumLegacyParams; ++i)
        if (isLegacyPatternParameter (i))
            at (i) = 0.0f;
}

void resamplePatterns (std::array<float, kNumParams>& values, double factor, int newSteps) noexcept
{
    newSteps = juce::jlimit (1, kMaxSteps, newSteps);

    for (int p = 1; p <= kNumPatterns; ++p)
    {
        uint32_t steps = 0, ties = 0;
        for (int n = 1; n <= kMaxSteps; ++n)
        {
            const int target = static_cast<int> (std::lround (static_cast<double> (n - 1) * factor));
            if (target >= newSteps)
                continue;

            if (values[static_cast<size_t> (idx::patternStep (p, n))] > 0.5f) steps |= 1u << target;
            if (values[static_cast<size_t> (idx::patternTie (p, n))] > 0.5f)  ties  |= 1u << target;
        }

        for (int n = 1; n <= kMaxSteps; ++n)
        {
            values[static_cast<size_t> (idx::patternStep (p, n))] = ((steps >> (n - 1)) & 1u) != 0u ? 1.0f : 0.0f;
            values[static_cast<size_t> (idx::patternTie (p, n))]  = ((ties >> (n - 1)) & 1u) != 0u ? 1.0f : 0.0f;
        }
    }
}

bool isReservedParameter (int index) noexcept
{
    return isReserved (index);
}

bool isBoolParameter (int index) noexcept
{
    if (isCellParameter (index)) return true;                      // the steps and ties of the patterns
    if (index == idx::lengthMode || index == idx::barFit) return true;
    if (isAnimatorParameter (index)) return true;
    if (index >= 1 && index <= 32) return true;                    // legacy steps and ties
    if (index >= 48 && index <= 58) return true;                   // midi/auto/FX-on/double speed
    int chain = 0, offset = 0;
    if (chainOf (index, chain, offset))
        return offset == idx::delayMode || offset == idx::chanLfoMode;
    return false;
}

juce::String parameterName (int index)
{
    if (isCellParameter (index))
    {
        const auto cell = cellOf (index);
        return "Pattern " + juce::String (cell.pattern) + (cell.isTie ? " Tie " : " Step ") + juce::String (cell.number);
    }

    if (isMacroParameter (index))
        return "Macro " + juce::String (index - kFirstMacroParam + 1);

    if (index == idx::puckX) return "Morph X";
    if (index == idx::puckY) return "Morph Y";
    if (index == idx::animatorOn) return "Animator";

    if (index >= 1 && index <= 16)  return "Step " + juce::String (index);
    if (index >= 17 && index <= 32) return "Tie " + juce::String (index - 16);
    if (index >= 33 && index <= 36) return "Pattern " + juce::String (index - 32) + " Steps (memory)";
    if (index >= 37 && index <= 40) return "Pattern " + juce::String (index - 36) + " Ties (memory)";

    switch (index)
    {
        case idx::activePattern:     return "Active Pattern";
        case idx::attack:            return "Gate Attack";
        case idx::decay:             return "Gate Decay";
        case idx::shuffle:           return "Gate Shuffle";
        case idx::gateGain:          return "Gate Gain";
        case idx::routing:           return "Gate Routing";
        case idx::patternMode:       return "Pattern Mode";
        case idx::midiSwitching:     return "MIDI Pattern Switching";
        case idx::disableAutoSwitch: return "Disable Auto Pattern Switching";
        case idx::doubleSpeed:       return "Double Gate Speed (not used)";
        case idx::stepSize:          return "Step Size";
        case idx::stepFeel:          return "Step Feel";
        case idx::lengthMode:        return "Pattern Length Mode";
        case idx::patternLength:     return "Pattern Length";
        case idx::barFit:            return "Bar Fit";
        default: break;
    }

    static const char* const fxNames[4] = { "Delay", "Filter", "Mod", "EQ" };
    for (int c = 0; c < 2; ++c)
        for (int fx = 0; fx < 4; ++fx)
            if (index == idx::fxOn (c, fx))
                return "Ch" + juce::String (c + 1) + " " + fxNames[fx] + " On";

    int chain = 0, offset = 0;
    if (chainOf (index, chain, offset))
        return "Ch" + juce::String (chain + 1) + " " + kChainNames[offset];

    return "Reserved " + juce::String (index);
}

// ---------------------------------------------------------------------------
// Text
// ---------------------------------------------------------------------------
juce::String beatLabel (float v)
{
    static const char* const labels[4] = { "1/4", "1/2", "3/4", "1" };
    return labels[juce::jlimit (0, 3, juce::roundToInt (v * 4.0f) - 1)];
}

juce::String barsLabel (float v)
{
    const int bars = decodeLfoSyncBars (v);
    return juce::String (bars) + (bars == 1 ? " Bar" : " Bars");
}

namespace
{
    /** "0.50 steps", "1.00 step": singular only for exactly one. */
    juce::String stepsText (float steps)
    {
        const auto text = juce::String (steps, 2);
        return text + (text == "1.00" ? " step" : " steps");
    }
}

juce::String formatParameterValue (int index, float v, bool freeRunning)
{
    if (isCellParameter (index))
        return v > 0.5f ? "On" : "Off";

    if (isMacroParameter (index) || isPuckParameter (index))
        return percent (v);

    if (isAnimatorParameter (index))
        return v > 0.5f ? "On" : "Off";

    if (index >= 1 && index <= 32)
        return v > 0.5f ? "On" : "Off";

    if (index >= 33 && index <= 40)
        return juce::String (juce::roundToInt (v * 100000.0f));

    switch (index)
    {
        case idx::stepSize:
        {
            static const char* const sizes[5] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
            return sizes[decodeStepSizeIndex (v)];
        }
        case idx::stepFeel:
            return decodeStepFeel (v) == StepFeel::straight ? "Straight" : (decodeStepFeel (v) == StepFeel::triplet ? "Triplet" : "Dotted");
        case idx::lengthMode:        return v > 0.5f ? "Free" : "Auto";
        case idx::patternLength:     return juce::String (decodePatternLength (v)) + (decodePatternLength (v) == 1 ? " step" : " steps");
        case idx::barFit:            return v > 0.5f ? "Last step shortened" : "Whole steps";
        case idx::activePattern:     return "Pattern " + juce::String (decodePatternNumber (v));
        case idx::attack:            return stepsText (v);
        case idx::decay:             return stepsText (2.0f * v);
        case idx::shuffle:           return percent (v);
        case idx::gateGain:          return gainDb (2.0f * v);
        case idx::patternMode:       return patternModeText (decodePatternMode (v));
        case idx::routing:
            switch (decodeRouting (v))
            {
                case RoutingMode::normal:   return "Normal";
                case RoutingMode::passthru: return "Passthru";
                case RoutingMode::bypass:   return "Bypass";
            }
            break;
        case idx::midiSwitching:
        case idx::disableAutoSwitch:
        case idx::doubleSpeed:       return v > 0.5f ? "On" : "Off";
        default: break;
    }

    for (int c = 0; c < 2; ++c)
        for (int fx = 0; fx < 4; ++fx)
            if (index == idx::fxOn (c, fx))
                return v > 0.5f ? "On" : "Off";

    int chain = 0, offset = 0;
    if (chainOf (index, chain, offset))
    {
        switch (offset)
        {
            case idx::syncFactor:     return "x" + trimmedNumber (decodeDelayMultiplier (v));
            case idx::delayMode:      return v < 0.5f ? "Tempo Sync" : "Free";
            case idx::delayTime:      return freeRunning ? juce::String (v, 2) + " s"
                                                         : juce::String (v, 2) + " | " + beatLabel (v) + " beat";
            case idx::delayFeedback:
            case idx::delayVolume:
            case idx::filterReso:
            case idx::filterLfo:
            case idx::modRate:
            case idx::modDepth:
            case idx::modWidth:
            case idx::eqDrive:
            case idx::chanLfoPan:     return percent (v);
            case idx::filterType:
                switch (decodeFilterMode (v))
                {
                    case FilterMode::lowPass:  return "Low-pass";
                    case FilterMode::highPass: return "High-pass";
                    case FilterMode::bandPass: return "Band-pass";
                }
                break;
            case idx::filterCutoff:   return juce::String (juce::roundToInt (4000.0f * v)) + " Hz";
            case idx::modType:
                switch (decodeModType (v))
                {
                    case ModType::chorus:  return "Chorus";
                    case ModType::flanger: return "Flanger";
                    case ModType::phaser:  return "Phaser";
                }
                break;
            case idx::eqBass:
            case idx::eqMid:
            case idx::eqTreble:
            case idx::chanGain:       return gainDb (2.0f * v);
            case idx::chanPan:        return "L " + percent (v) + " / R " + percent (1.0f - v);
            case idx::chanLfoMode:    return v < 0.5f ? "Bar Sync" : "Free";
            case idx::chanLfoRate:    return freeRunning ? percent (v) : percent (v) + " | " + barsLabel (v);
            default: break;
        }
    }

    return isReserved (index) ? juce::String ("Reserved") : juce::String (v, 2);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------
juce::String formatParameterValueShort (int index, float v)
{
    if (index == idx::attack) return juce::String (v, 2);
    if (index == idx::decay)  return juce::String (2.0f * v, 2);

    int chain = 0, offset = 0;
    if (chainOf (index, chain, offset))
    {
        switch (offset)
        {
            case idx::delayTime:   return juce::String (v, 2);
            case idx::chanLfoRate: return percent (v);
            case idx::chanPan:
            {
                const int side = juce::roundToInt ((v - 0.5f) * 200.0f);   // left weight = pan, right weight = 1 - pan
                return side == 0 ? juce::String ("C") : (side > 0 ? "L " : "R ") + juce::String (std::abs (side));
            }
            default: break;
        }
    }

    return formatParameterValue (index, v);
}
} // namespace ug

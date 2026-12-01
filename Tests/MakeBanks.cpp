// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "MakeBanks.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "ParameterSpec.h"
#include "PluginProcessor.h"
#include "PresetLibrary.h"
#include "Randomizer.h"
#include "Settings.h"

namespace ug::tools
{
namespace
{
constexpr double kRate = 48000.0;
constexpr int kBlock = 512;

struct PlayHead : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (120.0);
        info.setPpqPosition (ppq);
        info.setIsPlaying (true);
        info.setTimeSignature (juce::AudioPlayHead::TimeSignature { 4, 4 });
        info.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
        return info;
    }

    double ppq = 0.0;
};

struct Stats
{
    bool finite = true;
    float peak = 0.0f, maxRms = 0.0f, depth = 0.0f;
};

/** Plays six bars of a steady saw wave through the plug-in with these settings (and this macro layer) and measures the last five. */
Stats render (UltraGateAudioProcessor& proc, const PresetValues& values, const MacroLayer& layer = {})
{
    proc.previewMacroLayer (layer);   // before the values: nothing of the previous candidate's layer is left

    for (int i = 0; i < kNumParams; ++i)
        proc.apvts.getParameter (paramId (i))->setValueNotifyingHost (values[static_cast<size_t> (i)]);

    proc.prepareToPlay (kRate, kBlock);
    PlayHead playHead;
    proc.setPlayHead (&playHead);

    Stats stats;
    std::vector<float> rms;
    juce::AudioBuffer<float> buffer (2, kBlock);
    juce::MidiBuffer midi;
    double phase = 0.0;
    uint32_t noise = 12345u;
    const double ppqPerBlock = kBlock / kRate * 2.0;
    const int blocks = static_cast<int> (24.0 / ppqPerBlock), skip = static_cast<int> (4.0 / ppqPerBlock);

    for (int b = 0; b < blocks; ++b)
    {
        for (int i = 0; i < kBlock; ++i)
        {
            noise = noise * 1664525u + 1013904223u;
            const float hiss = (static_cast<float> (noise >> 8) / 16777216.0f - 0.5f) * 0.06f;
            const float saw = 0.25f * static_cast<float> (2.0 * (phase - std::floor (phase)) - 1.0);
            phase += 220.0 / kRate;
            buffer.setSample (0, i, saw + hiss);
            buffer.setSample (1, i, saw - hiss);
        }

        midi.clear();
        proc.processBlock (buffer, midi);

        double sum = 0.0;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < kBlock; ++i)
            {
                const float v = buffer.getSample (ch, i);
                if (! std::isfinite (v))
                    stats.finite = false;

                if (b >= skip)
                {
                    stats.peak = std::max (stats.peak, std::abs (v));
                    sum += static_cast<double> (v) * v;
                }
            }

        if (b >= skip)
            rms.push_back (static_cast<float> (std::sqrt (sum / (2.0 * kBlock))));

        playHead.ppq += ppqPerBlock;
    }

    proc.setPlayHead (nullptr);

    for (float r : rms)
        stats.maxRms = std::max (stats.maxRms, r);

    if (stats.maxRms > 0.0f && ! rms.empty())
        stats.depth = static_cast<float> (std::count_if (rms.begin(), rms.end(), [&] (float r) { return r < 0.35f * stats.maxRms; }))
                      / static_cast<float> (rms.size());

    return stats;
}

/** True when a pattern that the preset plays (the selected one, or those of its chain) has fewer than three steps on in its 16: too sparse to be a rhythm. */
bool playsSparsePattern (const PresetValues& v)
{
    int first = 1, last = 1;

    switch (decodePatternMode (v[static_cast<size_t> (idx::patternMode)]))
    {
        case PatternMode::selected:    break;
        case PatternMode::oneToTwo:    last = 2; break;
        case PatternMode::threeToFour: first = 3; last = 4; break;
        case PatternMode::oneToFour:   last = 4; break;
    }

    for (int p = first; p <= last; ++p)
    {
        int steps = 0;
        for (int n = 1; n <= 16; ++n)
            steps += v[static_cast<size_t> (idx::patternStep (p, n))] > 0.5f ? 1 : 0;

        if (steps < 3)
            return true;
    }

    return false;
}

const char* rejection (const Stats& s)
{
    if (! s.finite)         return "not finite";
    if (s.peak >= 0.99f)    return "clips";
    if (s.maxRms < 0.03f)   return "too quiet";
    if (s.depth < 0.06f)    return "barely gates";
    if (s.depth > 0.96f)    return "almost silent";
    return nullptr;
}

/** The Motion bank's extra test: with the puck held at a corner the sound must still be there and must not clip (it may gate however it likes). */
const char* cornerRejection (const Stats& s)
{
    if (! s.finite)         return "corner not finite";
    if (s.peak >= 0.99f)    return "corner clips";
    if (s.maxRms < 0.03f)   return "corner too quiet";
    return nullptr;
}

/** The motion layer of a Motion preset, from the seed: the default macros (Decay, Shuffle, Cutoff, Reso, Delay, Feedback, Delay 2, Gain) over the sound, four random
    snapshots, the morph on for macros 1 to 7 (the level, Gain, is left alone, so the preset keeps its loudness), and the animator on a path. */
MacroLayer motionLayer (const PresetValues& values, uint64_t seed)
{
    auto layer = macros::defaultLayer (values);
    layer.morph.enabled = true;
    layer.morph.mask = (1u << (kNumMacros - 1)) - 1u;

    for (int corner = 0; corner < kNumCorners; ++corner)
        morph::randomise (layer.morph, corner, seed);

    const auto unit = [seed] (uint64_t key) { return randomUnit (seed, 9100u + key); };
    static constexpr int barChoices[8] = { 1, 2, 2, 3, 3, 4, 4, 5 };   // 1/2 bar to 8 bars
    static constexpr float hzChoices[4] = { 0.1f, 0.15f, 0.25f, 0.4f };

    auto& a = layer.animator;
    a.path = std::min (kNumAnimatorPaths - 1, static_cast<int> (unit (0) * kNumAnimatorPaths));
    a.reverse = unit (1) < 0.3;
    a.sync = unit (2) >= 0.12;
    a.bars = barChoices[std::min (7, static_cast<int> (unit (3) * 8.0))];
    a.hz = hzChoices[std::min (3, static_cast<int> (unit (4) * 4.0))];
    a.mode = unit (5) < 0.7 ? AnimatorMode::follow : AnimatorMode::retrigger;
    return layer;
}

/** "Rose 4, reversed, 2 bars, follows the bar" for the description. */
juce::String describeMotion (const AnimatorSettings& a)
{
    return animator::pathName (a.path) + (a.reverse ? " (reversed)" : "") + ", " + animator::speedText (a) + ", "
           + (a.mode == AnimatorMode::follow ? "locked to the bar" : "restarting with the pattern");
}

// ---- names, tags and descriptions ---------------------------------------------------------------------------------------------------------
struct Features
{
    int steps = 0, ties = 0;
    float density = 0.0f, decay = 0.0f, shuffle = 0.0f, feedback = 0.0f, cutoff = 0.5f, spread = 0.0f;
    bool delayOn = false, filterOn = false, chain = false;
    std::array<std::array<bool, 4>, 2> fx {};
    PatternMode mode = PatternMode::selected;
};

Features featuresOf (const PresetValues& v)
{
    using namespace idx;
    Features f;

    for (int n = 1; n <= 16; ++n)
    {
        const bool on = v[static_cast<size_t> (patternStep (1, n))] > 0.5f;
        f.steps += on ? 1 : 0;
        f.ties += (on && v[static_cast<size_t> (patternTie (1, n))] > 0.5f) ? 1 : 0;
    }

    f.density = static_cast<float> (f.steps) / 16.0f;
    f.decay = v[static_cast<size_t> (decay)];
    f.shuffle = v[static_cast<size_t> (shuffle)];
    f.mode = decodePatternMode (v[static_cast<size_t> (patternMode)]);
    f.chain = f.mode != PatternMode::selected;

    for (int c = 0; c < 2; ++c)
        for (int x = 0; x < 4; ++x)
            f.fx[static_cast<size_t> (c)][static_cast<size_t> (x)] = v[static_cast<size_t> (fxOn (c, x))] > 0.5f;

    float lowestCutoff = 1.0f;
    for (int c = 0; c < 2; ++c)
    {
        if (f.fx[static_cast<size_t> (c)][fxDelay])
        {
            f.delayOn = true;
            f.feedback = std::max (f.feedback, v[static_cast<size_t> (chain (c, delayFeedback))]);
        }

        if (f.fx[static_cast<size_t> (c)][fxFilter])
        {
            f.filterOn = true;
            lowestCutoff = std::min (lowestCutoff, v[static_cast<size_t> (chain (c, filterCutoff))]);
        }
    }

    f.cutoff = f.filterOn ? lowestCutoff : 0.5f;
    f.spread = std::abs (v[static_cast<size_t> (chain (0, chanPan))] - v[static_cast<size_t> (chain (1, chanPan))]);
    return f;
}

const std::array<std::vector<const char*>, 9>& adjectivePools()
{
    static const std::array<std::vector<const char*>, 9> pools {{
        /* echo    */ { "Echoing", "Cavernous", "Trailing", "Dubby", "Spacious", "Drifting", "Ghostly", "Distant" },
        /* dark    */ { "Dark", "Muffled", "Smoky", "Hollow", "Dusty", "Midnight", "Deep", "Murky" },
        /* bright  */ { "Bright", "Glass", "Silver", "Crisp", "Crystal", "Sparkling", "Brilliant", "Icy" },
        /* busy    */ { "Busy", "Rapid", "Frantic", "Jittery", "Restless", "Racing", "Tangled", "Dense" },
        /* sparse  */ { "Sparse", "Airy", "Open", "Minimal", "Lazy", "Loose", "Floating", "Spare" },
        /* tight   */ { "Tight", "Snappy", "Sharp", "Staccato", "Clipped", "Short", "Punchy", "Taut" },
        /* long    */ { "Smooth", "Flowing", "Lush", "Velvet", "Warm", "Liquid", "Sustained", "Silky" },
        /* wide    */ { "Wide", "Stereo", "Panoramic", "Spread", "Swirling", "Expansive", "Sweeping", "Broad" },
        /* neutral */ { "Classic", "Modern", "Vintage", "Rubber", "Neon", "Amber", "Cobalt", "Copper", "Electric", "Wooden", "Lunar", "Solar",
                        "Coral", "Crimson", "Faded", "Sunset", "Polar", "Rusty", "Gritty", "Clean", "Golden", "Jade", "Ivory", "Slate" } }};
    return pools;
}

/** Every trait of the sound that has a word list; the neutral list is always one of them, so not every name describes the sound. */
std::vector<int> applicablePools (const Features& f)
{
    std::vector<int> pools;
    if (f.delayOn && f.feedback > 0.55f)            pools.push_back (0);
    if (f.filterOn && f.cutoff < 0.25f)             pools.push_back (1);
    if (f.filterOn && f.cutoff > 0.65f)             pools.push_back (2);
    if (f.density > 0.65f)                          pools.push_back (3);
    if (f.density < 0.35f)                          pools.push_back (4);
    if (f.decay < 0.25f)                            pools.push_back (5);
    if (f.decay > 0.55f)                            pools.push_back (6);
    if (f.spread > 0.5f)                            pools.push_back (7);
    pools.push_back (8);
    pools.push_back (8);
    return pools;
}

struct CategoryInfo
{
    const char* flavour;
    const char* tag;
    std::vector<const char*> nouns;
};

const std::array<CategoryInfo, 14>& categoryInfo()
{
    static const std::array<CategoryInfo, 14> info {{
        { "Straight rhythmic gating with light effects.", "Rhythmic",
          { "Chop", "Stutter", "Trance Gate", "Pump", "Flutter", "Chatter", "Slicer", "Pulse", "Staccato", "Gate Roll", "Hiccup", "Tremolo Cut" } },
        { "A gated pattern carried by the delay.", "Echo",
          { "Echo", "Repeat", "Tape Slap", "Dub Echo", "Ping Pong", "Cascade", "Bounce", "Trail", "Spatial Delay", "Feedback Loop", "Rebound", "Reflection" } },
        { "A gated rhythm with a moving filter.", "Filtered",
          { "Sweep", "Wah", "Squelch", "Formant", "Cutoff Run", "Resonance", "Band Sweep", "Filter Pulse", "Bubble", "Throb", "Vowel", "Closing Door" } },
        { "A gated rhythm with chorus, flanger or phaser movement.", "Movement",
          { "Chorus", "Flange", "Phase Swirl", "Shimmer", "Wobble", "Vibe", "Ripple", "Swirl", "Doubler", "Warble", "Whirl", "Lush Mod" } },
        { "Patterns that follow each other from bar to bar.", "Pattern Chain",
          { "Chain", "Sequence", "Cycle", "Four Bar Loop", "Pattern Run", "Progression", "Switchback", "Relay", "Rotation", "Ladder", "Phrase", "Turnaround" } },
        { "A gate pattern for drums and percussion.", "Percussive",
          { "Kick Gate", "Snare Chop", "Hat Pattern", "Breakbeat", "Rim Groove", "Shuffle Beat", "Tom Roll", "Clap Stutter", "Funk Drums", "Backbeat",
            "Percussion Loop", "Groove Box", "Ghost Notes", "Drum Chop", "Fill Gate", "Pocket" } },
        { "A tight gate for bass lines.", "Low End",
          { "Sub Pulse", "Bass Pump", "Low Chop", "Rubber Bass", "Walking Gate", "Bass Stab", "Growl", "Thump", "Deep Pulse", "Bottom End", "Bass Bounce",
            "Sub Stutter", "Low Roll", "Bass Throb" } },
        { "A rhythmic gate for synth pads, leads and arpeggios.", "Synth",
          { "Pad Gate", "Lead Chop", "Arp Pulse", "Saw Stab", "Pluck Gate", "Trance Synth", "Synth Stutter", "Chord Chop", "Supersaw Pump", "Poly Pulse",
            "Pulse Lead", "Neon Arp", "Pad Slicer", "Sequence Synth", "Lead Stutter", "Analog Chop" } },
        { "A chopped, rhythmic gate for guitar parts.", "Guitar",
          { "Strum Gate", "Chicken Pick", "Palm Mute", "Rhythm Chop", "Tremolo Pick", "Clean Stutter", "Chug", "Funk Strum", "Staccato Riff", "Slap Back",
            "Jangle", "Ambient Pick", "Riff Chop", "Power Chop" } },
        { "A rhythmic gate for pianos and electric keys.", "Keys",
          { "Piano Chop", "Rhodes Pulse", "Organ Stab", "Clav Funk", "Chord Stutter", "Keys Gate", "Comp Pattern", "Wurli Tremolo", "Stab Chords",
            "Bell Pulse", "Mallet Gate", "Synth Keys" } },
        { "A phrase-cutting gate for vocals.", "Vocal",
          { "Vocal Chop", "Choir Stutter", "Talkbox Gate", "Phrase Cut", "Vox Rhythm", "Harmony Pulse", "Breath Gate", "Vocal Stab", "Syllable Chop",
            "Whisper Gate", "Choir Pump", "Glitch Vox" } },
        { "A gate for effects, risers and transitions.", "Effect",
          { "Riser", "Laser", "Sweeper", "Impact Gate", "Stutter FX", "Noise Burst", "Glitch", "Transition", "Zap", "Rewind", "Texture", "Machine Gun" } },
        { "A pattern from the dice: anything can happen.", "Experimental",
          { "Dice Roll", "Chaos", "Lucky Pattern", "Scatter", "Coin Flip", "Wild Card", "Shuffle Mix", "Toss", "Roulette", "Mystery", "Jumble", "Surprise" } },
        { "An all-purpose rhythmic gate.", "Utility",
          { "Utility Gate", "Everyday Chop", "General Rhythm", "Basic Pulse", "Simple Gate", "Plain Groove", "Steady Beat", "Standard Cut", "Easy Rhythm",
            "Neutral Gate", "Quiet Pulse", "Soft Pattern" } } }};
    return info;
}

juce::String effectNames (const Features& f, int channel)
{
    static const char* const names[4] = { "Delay", "Filter", "Mod", "EQ" };
    juce::StringArray on;

    for (int x = 0; x < 4; ++x)
        if (f.fx[static_cast<size_t> (channel)][static_cast<size_t> (x)])
            on.add (names[x]);

    return on.isEmpty() ? juce::String ("dry") : on.joinIntoString (", ");
}

struct Made
{
    juce::String name;
    PresetMeta meta;
    PresetValues values {};
};

struct BankSpec
{
    const char* name;
    const char* description;
    bool wide;
    uint64_t seedBase;
    const char* tag;
    bool motion = false;   // Essentials-style sounds with the macros, the morph snapshots and the animator
};

// How many presets each category gets in each bank (the order of PresetLibrary::categories()): the busy categories, which are also the
// most common in the reference programs, get more. 127 in all, so every preset is a host program (the host sees 128).
constexpr std::array<int, 14> kCounts { 8, 8, 8, 8, 8, 14, 10, 13, 10, 8, 8, 8, 8, 8 };

// The style a wide result is blended with: a related category, so that the blend still makes sense.
constexpr std::array<int, 14> kPartner { 4, 11, 7, 9, 0, 6, 7, 9, 3, 7, 1, 12, 13, 0 };
} // namespace

int makeBanks (const juce::File& outputFolder, bool motionOnly)
{
    const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("ultragate_makebanks_" + juce::Uuid().toString().substring (0, 12));
    const auto scratchSettings = scratch.getChildFile ("settings.xml");
    scratch.createDirectory();
    Settings::setFileOverride (scratchSettings);
    PresetLibrary::setFolderOverride (scratch.getChildFile ("presets"));

    const std::array<BankSpec, 3> allSpecs {{
        { "UltraGate Essentials",
          "127 gate patterns with effect settings, made with the Randomizer at TYPICAL reach for each of the 14 categories (more for Drums, Synths, "
          "Bass and Guitars). Every preset was rendered through the plug-in and kept only when it is audible, does not clip a -12 dBFS test signal and really gates. "
          "Each preset's description lists its seed, so it can be made again.",
          false, 0, "Essentials" },
        { "UltraGate Explorations",
          "127 bolder variations made with the Randomizer at WIDE reach, with Euclidean rhythms and blended styles, for each of the 14 categories. "
          "Every preset was rendered through the plug-in and kept only when it is audible, does not clip a -12 dBFS test signal and really gates. Each preset's "
          "description lists its seed, so it can be made again.",
          true, 5000000, "Explorations" },
        { "UltraGate Motion",
          "127 gate patterns that move by themselves: Randomizer sounds at TYPICAL reach for each of the 14 categories, with the default macros, four random morph "
          "snapshots and the animator running a path over the pad (macros 1 to 7 follow the puck; Gain stays put). Every preset was rendered through the plug-in "
          "and kept only when it is audible, does not clip a -12 dBFS test signal and really gates, and also when the puck sits on each of the four corners. "
          "Each preset's description lists its seed, so it can be made again.",
          false, 9000000, "Motion", true } }};

    std::vector<BankSpec> specs;
    for (const auto& spec : allSpecs)
        if (! motionOnly || spec.motion)
            specs.push_back (spec);

    UltraGateAudioProcessor proc;
    const auto& cats = PresetLibrary::categories();
    const auto& info = categoryInfo();
    const auto& pools = adjectivePools();

    PresetValues init {};
    for (int i = 0; i < kNumParams; ++i)
        init[static_cast<size_t> (i)] = defaultValue (i);

    std::set<std::string> usedNames;

    // a bank made on its own does not repeat the names of the banks that are already there
    if (motionOnly)
        for (const auto& folder : outputFolder.findChildFiles (juce::File::findDirectories, false))
            for (const auto& file : folder.findChildFiles (juce::File::findFiles, false, "*.ugpreset"))
                usedNames.insert (file.getFileNameWithoutExtension().toLowerCase().toStdString());

    std::vector<PresetLibrary::Bundle> bundles;
    std::map<std::string, int> rejects;
    int candidates = 0;
    std::vector<float> peaks;

    for (size_t b = 0; b < specs.size(); ++b)
    {
        const auto& spec = specs[b];
        PresetLibrary::Bundle bundle;
        bundle.name = spec.name;
        bundle.author = "UltraGate";
        bundle.description = spec.description;

        for (int c = 0; c < 14; ++c)
        {
            int accepted = 0;

            for (int attempt = 0; accepted < kCounts[static_cast<size_t> (c)] && attempt < 400; ++attempt)
            {
                RandomizerOptions options;
                options.modules = kDefaultRandomModules;
                options.changeTypes = true;
                options.amount = 1.0f;
                options.reach = spec.wide ? Reach::wide : Reach::typical;
                options.styles = 1u << c;
                options.patterns = 0b1111u;
                options.selectedPatternOnly = false;
                options.seed = 1u + spec.seedBase + static_cast<uint64_t> (c) * 100000u + static_cast<uint64_t> (attempt);

                if (spec.wide)
                {
                    options.euclidean = attempt % 5 < 2;
                    if (attempt % 2 == 1)
                    {
                        options.styles |= 1u << kPartner[static_cast<size_t> (c)];
                        options.combine = Combine::widen;
                    }
                }

                auto values = randomize (init, RandomizerContext {}, options);

                if (playsSparsePattern (values))
                {
                    ++rejects["too sparse"];
                    continue;
                }

                // the Motion bank: the sound moves, with the animator on
                MacroLayer layer;
                if (spec.motion)
                {
                    layer = motionLayer (values, options.seed);
                    values[static_cast<size_t> (idx::animatorOn)] = 1.0f;
                }

                const auto stats = render (proc, values, layer);
                ++candidates;
                peaks.push_back (stats.peak);

                if (const char* why = rejection (stats))
                {
                    ++rejects[why];
                    continue;
                }

                if (spec.motion)
                {
                    const char* cornerWhy = nullptr;

                    for (int corner = 0; corner < kNumCorners && cornerWhy == nullptr; ++corner)
                    {
                        auto held = values;
                        held[static_cast<size_t> (idx::animatorOn)] = 0.0f;
                        held[static_cast<size_t> (idx::puckX)] = morph::cornerX (corner);
                        held[static_cast<size_t> (idx::puckY)] = morph::cornerY (corner);
                        cornerWhy = cornerRejection (render (proc, held, layer));
                    }

                    if (cornerWhy != nullptr)
                    {
                        ++rejects[cornerWhy];
                        continue;
                    }
                }

                const auto f = featuresOf (values);
                const auto& ci = info[static_cast<size_t> (c)];
                const auto usable = applicablePools (f);
                const auto& pool = pools[static_cast<size_t> (usable[static_cast<size_t> (randomUnit (options.seed, 78) * static_cast<double> (usable.size()))])];

                // a name nobody has used yet: a word that fits the sound with a noun of the category
                juce::String name;
                const auto start = static_cast<size_t> (randomUnit (options.seed, 77) * 1000.0);
                for (size_t j = 0; j < ci.nouns.size() * pool.size() && name.isEmpty(); ++j)
                {
                    const juce::String candidate = juce::String (pool[(start + j) % pool.size()]) + " " + ci.nouns[((start / 7) + j / pool.size()) % ci.nouns.size()];
                    if (usedNames.insert (candidate.toLowerCase().toStdString()).second)
                        name = candidate;
                }
                for (size_t j = 0; name.isEmpty(); ++j)
                {
                    const juce::String candidate = juce::String (pools[8][(start + j) % pools[8].size()]) + " " + ci.nouns[j % ci.nouns.size()]
                                                   + (j >= pools[8].size() * ci.nouns.size() ? " " + juce::String (j) : juce::String());
                    if (usedNames.insert (candidate.toLowerCase().toStdString()).second)
                        name = candidate;
                }

                Made made;
                made.values = values;
                made.name = name;
                made.meta.author = "UltraGate";
                made.meta.category = cats[c];

                made.meta.tags.add (ci.tag);
                if (spec.motion)
                {
                    made.meta.tags.add ("Motion");
                    made.meta.tags.add ("Animated");
                }
                if (f.density < 0.35f)                         made.meta.tags.add ("Sparse");
                else if (f.density > 0.65f)                    made.meta.tags.add ("Busy");
                if (f.ties > 0)                                made.meta.tags.add ("Tied");
                if (f.chain)                                   made.meta.tags.add ("Chain");
                if (f.delayOn && f.feedback > 0.5f)            made.meta.tags.add ("Echo");
                if (f.filterOn && f.cutoff < 0.3f)             made.meta.tags.add ("Dark");
                else if (f.filterOn && f.cutoff > 0.65f)       made.meta.tags.add ("Bright");
                if (f.spread > 0.5f)                           made.meta.tags.add ("Wide");
                if (f.shuffle > 0.3f)                          made.meta.tags.add ("Swing");
                if (options.euclidean)                         made.meta.tags.add ("Euclidean");
                made.meta.tags.add (spec.tag);

                juce::String text = juce::String (ci.flavour) + " Pattern 1: " + juce::String (f.steps) + " of 16 steps"
                                  + (f.ties > 0 ? ", " + juce::String (f.ties) + " tied" : juce::String()) + ".";

                if (f.chain)
                {
                    static const char* const chains[] = { "", "1 > 2", "3 > 4", "1 > 4" };
                    text << " Patterns play " << chains[static_cast<int> (f.mode)] << ", a new one each bar.";
                }

                text << " Channel 1: " << effectNames (f, 0) << ". Channel 2: " << effectNames (f, 1) << ". Made by the Randomizer ("
                     << (spec.wide ? "wide" : "typical") << " reach), seed " << juce::String (static_cast<juce::int64> (options.seed)) << ".";

                if (spec.motion)
                    text << " Motion: " << describeMotion (layer.animator) << ".";

                made.meta.description = text;

                PresetInfo preset;
                preset.ref.name = made.name;
                preset.meta = PresetLibrary::cleanInfo (made.meta);
                preset.values = made.values;
                preset.macroLayer = layer;
                bundle.presets.push_back (std::move (preset));
                ++accepted;
            }

            std::cout << spec.name << " / " << cats[c] << ": " << accepted << " of " << kCounts[static_cast<size_t> (c)] << "\n";

            if (accepted < kCounts[static_cast<size_t> (c)])
            {
                std::cout << "FAILED to find enough presets for " << cats[c] << "\n";
                scratch.deleteRecursively();
                return 1;
            }
        }

        bundles.push_back (std::move (bundle));
    }

    // write the banks below the output folder
    outputFolder.createDirectory();
    PresetLibrary::setFolderOverride (outputFolder);

    int problems = 0;
    for (const auto& bundle : bundles)
    {
        const auto written = PresetLibrary::installBundle (bundle, bundle.name, true);
        const auto bank = PresetLibrary::scanBank (bundle.name);
        const bool ok = bank.has_value() && written == static_cast<int> (bundle.presets.size())
                        && bank->presets.size() == bundle.presets.size()
                        && PresetLibrary::exportBank (bundle.name, outputFolder.getChildFile (juce::String (bundle.name) + ".ugbank"));

        std::map<juce::String, int> perCategory;
        if (bank.has_value())
            for (const auto& p : bank->presets)
                ++perCategory[p.meta.category];

        std::cout << bundle.name << ": " << written << " written, " << (bank.has_value() ? static_cast<int> (bank->presets.size()) : 0)
                  << " read back" << (ok ? "" : "  PROBLEM") << "\n  ";
        for (const auto& [category, count] : perCategory)
            std::cout << category << " " << count << "  ";
        std::cout << "\n";
        problems += ok ? 0 : 1;
    }

    std::cout << "candidates rendered: " << candidates << ", rejected:";
    for (const auto& [why, count] : rejects)
        std::cout << " " << why << " " << count << ";";
    std::cout << "\n";

    std::sort (peaks.begin(), peaks.end());
    if (! peaks.empty())
        std::cout << "output peak of all candidates (input peak 0.25 + noise): 10% " << peaks[peaks.size() / 10] << ", median " << peaks[peaks.size() / 2]
                  << ", 90% " << peaks[peaks.size() * 9 / 10] << ", max " << peaks.back() << "\n";

    scratch.deleteRecursively();
    return problems == 0 ? 0 : 1;
}
} // namespace ug::tools

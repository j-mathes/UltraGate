// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- golden output ----------------------------------------------------------------------------------------------------------------
// A refactoring must not change one bit of what the plug-in plays, nor what a timing change does to the patterns. These cases render or
// change fixed sounds and hash the result (FNV-1a over the bits of every float). A hash that differs means the behaviour changed. If a
// change of behaviour is meant (a DSP fix), run the tests, check the new hashes are intended, and copy them into kGolden.
constexpr uint64_t kHashStart = 14695981039346656037ull;

uint64_t hashBits (uint64_t h, float v) noexcept
{
    uint32_t bits = 0;
    std::memcpy (&bits, &v, sizeof bits);
    for (int shift = 0; shift < 32; shift += 8)
        h = (h ^ ((bits >> shift) & 0xffu)) * 1099511628211ull;
    return h;
}

struct GoldenRender
{
    const char* name;
    uint64_t seed;          // 0: the default sound, else the Randomizer's result for it (every module)
    int numerator, denominator;
    double bpm;
    int block;
    bool movement;          // macros, the morph and the animator switched on
};

uint64_t renderGolden (const GoldenRender& c)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, c.block);
    FakePlayHead playHead;
    playHead.bpm = c.bpm;
    playHead.numerator = c.numerator;
    playHead.denominator = c.denominator;
    playHead.sendBarStart = true;
    proc.setPlayHead (&playHead);

    if (c.seed != 0)
    {
        ug::RandomizerValues values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = ug::defaultValue (i);

        ug::RandomizerOptions options;
        options.modules = ug::kAllRandomModules;
        options.seed = c.seed;
        values = ug::randomize (values, ug::RandomizerContext {}, options);

        for (int i = 0; i < ug::kNumParams; ++i)
            setParam (proc, i, values[static_cast<size_t> (i)]);
    }

    if (c.movement)
    {
        proc.applyDefaultMacros();
        proc.setMorphEnabled (true);
        for (int corner = 0; corner < 4; ++corner)
            proc.randomizeSnapshot (corner, 100u + static_cast<uint64_t> (corner));
        proc.setAnimatorEnabled (true);
    }

    const double barQuarters = ug::barLengthInQuarters (c.numerator, c.denominator);
    const double ppqPerBlock = c.block / kSampleRate * c.bpm / 60.0;
    const int blocks = static_cast<int> (std::ceil (2.0 * barQuarters / ppqPerBlock));

    juce::AudioBuffer<float> buffer (2, c.block);
    juce::MidiBuffer midi;
    double phaseLeft = 0.0, phaseRight = 0.0;
    uint64_t hash = kHashStart;

    for (int b = 0; b < blocks; ++b)
    {
        playHead.ppq = b * ppqPerBlock;
        playHead.barStart = std::floor (playHead.ppq / barQuarters) * barQuarters;

        for (int i = 0; i < c.block; ++i)
        {
            buffer.setSample (0, i, 0.5f * static_cast<float> (std::sin (phaseLeft)));
            buffer.setSample (1, i, 0.4f * static_cast<float> (std::sin (phaseRight)));
            phaseLeft += 2.0 * 3.14159265358979 * 220.0 / kSampleRate;
            phaseRight += 2.0 * 3.14159265358979 * 330.0 / kSampleRate;
        }

        midi.clear();
        proc.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < c.block; ++i)
                hash = hashBits (hash, buffer.getSample (ch, i));
    }

    return hash;
}

/** Every parameter that is not a macro (the cells of the patterns included) and the layout that follows from them. */
uint64_t hashPatternState (uint64_t hash, UltraGateAudioProcessor& proc)
{
    for (int i = 0; i < ug::kFirstMacroParam; ++i)
        hash = hashBits (hash, getParam (proc, i));

    const auto layout = proc.currentLayout();
    hash = hashBits (hash, static_cast<float> (layout.steps));
    hash = hashBits (hash, static_cast<float> (layout.stepQuarters));
    hash = hashBits (hash, static_cast<float> (layout.cycleQuarters));
    return hashBits (hash, static_cast<float> (layout.followsBar + 2 * layout.exactFit + 4 * layout.lastStepShortened + 8 * layout.remainder + 16 * layout.capped));
}

/** A run of timing changes from randomised patterns, in a bar of numerator/denominator. */
uint64_t goldenTimingChanges (int numerator, int denominator)
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    playHead.numerator = numerator;
    playHead.denominator = denominator;
    proc.setPlayHead (&playHead);

    juce::AudioBuffer<float> buffer (2, kBlock);
    juce::MidiBuffer midi;
    buffer.clear();
    proc.processBlock (buffer, midi);   // the footer learns the signature

    ug::RandomizerValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);

    ug::RandomizerOptions options;
    options.modules = ug::kAllRandomModules;
    options.seed = 99;
    values = ug::randomize (values, ug::RandomizerContext {}, options);
    for (int i = 0; i < ug::kNumParams; ++i)
        setParam (proc, i, values[static_cast<size_t> (i)]);

    uint64_t hash = hashPatternState (kHashStart, proc);

    const auto apply = [&] (const UltraGateAudioProcessor::TimingChange& change)
    {
        hash = hashBits (hash, proc.changePatternTiming (change) ? 1.0f : 0.0f);
        hash = hashPatternState (hash, proc);
    };

    for (const auto size : { ug::StepSize::quarter, ug::StepSize::eighth, ug::StepSize::sixteenth, ug::StepSize::thirtySecond, ug::StepSize::sixtyFourth })
        for (const auto feel : { ug::StepFeel::straight, ug::StepFeel::triplet, ug::StepFeel::dotted })
        {
            UltraGateAudioProcessor::TimingChange change;
            change.size = size;
            change.feel = feel;
            apply (change);
        }

    for (const int length : { 1, 2, 5, 12, 16, 17, 24, 32, 7, 16 })
    {
        UltraGateAudioProcessor::TimingChange change;
        change.length = length;
        apply (change);
    }

    for (const bool freeLength : { false, true, false })
    {
        UltraGateAudioProcessor::TimingChange change;
        change.freeLength = freeLength;
        apply (change);
    }

    for (const bool shorten : { true, false })
    {
        UltraGateAudioProcessor::TimingChange change;
        change.shortenLast = shorten;
        apply (change);
    }

    UltraGateAudioProcessor::TimingChange both;
    both.size = ug::StepSize::eighth;
    both.feel = ug::StepFeel::triplet;
    both.length = 12;
    apply (both);

    return hash;
}

const std::pair<const char*, uint64_t> kGolden[] =
{
    { "dsp-default",         0x088b5ddc2eaca05cull },
    { "dsp-seed-1",          0x46344c3768cded9bull },
    { "dsp-seed-2",          0xfbab66f7dd8925e4ull },
    { "dsp-seed-3",          0xcb336bf337fe241bull },
    { "dsp-seed-4",          0x20f5ce2e9fb74e82ull },
    { "dsp-seed-5",          0x04f90dd0b39ca378ull },
    { "dsp-seed-6",          0x33f550b6727be478ull },
    { "dsp-seed-7",          0x5d9a918c51757daeull },
    { "dsp-seed-8",          0x5d1f1033c933377dull },
    { "dsp-seed-9",          0x6622ff8625b522b3ull },
    { "dsp-seed-10",         0x387d6553c54f502cull },
    { "dsp-seed-11",         0x89c190b87244806full },
    { "dsp-seed-12",         0x901a3d4797d1307bull },
    { "dsp-default-moving",  0xafe233473dad960aull },
    { "timing-4-4",          0x330b6986e9ddb743ull },
    { "timing-7-8",          0x5117cdc5ccbcfcfaull },
    { "timing-3-4",          0x244ef3b9b2569b75ull },
    { "timing-5-4",          0x7dd20b030857f817ull },
    { "timing-11-16",        0x80fa4896c6237dcaull },
    { "rnd-default",         0xd4181ba2bd69f5f0ull },
    { "rnd-from-sound",      0xd632c892e67e5005ull },
    { "rnd-all-types",       0xdf569018dcb8ba68ull },
    { "rnd-wide-drums",      0x5aebb68c29323a7eull },
    { "rnd-styles-4",        0x358658ed9d471994ull },
    { "rnd-styles-5",        0xeccda6277fb6480eull },
    { "rnd-styles-6",        0xde32f25ed1630968ull },
    { "rnd-half-amount",     0x205024365ff0a731ull },
    { "rnd-patterns",        0x70f26fa97bc51d5aull },
    { "rnd-7-8-pattern-3",   0x1ee2086827b94706ull },
    { "rnd-learned-profile", 0xedbfc401a62aa6f7ull },
    { "rnd-learn",           0xe02df7da7810c6c2ull },
    { "mut-swap",            0x6b82af1ff58122deull },
    { "mut-crossover",       0x43bc7a1c37d6d71cull },
    { "mut-crossover-partner", 0x6aed6c6405c1ffbeull },
    { "mut-swap-half",       0x72aa3ded1e1af889ull },
    { "mut-effects-only",    0x53df3fc40646c92bull },
    { "mut-patterns",        0x6ed30d333920557aull },
    { "mut-7-8",             0xeb2e20c008af1746ull },
    { "gen-randomizer-bank", 0x24bb9c4561242b77ull },
    { "gen-mutate-bank",     0xb5d103116a21511cull },
    { "gen-learn-library",   0xa9e4f70919be9abcull },
};

void checkGolden (const char* name, uint64_t hash)
{
    std::cout << "golden  " << name << "  0x" << juce::String::toHexString (static_cast<juce::int64> (hash)).paddedLeft ('0', 16) << "\n";

    for (const auto& entry : kGolden)
        if (juce::String (entry.first) == name)
        {
            CHECK (entry.second == hash);
            return;
        }

    CHECK (false);   // no golden value yet
}

// ---- the generators: the Randomizer, learning, Mutate and GENERATE BANK -------------------------------------------------------------
// Their random numbers are hashes of the seed, so a seed gives the same sound on every machine, and a refactoring must keep it that way.
uint64_t hashValues (uint64_t h, const ug::RandomizerValues& values) noexcept
{
    for (const float v : values)
        h = hashBits (h, v);
    return h;
}

uint64_t hashText (uint64_t h, const juce::String& text) noexcept
{
    for (const auto* p = text.toRawUTF8(); *p != 0; ++p)
        h = (h ^ static_cast<uint8_t> (*p)) * 1099511628211ull;
    return h;
}

uint64_t hashProfile (uint64_t h, const ug::Profile& profile) noexcept
{
    for (const auto& band : profile.band)
    {
        h = hashBits (h, band.lo);
        h = hashBits (h, band.hi);
        h = hashBits (h, band.skew);
    }

    for (const float chance : profile.chance)
        h = hashBits (h, chance);

    return h;
}

ug::RandomizerValues defaultValues()
{
    ug::RandomizerValues values {};
    for (int i = 0; i < ug::kNumParams; ++i)
        values[static_cast<size_t> (i)] = ug::defaultValue (i);
    return values;
}

ug::RandomizerOptions optionsFor (uint32_t modules, uint64_t seed)
{
    ug::RandomizerOptions options;
    options.modules = modules;
    options.seed = seed;
    return options;
}

void goldenRandomizer()
{
    using namespace ug;
    const auto base = defaultValues();
    const auto start = randomize (base, RandomizerContext {}, optionsFor (kAllRandomModules, 77));   // a sound that is not the default to start from

    const auto run = [&] (const char* name, const RandomizerValues& from, const RandomizerContext& context, const RandomizerOptions& options)
    {
        checkGolden (name, hashValues (kHashStart, randomize (from, context, options)));
    };

    run ("rnd-default", base, {}, optionsFor (kDefaultRandomModules, 1));
    run ("rnd-from-sound", start, {}, optionsFor (kDefaultRandomModules, 1));

    auto all = optionsFor (kAllRandomModules, 2);
    all.changeTypes = true;
    run ("rnd-all-types", start, {}, all);

    auto wide = optionsFor (kDefaultRandomModules, 3);
    wide.reach = Reach::wide;
    wide.styles = 1u << static_cast<int> (Style::drums);
    run ("rnd-wide-drums", start, {}, wide);

    int n = 4;
    for (const auto combine : { Combine::mix, Combine::pickOne, Combine::widen })
    {
        auto options = optionsFor (kDefaultRandomModules, static_cast<uint64_t> (n));
        options.styles = (1u << static_cast<int> (Style::bass)) | (1u << static_cast<int> (Style::synths)) | (1u << static_cast<int> (Style::vocals));
        options.combine = combine;
        run (("rnd-styles-" + juce::String (n)).toRawUTF8(), start, {}, options);
        ++n;
    }

    auto half = optionsFor (kAllRandomModules, 7);
    half.amount = 0.5f;
    run ("rnd-half-amount", start, {}, half);

    auto patterns = optionsFor (moduleBit (rmPattern) | moduleBit (rmPatternMode) | moduleBit (rmTiming), 8);
    patterns.patterns = 15u;
    patterns.selectedPatternOnly = false;
    patterns.euclidean = true;
    patterns.density = 0.6f;
    patterns.ties = 0.3f;
    patterns.accent = 0.8f;
    run ("rnd-patterns", start, {}, patterns);

    RandomizerContext waltz;
    waltz.barQuarters = 3.5;
    waltz.denominator = 8;
    waltz.selectedPattern = 3;
    run ("rnd-7-8-pattern-3", start, waltz, optionsFor (kAllRandomModules, 9));

    // LEARN FROM MY LIBRARY: twelve drum presets of known seeds are the library
    std::array<std::vector<RandomizerValues>, kNumStyles> byStyle;
    auto drums = optionsFor (kAllRandomModules, 0);
    drums.styles = 1u << static_cast<int> (Style::drums);

    for (uint64_t i = 0; i < 12; ++i)
    {
        drums.seed = 100 + i;
        byStyle[static_cast<size_t> (Style::drums)].push_back (randomize (base, RandomizerContext {}, drums));
    }

    const auto learned = learnProfiles (byStyle);
    checkGolden ("rnd-learned-profile", hashProfile (kHashStart, learned.profile[static_cast<size_t> (Style::drums)]));
    CHECK (learned.has (Style::drums) && ! learned.has (Style::bass));

    RandomizerContext learning;
    learning.learned = &learned;
    auto learn = optionsFor (kDefaultRandomModules, 10);
    learn.styles = drums.styles;
    learn.learn = true;
    run ("rnd-learn", start, learning, learn);
}

void goldenMutate()
{
    using namespace ug;
    const auto base = defaultValues();
    const auto current = randomize (base, RandomizerContext {}, optionsFor (kAllRandomModules, 77));

    std::vector<RandomizerValues> sources;
    for (uint64_t i = 0; i < 6; ++i)
        sources.push_back (randomize (base, RandomizerContext {}, optionsFor (kAllRandomModules, 200 + i)));

    const auto run = [&] (const char* name, const RandomizerOptions& options, const MutateSettings& settings, const RandomizerContext& context = {})
    {
        MutateReport report;
        const auto values = mutate (current, context, sources, options, settings, &report);
        auto hash = hashValues (kHashStart, values);
        hash = hashBits (hash, static_cast<float> (report.modules));
        hash = hashBits (hash, static_cast<float> (report.partner));
        hash = hashBits (hash, static_cast<float> (report.usable));
        checkGolden (name, hash);
    };

    MutateSettings swap, crossover, chosen;
    crossover.method = MutateMethod::crossover;
    chosen.method = MutateMethod::crossover;
    chosen.partner = 2;

    run ("mut-swap", optionsFor (kAllRandomModules, 11), swap);
    run ("mut-crossover", optionsFor (kAllRandomModules, 12), crossover);
    run ("mut-crossover-partner", optionsFor (kAllRandomModules, 13), chosen);

    auto half = optionsFor (kAllRandomModules, 14);
    half.amount = 0.5f;
    run ("mut-swap-half", half, swap);

    run ("mut-effects-only", optionsFor (kDefaultRandomModules & ~(moduleBit (rmGate) | moduleBit (rmPattern) | moduleBit (rmPatternMode)), 15), crossover);

    auto patterns = optionsFor (moduleBit (rmPattern), 16);
    patterns.patterns = 15u;
    patterns.selectedPatternOnly = false;
    run ("mut-patterns", patterns, swap);

    RandomizerContext waltz;
    waltz.barQuarters = 3.5;
    waltz.denominator = 8;
    run ("mut-7-8", optionsFor (kAllRandomModules, 17), swap, waltz);
}

/** GENERATE BANK into a bank of its own: the values, names, categories, tags and descriptions of every preset (not the ids and times). */
uint64_t hashGeneratedBank (const ug::GenerateRequest& request, const ug::GenerateSource& source)
{
    const auto result = ug::generateBank (request, source);
    CHECK (result.ok && result.written == request.count);

    uint64_t hash = kHashStart;
    hash = hashText (hash, result.bank);
    hash = hashText (hash, result.firstName);
    hash = hashText (hash, result.lastName);

    if (const auto info = ug::PresetLibrary::scanBank (result.bank))
        for (const auto& preset : info->presets)
        {
            hash = hashText (hash, preset.ref.name);
            hash = hashText (hash, preset.meta.category);
            hash = hashText (hash, preset.meta.tags.joinIntoString ("|"));
            hash = hashText (hash, preset.meta.description);

            for (const float v : preset.values)
                hash = hashBits (hash, v);
        }

    ug::PresetLibrary::deleteBank (result.bank);
    return hash;
}

void goldenGenerateBank()
{
    ug::GenerateSource source;
    source.values = defaultValues();
    source.author = "Golden";
    source.scopeBank = "Starter";

    ug::GenerateRequest request;
    request.prefix = "Gold";
    request.count = 5;
    request.bank = "GoldenGen";
    request.startSeed = 5000;
    request.options.modules = ug::kDefaultRandomModules;
    request.options.styles = 1u << static_cast<int> (ug::Style::bass);
    checkGolden ("gen-randomizer-bank", hashGeneratedBank (request, source));

    request.mutate = true;
    request.startSeed = 6000;
    request.options.styles = 0;
    request.options.modules = ug::kAllRandomModules;
    checkGolden ("gen-mutate-bank", hashGeneratedBank (request, source));

    // what the Randomizer's LEARN would be taught by the fixture library (the ten presets of Tests/fixtures/Starter.ugbank)
    const auto learned = ug::learnProfilesFromLibrary();
    uint64_t hash = kHashStart;
    for (int s = 0; s < ug::kNumStyles; ++s)
    {
        hash = hashBits (hash, static_cast<float> (learned.presets[static_cast<size_t> (s)]));
        hash = hashProfile (hash, learned.profile[static_cast<size_t> (s)]);
    }
    checkGolden ("gen-learn-library", hash);
}

} // namespace

void runGoldenTests (const TestEnv&)
{
    static const GoldenRender renders[] =
    {
        { "dsp-default",        0,  4, 4, 120.0,  512, false },
        { "dsp-seed-1",         1,  4, 4, 120.0,  512, false },
        { "dsp-seed-2",         2,  4, 4,  96.0,  512, false },
        { "dsp-seed-3",         3,  4, 4, 140.0,  512, false },
        { "dsp-seed-4",         4,  4, 4, 128.0,  512, false },
        { "dsp-seed-5",         5,  3, 4, 110.0,  512, false },
        { "dsp-seed-6",         6,  7, 8, 133.0,  512, false },
        { "dsp-seed-7",         7,  5, 4, 100.0,  512, false },
        { "dsp-seed-8",         8, 12, 8, 150.0,  512, false },
        { "dsp-seed-9",         9,  4, 4, 120.0,  100, false },
        { "dsp-seed-10",       10,  4, 4, 120.0, 1024, false },
        { "dsp-seed-11",       11,  4, 4, 120.0,  512, true  },
        { "dsp-seed-12",       12,  6, 8, 118.0,  256, true  },
        { "dsp-default-moving", 0,  4, 4, 120.0,  512, true  },
    };

    for (const auto& c : renders)
    {
        const auto first = renderGolden (c);
        CHECK (first == renderGolden (c));   // repeatable at all
        checkGolden (c.name, first);
    }

    checkGolden ("timing-4-4", goldenTimingChanges (4, 4));
    checkGolden ("timing-7-8", goldenTimingChanges (7, 8));
    checkGolden ("timing-3-4", goldenTimingChanges (3, 4));
    checkGolden ("timing-5-4", goldenTimingChanges (5, 4));
    checkGolden ("timing-11-16", goldenTimingChanges (11, 16));

    goldenRandomizer();
    goldenMutate();
    goldenGenerateBank();
}
} // namespace ugtest

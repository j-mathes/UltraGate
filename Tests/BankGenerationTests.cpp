// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
using ug::GenerateRequest;
using ug::GenerateResult;
using ug::GenerateSource;

// styles: PICK ONE gives one category, MIX the lowest, none the source's (or "Random" when the source has none)
void testGenerateStyles (GenerateSource& source, GenerateResult& result)
{
    using namespace ug;

    GenerateRequest styled;
    styled.prefix = "Styled";
    styled.count = 6;
    styled.startSeed = 5;
    styled.options.styles = (1u << static_cast<int> (Style::bass)) | (1u << static_cast<int> (Style::drums));
    styled.options.combine = Combine::mix;
    result = generateBank (styled, source);
    CHECK (result.ok);
    const auto banksOf = [] (const juce::String& bank) { const auto b = PresetLibrary::scanBank (bank); return b.has_value() ? b->presets : std::vector<PresetInfo>(); };
    bool mixOk = true, tagsOk = true;
    const auto mixed = banksOf (result.bank);
    CHECK (mixed.size() == 6);
    for (const auto& p : mixed)
    {
        mixOk = mixOk && p.meta.category == "Drums";   // Drums (5) is before Bass (6)
        tagsOk = tagsOk && p.meta.tags.contains ("Drums") && p.meta.tags.contains ("Bass") && p.meta.tags.contains ("Generated");
    }
    CHECK (mixOk && tagsOk);

    styled.prefix = "Picked";
    styled.options.combine = Combine::pickOne;
    result = generateBank (styled, source);
    bool oneOfThem = true, bothSeen = false, sawBass = false, sawDrums = false;
    const auto picked = banksOf (result.bank);
    CHECK (picked.size() == 6);
    for (const auto& p : picked)
    {
        oneOfThem = oneOfThem && (p.meta.category == "Bass" || p.meta.category == "Drums");
        sawBass = sawBass || p.meta.category == "Bass";
        sawDrums = sawDrums || p.meta.category == "Drums";
    }
    bothSeen = sawBass && sawDrums;   // six seeds: the pick varies
    CHECK (result.ok && oneOfThem && bothSeen);

    styled.prefix = "Plain";
    styled.options.styles = 0;
    auto bare = source;
    bare.meta = {};
    result = generateBank (styled, bare);
    CHECK (result.ok && PresetLibrary::scanBank (result.bank)->presets[0].meta.category == "Random");
}

// a new seed is made when none is given, and the numbers show in the same order
void testGenerateFreshSeed (GenerateSource& source, GenerateResult& result)
{
    using namespace ug;

    GenerateRequest fresh;
    fresh.prefix = "Fresh";
    fresh.count = 2;
    result = generateBank (fresh, source);
    CHECK (result.ok && result.startSeed != 0 && PresetLibrary::scanBank ("Fresh")->presets.size() == 2);
}

// errors do not write anything
void testGenerateErrors (GenerateSource& source, GenerateResult& result)
{
    using namespace ug;
    namespace G = ug::generate;

    GenerateRequest bad;
    bad.prefix = "Bad";
    bad.count = 0;
    CHECK (! generateBank (bad, source).ok && ! generateBank (bad, source).error.isEmpty());
    bad.count = G::kMaxCount + 1;
    CHECK (! generateBank (bad, source).ok);
    bad.count = 2;
    bad.prefix = " - ";
    CHECK (! generateBank (bad, source).ok);
    bad.prefix = "Bad";
    bad.options.modules = 0;
    CHECK (! generateBank (bad, source).ok);
    bad.options.modules = kDefaultRandomModules;
    bad.newBank = false;
    bad.bank = "No such bank";
    CHECK (! generateBank (bad, source).ok);
    CHECK (! PresetLibrary::listBanks().contains ("Bad") && ! PresetLibrary::listBanks().contains ("No such bank"));
    bad.newBank = true;
    bad.count = G::kMaxCount;
    bad.prefix = "Many";
    result = generateBank (bad, source);
    CHECK (result.ok && result.written == 128 && result.lastName == "Many-128");   // the largest batch; three digits once it passes 99
}

// Mutate batches (0.40.0): the presets are made from the other presets, from sources gathered once, with one seed each
void testGenerateMutateBatches (GenerateSource& source, GenerateResult& result)
{
    using namespace ug;
    namespace G = ug::generate;

    const auto close = [] (const RandomizerValues& a, const RandomizerValues& b)
    {
        for (int i = 0; i < kNumParams; ++i)
            if (std::abs (a[static_cast<size_t> (i)] - b[static_cast<size_t> (i)]) > 1.0e-4f)
                return false;
        return true;
    };

    PresetLibrary::createBank ("MutSrc");
    RandomizerOptions makeOptions;
    for (int i = 0; i < 6; ++i)
    {
        makeOptions.seed = 70 + static_cast<uint64_t> (i);
        PresetMeta m;
        m.category = i < 2 ? "Drums" : "Bass";
        PresetLibrary::save ({ "MutSrc", "Src " + juce::String (i), {} }, randomize (source.values, source.context, makeOptions), &m);
    }

    GenerateSource mutSource = source;
    mutSource.scopeBank = "MutSrc";

    GenerateRequest m;
    m.prefix = "Mixed";
    m.count = 5;
    m.startSeed = 3000;
    m.mutate = true;
    m.mutateSettings.scope = MutateScope::bank;
    m.options.amount = 0.6f;

    // the sources: the chosen bank, the chosen categories, never the loaded preset
    CHECK (collectMutateSources ({}, "MutSrc", MutateScope::bank, 0u).values.size() == 6);
    CHECK (collectMutateSources ({}, "MutSrc", MutateScope::bank, 1u << static_cast<int> (Style::drums)).values.size() == 2);
    CHECK (collectMutateSources ({}, "MutSrc", MutateScope::bank, (1u << static_cast<int> (Style::drums)) | (1u << static_cast<int> (Style::bass))).values.size() == 6);
    CHECK (collectMutateSources ({ "MutSrc", "Src 3", {} }, "MutSrc", MutateScope::bank, 0u).values.size() == 5);
    CHECK (collectMutateSources ({}, "mutsrc", MutateScope::bank, 0u).values.size() == 6);
    CHECK (collectMutateSources ({}, "Missing", MutateScope::bank, 0u).values.empty());
    CHECK (collectMutateSources ({}, "Missing", MutateScope::library, 0u).values.size() >= 6);

    result = generateBank (m, mutSource);
    CHECK (result.ok && result.bank == "Mixed" && result.written == 5 && result.startSeed == 3000);
    const auto made = PresetLibrary::scanBank ("Mixed");
    CHECK (made.has_value() && made->presets.size() == 5);

    if (made.has_value() && made->presets.size() == 5)
    {
        const auto sources = collectMutateSources ({}, "MutSrc", MutateScope::bank, 0u);
        bool same = true, changed = true, tags = true;

        for (int i = 0; i < 5; ++i)
        {
            auto options = m.options;
            options.seed = 3000u + static_cast<uint64_t> (i);
            auto settings = m.mutateSettings;
            settings.partner = -1;
            const auto expected = mutate (source.values, source.context, sources.values, options, settings);   // the same as one MUT with that seed
            const auto& preset = made->presets[static_cast<size_t> (i)];
            same = same && close (preset.values, expected);
            changed = changed && ! close (preset.values, source.values);
            tags = tags && preset.meta.tags.contains ("Generated") && preset.meta.tags.contains ("Mutated") && preset.meta.tags.contains ("Tight")
                   && preset.meta.category == "Drums" && preset.meta.description.contains ("Generated by Mutate (SWAP)")
                   && preset.meta.description.contains ("seed " + juce::String (3000 + i)) && preset.meta.description.contains ("divergence 60 %")
                   && preset.meta.description.contains ("Source Sound");
        }

        CHECK (same && changed && tags);
    }

    // CROSSOVER names its partner; a locked module (not chosen) stays exactly as it is
    m.prefix = "Crossed";
    m.mutateSettings.method = MutateMethod::crossover;
    m.options.modules = moduleBit (rmGate);
    m.options.amount = 1.0f;
    result = generateBank (m, mutSource);
    CHECK (result.ok);
    const auto crossed = PresetLibrary::scanBank (result.bank);
    CHECK (crossed.has_value() && crossed->presets.size() == 5);

    if (crossed.has_value() && crossed->presets.size() == 5)
    {
        std::vector<bool> owned (static_cast<size_t> (kNumParams), false);
        for (const int p : moduleParameters (rmGate))
            owned[static_cast<size_t> (p)] = true;

        bool lockedOk = true, named = true;
        for (const auto& preset : crossed->presets)
        {
            named = named && preset.meta.description.contains ("(CROSSOVER)") && preset.meta.description.contains (", with \"Src ");
            for (int i = 0; i < kNumParams; ++i)
                lockedOk = lockedOk && (owned[static_cast<size_t> (i)] || std::abs (preset.values[static_cast<size_t> (i)] - source.values[static_cast<size_t> (i)]) < 1.0e-4f);
        }

        CHECK (lockedOk && named);
    }

    // the loaded preset is not a source, and the styles choose the sources
    m.prefix = "Drummed";
    m.mutateSettings.method = MutateMethod::swap;
    m.options.styles = 1u << static_cast<int> (Style::drums);
    mutSource.loaded = { "MutSrc", "Src 0", {} };
    result = generateBank (m, mutSource);
    CHECK (result.ok);   // only "Src 1" is left to take from
    const auto drummed = PresetLibrary::scanBank (result.bank);
    CHECK (drummed.has_value() && drummed->presets.size() == 5 && drummed->presets[0].meta.tags.contains ("Drums") && drummed->presets[0].meta.category == "Drums");

    // nothing to take from: an error, and no bank is made
    {
        auto none = mutSource;
        none.scopeBank = "Missing";
        none.loaded = {};
        auto fail = m;
        fail.prefix = "Nothing";
        fail.options.styles = 0;
        CHECK (! generateBank (fail, none).ok && generateBank (fail, none).error.contains ("no other preset") && ! PresetLibrary::listBanks().contains ("Nothing"));

        PresetLibrary::createBank ("Twin");   // a bank whose only preset is the same sound as the current one (as it reads back from the file)
        PresetLibrary::save ({ "Twin", "Same", {} }, source.values, nullptr);
        PresetInfo twin;
        CHECK (PresetLibrary::load ({ "Twin", "Same", {} }, twin));
        none.values = twin.values;
        none.scopeBank = "Twin";
        fail.mutateSettings.scope = MutateScope::bank;
        CHECK (! generateBank (fail, none).ok && generateBank (fail, none).error.contains ("same sound") && ! PresetLibrary::listBanks().contains ("Nothing"));
    }

    const MutateSettings crossover { MutateMethod::crossover, MutateScope::bank, -1 };
    const auto swapText = G::describeOptions (m.options, &m.mutateSettings);
    const auto crossText = G::describeOptions (RandomizerOptions(), &crossover);
    CHECK (swapText.startsWith ("Mutates") && swapText.contains ("DIVERGENCE 100 %") && swapText.contains ("SWAP") && swapText.contains ("bank of the loaded preset") && swapText.contains ("Drums"));
    const MutateSettings plain;
    CHECK (G::describeOptions (RandomizerOptions(), &m.mutateSettings).contains ("DIVERGENCE") && G::describeOptions (RandomizerOptions(), &plain).contains ("whole library"));
    CHECK (crossText.contains ("CROSSOVER") && crossText.contains ("bank of the loaded preset") && ! crossText.contains ("AMOUNT"));

    // the form passes the panel's mode on
    {
        GenerateRequest seen;
        GenerateBankPage::Start start;
        start.prefix = "Form";
        start.mutate = true;
        start.mutateSettings = crossover;
        GenerateBankPage::Actions actions;
        actions.generate = [&] (const GenerateRequest& r) { seen = r; return GenerateResult(); };   // not ok: nothing is made
        GenerateBankPage page (start, actions);
        page.setSize (496, 486);
        CHECK (! page.generateNow() && seen.mutate && seen.mutateSettings.method == MutateMethod::crossover && seen.mutateSettings.scope == MutateScope::bank);
    }
}

// LEARN FROM MY LIBRARY in the library and in a batch (0.40.0): categories with at least 8 presets are learned, and a batch follows what was learned
void testGenerateLearnLibrary (GenerateSource& source, GenerateResult& result)
{
    using namespace ug;

    PresetLibrary::createBank ("Learn");
    for (int i = 0; i < 9; ++i)   // nine Keys presets with a long decay
    {
        auto v = source.values;
        v[static_cast<size_t> (idx::decay)] = 0.80f + 0.004f * static_cast<float> (i);
        PresetMeta m;
        m.category = "Keys";
        PresetLibrary::save ({ "Learn", "Key " + juce::String (i), {} }, v, &m);
    }
    for (int i = 0; i < 3; ++i)   // and three Vocals: too few
    {
        PresetMeta m;
        m.category = "Vocals";
        PresetLibrary::save ({ "Learn", "Voice " + juce::String (i), {} }, source.values, &m);
    }

    const auto learned = learnProfilesFromLibrary();
    const auto keys = static_cast<size_t> (Style::keys), vocals = static_cast<size_t> (Style::vocals);
    CHECK (learned.presets[keys] == 9 && learned.has (Style::keys) && learned.presets[vocals] == 3 && ! learned.has (Style::vocals));
    CHECK (learned.profile[keys].band[bsDecay].lo >= 0.80f && learned.profile[keys].band[bsDecay].hi <= 0.84f);

    const auto text = describeLearned (learned);
    CHECK (text.startsWith ("Learned from:") && text.contains ("Keys 9") && text.contains ("Vocals 3") && text.contains ("Too few"));
    CHECK (describeLearned (LearnedProfiles()).contains ("No category has 8 presets"));

    // a batch with the Keys style: LEARN on follows the learned decay, off the built-in one
    GenerateRequest learnRequest;
    learnRequest.prefix = "Learnt";
    learnRequest.count = 6;
    learnRequest.startSeed = 40;
    learnRequest.options.modules = moduleBit (rmGate);
    learnRequest.options.styles = 1u << static_cast<int> (Style::keys);
    learnRequest.options.learn = true;
    result = generateBank (learnRequest, source);
    CHECK (result.ok);

    const auto decaysOf = [] (const juce::String& bank)
    {
        std::vector<float> decays;
        if (const auto info = PresetLibrary::scanBank (bank))
            for (const auto& p : info->presets)
                decays.push_back (p.values[static_cast<size_t> (idx::decay)]);
        return decays;
    };

    const auto onDecays = decaysOf (result.bank);
    bool allLearned = onDecays.size() == 6;
    for (const auto d : onDecays)
        allLearned = allLearned && d >= 0.80f - 1.0e-3f && d <= 0.84f + 1.0e-3f;
    CHECK (allLearned);

    learnRequest.prefix = "Builtin";
    learnRequest.options.learn = false;
    result = generateBank (learnRequest, source);
    const auto offDecays = decaysOf (result.bank);
    bool allBuiltIn = result.ok && offDecays.size() == 6;
    for (const auto d : offDecays)
        allBuiltIn = allBuiltIn && d <= profileFor (Style::keys).band[bsDecay].hi + 1.0e-3f;
    CHECK (allBuiltIn);

    // Vocals has too few presets, so LEARN keeps its built-in ranges
    learnRequest.prefix = "Voiced";
    learnRequest.options.learn = true;
    learnRequest.options.styles = 1u << static_cast<int> (Style::vocals);
    result = generateBank (learnRequest, source);
    bool vocalsBuiltIn = result.ok;
    for (const auto d : decaysOf (result.bank))
        vocalsBuiltIn = vocalsBuiltIn && d <= profileFor (Style::vocals).band[bsDecay].hi + 1.0e-3f;
    CHECK (vocalsBuiltIn);
}

// the settings: kept per user, only when they differ from the defaults
void testGenerateSettings (const juce::File& settingsFile)
{
    using namespace ug;

    const auto file = settingsFile.getSiblingFile (settingsFile.getFileName() + "_generate.xml");
    file.deleteFile();
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::generate().prefix.isEmpty() && ug::Settings::generate().count == 8);
    ug::Settings::setGenerate ({ "Rubber", 12 });
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::generate().prefix == "Rubber" && ug::Settings::generate().count == 12);
    file.replaceWithText ("<UltraGateSettings><Generate prefix=\"" + juce::String::repeatedString ("x", 90) + "\" count=\"9999\"/></UltraGateSettings>");
    ug::Settings::setFileOverride (file);
    CHECK (ug::Settings::generate().prefix.length() == 40 && ug::Settings::generate().count == 128);
    ug::Settings::setGenerate ({});
    CHECK (! file.loadFileAsString().contains ("Generate"));
    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);
}

// the form
void testGenerateForm (GenerateSource& source)
{
    using namespace ug;

    GenerateRequest seen;
    int generated = 0, done = 0, cancelled = 0;
    GenerateBankPage::Start start;
    start.prefix = "Wobble";
    start.count = 4;
    start.sourceName = "Source Sound";
    GenerateBankPage::Actions actions;
    actions.banks = [] { return PresetLibrary::listBanks(); };
    actions.generate = [&] (const GenerateRequest& r) { seen = r; ++generated; return generateBank (r, source); };
    actions.done = [&] (const GenerateResult&) { ++done; };
    actions.cancel = [&] { ++cancelled; };

    GenerateBankPage page (start, actions);
    page.setSize (520 - 24, 532 - 24 - 22);

    bool inside = true;
    for (auto* child : page.getChildren())
        inside = inside && (! child->isVisible() || page.getLocalBounds().contains (child->getBounds()));
    CHECK (inside);
    CHECK (page.getExample() == "Wobble-01, Wobble-02, ... Wobble-04");

    page.setCount (1);
    CHECK (page.getExample() == "Wobble-01");
    page.setCount (120);
    CHECK (page.getExample() == "Wobble-001, Wobble-002, ... Wobble-120");
    page.setCount (3);
    page.setPrefix ({});
    pump (100);
    CHECK (page.getExample().isEmpty() && ! page.generateNow() && generated == 1 && ! page.getMessage().isEmpty());   // the action reports the error
    page.setPrefix ("Wobble");
    pump (100);
    page.setNewBank (false);
    CHECK (! page.generateNow() && generated == 1 && page.getMessage().contains ("Choose"));   // no bank chosen yet: nothing is run
    page.setExistingBank ("Rubber");
    CHECK (page.getExample().startsWith ("Wobble-NN"));

    page.setNewBank (true);
    page.setBankName ("Wobble Bank");
    page.setSeedText ("777");
    CHECK (page.generateNow() && generated == 2 && done == 1 && page.getMessage().isEmpty());
    CHECK (seen.prefix == "Wobble" && seen.count == 3 && seen.newBank && seen.bank == "Wobble Bank" && seen.startSeed == 777 && PresetLibrary::scanBank ("Wobble Bank")->presets.size() == 3);

    if (auto* cancel = findButton (page, "CANCEL"))
    {
        cancel->trigger();
        CHECK (cancelled == 1);
    }
    else
        CHECK (false);
}

// in a real editor: RND arrow -> RANDOMIZER -> GENERATE BANK... -> GENERATE makes the bank and opens the browser on it
void testGenerateInEditor ()
{
    using namespace ug;

    UltraGateAudioProcessor host;
    host.prepareToPlay (kSampleRate, kBlock);
    auto editor = openEditor (host);

    auto* rnd = findButton (*editor, "RND");
    CHECK (rnd != nullptr);
    if (rnd != nullptr)
    {
        rnd->openDropDown();
        eventually ([&] { CHECK (findButton (*editor, "GENERATE BANK...") != nullptr); });
        auto* open = findButton (*editor, "GENERATE BANK...");
        CHECK (open != nullptr);
        if (open != nullptr)
        {
            open->trigger();
            eventually ([&]
            {
                CHECK (findButton (*editor, "GENERATE BANK...") == nullptr && findButton (*editor, "GENERATE") != nullptr);
            });

            if (auto* cancel = findButton (*editor, "CANCEL"))   // back to the RANDOMIZER panel
            {
                cancel->trigger();
                eventually ([&]
                {
                    CHECK (findButton (*editor, "GENERATE BANK...") != nullptr);
                });
                findButton (*editor, "GENERATE BANK...")->trigger();
                eventually ([&] { CHECK (findButton (*editor, "GENERATE") != nullptr); });
            }

            const auto banksBefore = PresetLibrary::listBanks().size();
            const auto active = host.getActivePresetName();
            std::function<juce::TextEditor* (juce::Component&)> findField = [&findField] (juce::Component& root) -> juce::TextEditor*
            {
                for (auto* child : root.getChildren())
                {
                    if (auto* t = dynamic_cast<juce::TextEditor*> (child))
                        if (t->getTitle() == "Name prefix")
                            return t;
                    if (auto* found = findField (*child))
                        return found;
                }
                return nullptr;
            };

            if (auto* field = findField (*editor))
            {
                field->setText ("Flow", true);
                findButton (*editor, "GENERATE")->trigger();
                eventually ([&]
                {
                    CHECK (PresetLibrary::listBanks().size() == banksBefore + 1 && PresetLibrary::scanBank ("Flow").has_value() && PresetLibrary::scanBank ("Flow")->presets.size() == ug::Settings::generate().count);
                    CHECK (ug::Settings::generate().prefix == "Flow" && host.getActivePresetName() == active);   // the loaded sound is not changed
                    CHECK (findButton (*editor, "GENERATE") == nullptr);
                });
            }
            else
                CHECK (false);
        }
    }
}

// ---- GENERATE BANK (0.38.0): names, the batch, the form and the editor flow ---------------------------------------------------------------
void testGenerateBank (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;
    const auto& presetFolder = env.presetFolder;

    using namespace ug;
    namespace G = ug::generate;

    // naming
    CHECK (G::numberWidth (1) == 2 && G::numberWidth (99) == 2 && G::numberWidth (100) == 3 && G::numberWidth (999) == 3 && G::numberWidth (1000) == 4);
    CHECK (G::presetName ("Rubber", 7, 2) == "Rubber-07" && G::presetName ("Rubber", 7, 3) == "Rubber-007" && G::presetName ("Rubber", 128, 2) == "Rubber-128");
    CHECK (G::cleanPrefix ("  Rubber- ", 2) == "Rubber" && G::cleanPrefix ("", 2).isEmpty() && G::cleanPrefix ("-", 2).isEmpty());
    CHECK (G::cleanPrefix (juce::String::repeatedString ("x", 80), 2).length() + 1 + 2 == PresetLibrary::kMaxNameLength);
    CHECK (G::cleanPrefix (juce::String::repeatedString ("x", 80), 3).length() + 1 + 3 == PresetLibrary::kMaxNameLength);
    CHECK (G::highestNumber ("Rubber", { "Rubber-03", "rubber-12", "Rubber-x", "Rubber-", "Rubbers-40", "Other-99", "Rubber-007" }) == 12);
    CHECK (G::highestNumber ("Rubber", {}) == 0);

    const auto folder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_generate");
    folder.deleteRecursively();
    PresetLibrary::setFolderOverride (folder);
    PresetLibrary::ensureFolder();

    GenerateSource source;
    for (int i = 0; i < kNumParams; ++i)
        source.values[static_cast<size_t> (i)] = defaultValue (i);
    source.author = "Tester";
    source.presetName = "Source Sound";
    source.meta.category = "Drums";
    source.meta.tags.add ("Tight");

    GenerateRequest request;
    request.prefix = "Rubber";
    request.count = 5;
    request.startSeed = 1000;
    request.options.seed = 99;   // not used

    // a new bank: Rubber-01 ... Rubber-05, one seed each, the source's category (no style), the tags and the description
    auto result = generateBank (request, source);
    CHECK (result.ok && result.bank == "Rubber" && result.written == 5 && result.firstName == "Rubber-01" && result.lastName == "Rubber-05" && result.startSeed == 1000);
    auto info = PresetLibrary::scanBank ("Rubber");
    CHECK (info.has_value() && info->presets.size() == 5);
    if (info.has_value() && info->presets.size() == 5)
    {
        const auto& first = info->presets[0];
        CHECK (first.ref.name == "Rubber-01" && first.meta.author == "Tester" && first.meta.category == "Drums" && first.meta.tags.contains ("Generated") && first.meta.tags.contains ("Tight"));
        CHECK (first.meta.description.contains ("seed 1000") && first.meta.description.contains ("Source Sound") && info->presets[4].meta.description.contains ("seed 1004"));

        auto options = request.options;
        options.seed = 1002;
        const auto expected = randomize (source.values, source.context, options);   // the same as one RND with that seed
        bool same = true;
        for (int i = 0; i < kNumParams; ++i)
            same = same && std::abs (info->presets[2].values[static_cast<size_t> (i)] - expected[static_cast<size_t> (i)]) < 1.0e-4f;
        CHECK (same);
    }

    // the new bank's name is numbered when it is taken, and nothing is overwritten
    result = generateBank (request, source);
    CHECK (result.ok && result.bank == "Rubber (2)" && result.firstName == "Rubber-01");
    CHECK (PresetLibrary::scanBank ("Rubber")->presets.size() == 5);

    // an existing bank: the numbers continue; three digits from 100; names that are taken are skipped
    request.newBank = false;
    request.bank = "Rubber";
    request.count = 3;
    result = generateBank (request, source);
    CHECK (result.ok && result.bank == "Rubber" && result.firstName == "Rubber-06" && result.lastName == "Rubber-08" && PresetLibrary::scanBank ("Rubber")->presets.size() == 8);

    PresetLibrary::save ({ "Rubber", "Rubber-98", {} }, source.values, nullptr);
    request.count = 4;
    result = generateBank (request, source);
    CHECK (result.ok && result.firstName == "Rubber-099" && result.lastName == "Rubber-102");   // the width follows the highest number

    PresetLibrary::createBank ("Steady");
    request.bank = "Steady";
    request.prefix = "Steady";
    request.count = 1;
    PresetLibrary::save ({ "Steady", "Steady-01", {} }, source.values, nullptr);
    PresetLibrary::save ({ "Steady", "Steady-03", {} }, source.values, nullptr);
    result = generateBank (request, source);
    CHECK (result.ok && result.firstName == "Steady-04");

    testGenerateStyles (source, result);

    testGenerateFreshSeed (source, result);

    testGenerateErrors (source, result);

    CHECK (G::describeOptions (RandomizerOptions()).contains ("AMOUNT 100 %"));

    testGenerateMutateBatches (source, result);

    testGenerateLearnLibrary (source, result);

    testGenerateSettings (settingsFile);

    testGenerateForm (source);

    testGenerateInEditor ();

    PresetLibrary::setFolderOverride (presetFolder);
    folder.deleteRecursively();
}

// ---- the generated banks (generated/, made by UltraGateSmokeTest --make-banks): complete, valid and importable ----------------------------
void testGeneratedBanks (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    const auto folder = juce::File (__FILE__).getParentDirectory().getParentDirectory().getChildFile ("generated");

    for (const char* bankName : { "UltraGate Essentials", "UltraGate Explorations", "UltraGate Motion" })
    {
        const auto file = folder.getChildFile (juce::String (bankName) + ".ugbank");
        ug::PresetLibrary::Bundle bundle;
        CHECK (file.existsAsFile() && ug::PresetLibrary::parseBundle (file.loadFileAsString(), bundle) && bundle.name == bankName);

        // the Motion bank: every preset moves (the default macros, four snapshots that differ, the morph on for macros 1 to 7, the animator on)
        if (juce::String (bankName) == "UltraGate Motion")
        {
            bool moving = ! bundle.presets.empty();

            for (const auto& preset : bundle.presets)
            {
                const auto& layer = preset.macroLayer;
                bool snapshotsDiffer = false;
                for (int c = 1; c < ug::kNumCorners; ++c)
                    snapshotsDiffer = snapshotsDiffer || layer.morph.snapshot[static_cast<size_t> (c)] != layer.morph.snapshot[0];

                moving = moving && layer.assignments.size() == 8 && layer.morph.enabled && layer.morph.mask == 127u && snapshotsDiffer
                         && preset.values[static_cast<size_t> (ug::idx::animatorOn)] == 1.0f && preset.meta.description.contains ("Motion: ")
                         && preset.meta.tags.contains ("Motion") && preset.meta.tags.contains ("Animated")
                         && preset.values[static_cast<size_t> (ug::idx::puckX)] == 0.0f && preset.values[static_cast<size_t> (ug::idx::puckY)] == 0.0f;
            }

            CHECK (moving);

            // its names are not those of the other two banks
            bool fresh = true;
            for (const auto& preset : bundle.presets)
                for (const char* other : { "UltraGate Essentials", "UltraGate Explorations" })
                    fresh = fresh && ! folder.getChildFile (other).getChildFile (preset.ref.name + ".ugpreset").existsAsFile();
            CHECK (fresh);
            // it loads: the animator is on and the layer is the preset's
            const auto library = presetFolder.getSiblingFile (presetFolder.getFileName() + "_motion");
            library.deleteRecursively();
            ug::PresetLibrary::setFolderOverride (library);
            const auto imported = ug::PresetLibrary::importFile (file, {});
            UltraGateAudioProcessor motionHost;
            motionHost.prepareToPlay (kSampleRate, kBlock);
            CHECK (imported.ok && motionHost.loadPreset ({ imported.bank, bundle.presets[10].ref.name }) && motionHost.isAnimatorEnabled()
                   && motionHost.getMacroLayer() == bundle.presets[10].macroLayer && ! motionHost.isProgramModified());
            ug::PresetLibrary::setFolderOverride (presetFolder);
            library.deleteRecursively();
        }
        else
        {
            bool noMotionElsewhere = true;

            for (const auto& preset : bundle.presets)
                noMotionElsewhere = noMotionElsewhere && preset.macroLayer.isEmpty() && preset.values[static_cast<size_t> (ug::idx::animatorOn)] == 0.0f;

            CHECK (noMotionElsewhere);
        }

        // every category has at least 7 presets, and the host can reach every preset
        std::map<juce::String, int> perCategory;
        std::set<juce::String> names, ids;
        bool newFormat = true, seeded = true, rhythm = true, ranged = true;

        for (const auto& preset : bundle.presets)
        {
            ++perCategory[preset.meta.category];
            names.insert (preset.ref.name.toLowerCase());
            ids.insert (preset.meta.id);
            newFormat = newFormat && ! preset.legacy && preset.formatVersion == 2 && preset.meta.id.isNotEmpty() && ! preset.meta.tags.isEmpty();
            seeded = seeded && preset.meta.description.contains ("seed ") && preset.meta.author == "UltraGate";

            // every pattern the preset plays (the selected one, or those of its chain) has at least three steps
            int first = 1, last = 1;
            switch (ug::decodePatternMode (preset.values[static_cast<size_t> (ug::idx::patternMode)]))
            {
                case ug::PatternMode::selected:    break;
                case ug::PatternMode::oneToTwo:    last = 2; break;
                case ug::PatternMode::threeToFour: first = 3; last = 4; break;
                case ug::PatternMode::oneToFour:   last = 4; break;
            }

            for (int p = first; p <= last; ++p)
            {
                int steps = 0;
                for (int n = 1; n <= 16; ++n)
                    steps += preset.values[static_cast<size_t> (ug::idx::patternStep (p, n))] > 0.5f ? 1 : 0;
                rhythm = rhythm && steps >= 3;
            }

            for (const auto v : preset.values)
                ranged = ranged && v >= 0.0f && v <= 1.0f;
        }

        bool everyCategory = perCategory.size() == ug::PresetLibrary::categories().size();
        for (const auto& category : ug::PresetLibrary::categories())
            everyCategory = everyCategory && perCategory[category] >= 7;

        CHECK (everyCategory && bundle.presets.size() <= static_cast<size_t> (ug::PresetLibrary::kMaxHostPrograms) && bundle.presets.size() >= 98);
        CHECK (perCategory["Drums"] > perCategory["Gates"] && perCategory["Synths"] > perCategory["Gates"]);   // the busy categories have more
        CHECK (names.size() == bundle.presets.size() && ids.size() == bundle.presets.size());
        CHECK (newFormat && seeded && rhythm && ranged);

        // it installs as a bank of its own, in the play order of the file
        const auto library = presetFolder.getSiblingFile (presetFolder.getFileName() + "_generated");
        library.deleteRecursively();
        ug::PresetLibrary::setFolderOverride (library);
        const auto imported = ug::PresetLibrary::importFile (file, {});
        const auto bank = ug::PresetLibrary::scanBank (imported.bank);
        CHECK (imported.ok && imported.presets == static_cast<int> (bundle.presets.size()) && bank.has_value() && bank->presets.size() == bundle.presets.size());
        CHECK (bank.has_value() && ! bank->presets.empty() && bank->presets.front().ref.name == bundle.presets.front().ref.name
               && bank->presets.back().ref.name == bundle.presets.back().ref.name);
        ug::PresetLibrary::setFolderOverride (presetFolder);
        library.deleteRecursively();
    }

    // the folders hold the same presets as the .ugbank files
    for (const char* bankName : { "UltraGate Essentials", "UltraGate Explorations", "UltraGate Motion" })
        CHECK (folder.getChildFile (bankName).getNumberOfChildFiles (juce::File::findFiles, "*.ugpreset") == 127);
}

// ---- a bank made by tools/make_bank.py (Tests/fixtures/Example.ugbank) is the new format and means what its description says ----------
void testMakeBankToolBank (const TestEnv&)
{
    using L = ug::PresetLibrary;
    namespace I = ug::idx;

    const auto file = juce::File (__FILE__).getParentDirectory().getChildFile ("fixtures").getChildFile ("Example.ugbank");
    L::Bundle bundle;
    CHECK (L::parseBundle (file.loadFileAsString(), bundle) && bundle.name == "Example" && bundle.presets.size() == 7 && bundle.author == "UltraGate");

    const auto find = [&bundle] (const char* name) -> const ug::PresetInfo*
    {
        for (const auto& preset : bundle.presets)
            if (preset.ref.name == name)
                return &preset;
        return nullptr;
    };
    const auto bits = [] (const ug::PresetValues& v, int pattern, bool ties)
    {
        uint32_t mask = 0;
        for (int n = 1; n <= ug::kMaxSteps; ++n)
            if (v[static_cast<size_t> (ties ? I::patternTie (pattern, n) : I::patternStep (pattern, n))] > 0.5f)
                mask |= 1u << (n - 1);
        return mask;
    };
    const auto at = [] (const ug::PresetValues& v, int index) { return v[static_cast<size_t> (index)]; };

    bool allNew = true, allNamed = true;
    for (const auto& preset : bundle.presets)
    {
        allNew = allNew && ! preset.legacy && preset.formatVersion == 2 && preset.meta.id.isNotEmpty();
        allNamed = allNamed && L::categories().contains (preset.meta.category) && ! preset.meta.tags.isEmpty();
    }
    CHECK (allNew && allNamed);

    const auto* floor = find ("Four On The Floor");
    CHECK (floor != nullptr);
    if (floor != nullptr)
    {
        const auto& v = floor->values;
        CHECK (at (v, I::lengthMode) < 0.5f && ug::decodeStepSize (at (v, I::stepSize)) == ug::StepSize::sixteenth);   // AUTO at 1/16
        CHECK (bits (v, 1, false) == 0x1111u && bits (v, 2, false) == 0u && bits (v, 4, false) == 0u);                  // the others are empty, not the defaults
        CHECK (at (v, I::fxOn (0, I::fxDelay)) < 0.5f && at (v, I::fxOn (0, I::fxEq)) < 0.5f);
    }

    const auto* waltz = find ("Waltz Chop");
    CHECK (waltz != nullptr);
    if (waltz != nullptr)
    {
        const auto& v = waltz->values;
        CHECK (at (v, I::lengthMode) > 0.5f && ug::decodePatternLength (at (v, I::patternLength)) == 12);
        CHECK (bits (v, 1, false) == 3241u && bits (v, 1, true) == 136u);                                               // "x..x .x.x ..xx", ties "...x ...x ...."
        CHECK (std::abs (at (v, I::decay) - 0.2f) < 1.0e-5f && std::abs (at (v, I::activePattern) - 0.1f) < 1.0e-5f);
    }

    const auto* triplets = find ("Triplet Roll");
    CHECK (triplets != nullptr);
    if (triplets != nullptr)
    {
        const auto& v = triplets->values;
        CHECK (ug::decodeStepSize (at (v, I::stepSize)) == ug::StepSize::eighth && ug::decodeStepFeel (at (v, I::stepFeel)) == ug::StepFeel::triplet);
        CHECK (ug::decodePatternLength (at (v, I::patternLength)) == 12);
    }

    const auto* phrase = find ("Two Bar Phrase");
    CHECK (phrase != nullptr);
    if (phrase != nullptr)
        CHECK (ug::decodePatternLength (at (phrase->values, I::patternLength)) == 32 && (bits (phrase->values, 1, false) >> 31) == 1u
               && (bits (phrase->values, 1, false) >> 30 & 1u) == 0u && (bits (phrase->values, 1, true) >> 30 & 1u) == 1u);

    const auto* chain = find ("Pattern Chain");
    CHECK (chain != nullptr);
    if (chain != nullptr)
    {
        const auto& v = chain->values;
        CHECK (ug::decodePatternMode (at (v, I::patternMode)) == ug::PatternMode::oneToFour && at (v, I::disableAutoSwitch) < 0.5f);
        CHECK (bits (v, 2, false) == 0x5555u && bits (v, 1, false) == 0x1111u && bits (v, 3, false) != bits (v, 4, false));
    }

    const auto* echo = find ("Dotted Echo");
    CHECK (echo != nullptr);
    if (echo != nullptr)
    {
        const auto& v = echo->values;
        CHECK (ug::decodeStepFeel (at (v, I::stepFeel)) == ug::StepFeel::dotted && ug::decodePatternLength (at (v, I::patternLength)) == 7);
        CHECK (at (v, I::chain (0, I::delayMode)) < 0.5f && std::abs (at (v, I::chain (0, I::delayTime)) - 0.75f) < 1.0e-5f);   // synced, 3/4
        CHECK (ug::decodeFilterMode (at (v, I::chain (0, I::filterType))) == ug::FilterMode::bandPass
               && ug::decodeModType (at (v, I::chain (1, I::modType))) == ug::ModType::phaser);
        CHECK (std::abs (at (v, I::chain (1, I::syncFactor)) - 0.375f) < 1.0e-5f);                                           // x1.5
    }
}

} // namespace

void runBankGenerationTests (const TestEnv& env)
{
    testGenerateBank (env);
    testGeneratedBanks (env);
    testMakeBankToolBank (env);
}
} // namespace ugtest

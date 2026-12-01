// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "GenerateBank.h"

#include <algorithm>

namespace ug
{
namespace generate
{
int numberWidth (int highestNumber) noexcept
{
    return highestNumber >= 1000 ? 4 : (highestNumber >= 100 ? 3 : 2);
}

juce::String cleanPrefix (const juce::String& prefix, int width)
{
    auto cleaned = PresetLibrary::sanitiseName (prefix);
    const int room = PresetLibrary::kMaxNameLength - 1 - width;   // the dash and the number follow

    if (cleaned.length() > room)
        cleaned = cleaned.substring (0, room);

    while (cleaned.endsWithChar ('-') || cleaned.endsWithChar ('.') || cleaned.endsWithChar (' '))   // "Rubber-" is the prefix "Rubber"
        cleaned = cleaned.dropLastCharacters (1);

    return cleaned;
}

juce::String presetName (const juce::String& cleanedPrefix, int number, int width)
{
    return cleanedPrefix + "-" + juce::String (number).paddedLeft ('0', width);
}

int highestNumber (const juce::String& cleanedPrefix, const juce::StringArray& names)
{
    const auto start = cleanedPrefix + "-";
    int highest = 0;

    for (const auto& name : names)
    {
        if (! name.startsWithIgnoreCase (start))
            continue;

        const auto digits = name.substring (start.length());
        if (digits.isNotEmpty() && digits.length() <= 9 && digits.containsOnly ("0123456789"))
            highest = std::max (highest, digits.getIntValue());
    }

    return highest;
}

juce::String freeBankName (const juce::String& name)
{
    const auto clean = PresetLibrary::sanitiseName (name);
    if (clean.isEmpty())
        return {};

    const auto taken = [] (const juce::String& candidate)
    {
        return candidate.equalsIgnoreCase (PresetLibrary::defaultBank()) || PresetLibrary::listBanks().contains (candidate, true);
    };

    if (! taken (clean))
        return clean;

    for (int n = 2; n < 1000; ++n)
    {
        const auto candidate = PresetLibrary::sanitiseName (clean + " (" + juce::String (n) + ")");
        if (candidate.isNotEmpty() && ! taken (candidate))
            return candidate;
    }

    return {};
}

juce::String describeOptions (const RandomizerOptions& o, const MutateSettings* mutate)
{
    static const char* const general[rmFirstChannel] = { "GATE", "PATTERN", "MODE", "ROUTING", "TIMING", "LEVELS" };
    static const char* const parts[rcCount] = { "DELAY", "FILTER", "MOD", "EQ", "CHANNEL" };

    juce::StringArray what;

    if (o.modules == kDefaultRandomModules)
    {
        what.add ("the usual modules");
    }
    else
    {
        for (int m = 0; m < rmFirstChannel; ++m)
            if ((o.modules & moduleBit (m)) != 0u)
                what.add (general[m]);

        for (int c = 0; c < 2; ++c)
            for (int p = 0; p < rcCount; ++p)
                if ((o.modules & moduleBit (randomModule (c, p))) != 0u)
                    what.add ("CH" + juce::String (c + 1) + " " + parts[p]);

        if (what.isEmpty())
            what.add ("nothing");
    }

    juce::StringArray styles;
    for (int s = 0; s < kNumStyles; ++s)
        if (((o.styles >> s) & 1u) != 0u)
            styles.add (PresetLibrary::categories()[s]);

    if (mutate != nullptr)
    {
        juce::String text = "Mutates " + what.joinIntoString (", ") + ". DIVERGENCE " + juce::String (juce::roundToInt (o.amount * 100.0f)) + " %, "
                          + (mutate->method == MutateMethod::crossover ? "CROSSOVER" : "SWAP") + ", taking from "
                          + (mutate->scope == MutateScope::bank ? "the bank of the loaded preset" : "the whole library")
                          + (styles.isEmpty() ? juce::String() : " (" + styles.joinIntoString (" + ") + " presets only)") + ".";
        return text;
    }

    juce::String text = "Changes " + what.joinIntoString (", ") + ". AMOUNT " + juce::String (juce::roundToInt (o.amount * 100.0f)) + " %, "
                      + (o.reach == Reach::wide ? "WIDE" : "TYPICAL") + " reach" + (o.changeTypes ? ", CHANGE TYPES" : "") + (o.euclidean ? ", EUCLIDEAN" : "") + ".";

    if (! styles.isEmpty())
    {
        static const char* const combine[3] = { "MIX", "PICK ONE", "WIDEN" };
        text << " Style " << styles.joinIntoString (" + ") << (styles.size() > 1 ? juce::String (" (") + combine[static_cast<int> (o.combine)] + ")" : juce::String()) << ".";
    }

    return text;
}
} // namespace generate

MutateSources collectMutateSources (const PresetRef& loaded, const juce::String& bankScope, MutateScope scope, uint32_t styles)
{
    juce::StringArray categories;
    for (int s = 0; s < kNumStyles; ++s)
        if (((styles >> s) & 1u) != 0u)
            categories.add (PresetLibrary::categories()[s]);

    MutateSources out;

    for (const auto& bank : PresetLibrary::scan())
    {
        if (scope == MutateScope::bank && ! bank.name.equalsIgnoreCase (bankScope))
            continue;

        for (const auto& preset : bank.presets)
        {
            if (loaded.isValid() && preset.ref == loaded)
                continue;

            if (! categories.isEmpty() && ! categories.contains (preset.meta.category, true))
                continue;

            out.values.push_back (preset.values);
            out.refs.push_back (preset.ref);
        }
    }

    return out;
}

LearnedProfiles learnProfilesFromLibrary()
{
    std::array<std::vector<RandomizerValues>, kNumStyles> byStyle;
    const auto& categories = PresetLibrary::categories();

    for (const auto& bank : PresetLibrary::scan())
        for (const auto& preset : bank.presets)
            for (int s = 0; s < kNumStyles; ++s)
                if (preset.meta.category.equalsIgnoreCase (categories[s]))
                {
                    byStyle[static_cast<size_t> (s)].push_back (preset.values);
                    break;
                }

    return learnProfiles (byStyle);
}

juce::String describeLearned (const LearnedProfiles& learned)
{
    juce::StringArray used, few;

    for (int s = 0; s < kNumStyles; ++s)
    {
        const auto count = learned.presets[static_cast<size_t> (s)];
        if (learned.has (static_cast<Style> (s)))
            used.add (PresetLibrary::categories()[s] + " " + juce::String (count));
        else if (count > 0)
            few.add (PresetLibrary::categories()[s] + " " + juce::String (count));
    }

    juce::String text = used.isEmpty() ? juce::String ("No category has " + juce::String (LearnedProfiles::kMinPresets) + " presets yet, so the built-in ranges are used.")
                                       : "Learned from: " + used.joinIntoString (", ") + ".";

    if (! few.isEmpty() && ! used.isEmpty())
        text << " Too few to learn (under " << LearnedProfiles::kMinPresets << "): " << few.joinIntoString (", ") << ".";

    return text;
}

namespace
{
/** What is wrong with the request itself (empty: nothing). */
juce::String requestProblem (const GenerateRequest& request)
{
    if (request.count < 1 || request.count > generate::kMaxCount)
        return "How many: from 1 to " + juce::String (generate::kMaxCount) + ".";

    if (generate::cleanPrefix (request.prefix, 3).isEmpty())
        return "Type a name prefix first (it can be up to about 40 characters).";

    if ((request.options.modules & kAllRandomModules) == 0u)
        return "No module is chosen to change: choose some in the RANDOMIZE / MUTATE panel.";

    return {};
}

/** Mutate: the sources are gathered once, before anything is written, so the presets of this batch are never sources of each other.
    Returns what is wrong (empty: nothing). */
juce::String gatherMutateSources (const GenerateRequest& request, const GenerateSource& source, MutateSources& sources)
{
    sources = collectMutateSources (source.loaded, source.scopeBank, request.mutateSettings.scope, request.options.styles);

    if (sources.values.empty())
        return "There is no other preset to take from (check SOURCE and the styles in the RANDOMIZE / MUTATE panel).";

    auto probe = request.options;
    probe.seed = request.startSeed != 0 ? request.startSeed : 1u;
    auto probeSettings = request.mutateSettings;
    probeSettings.partner = -1;
    MutateReport probeReport;
    mutate (source.values, source.context, sources.values, probe, probeSettings, &probeReport);

    if (probeReport.usable == 0)
        return "Every preset to take from is the same sound as the current one.";

    return {};
}

/** Makes the new bank, or finds the one that is added to; `existing` gets the names of its presets. Returns what is wrong (empty: nothing). */
juce::String openBank (const GenerateRequest& request, juce::String& bank, juce::StringArray& existing)
{
    if (request.newBank)
    {
        bank = generate::freeBankName (request.bank.trim().isNotEmpty() ? request.bank : request.prefix);
        if (bank.isEmpty() || ! PresetLibrary::createBank (bank))
            return "Could not make the bank \"" + request.bank + "\".";

        return {};
    }

    const auto info = PresetLibrary::scanBank (request.bank);
    if (! info.has_value())
        return "The bank \"" + request.bank + "\" does not exist.";

    bank = info->name;
    for (const auto& preset : info->presets)
        existing.add (preset.ref.name);

    return {};
}

/** The category, tags and description of one preset of the batch. */
PresetMeta metaFor (const GenerateRequest& request, const GenerateSource& source, const juce::StringArray& chosenStyles,
                    const RandomizerOptions& options, const MutateReport& report, const MutateSources& sources)
{
    PresetMeta meta;
    meta.author = source.author;

    if (request.mutate)
    {
        // the styles only choose the sources: the category stays the starting sound's (or the style, when there is just one)
        meta.category = source.meta.category.isNotEmpty() ? source.meta.category
                                                          : (chosenStyles.size() == 1 ? chosenStyles[0] : juce::String ("Random"));
    }
    else
    {
        const auto thisStyle = primaryStyle (options);
        meta.category = thisStyle != Style::classic ? PresetLibrary::categories()[static_cast<int> (thisStyle)]
                                                    : (source.meta.category.isNotEmpty() ? source.meta.category : juce::String ("Random"));
    }

    meta.tags.add ("Generated");
    if (request.mutate)
        meta.tags.add ("Mutated");
    for (const auto& style : chosenStyles)
        meta.tags.addIfNotAlreadyThere (style);
    for (const auto& tag : source.meta.tags)
        meta.tags.addIfNotAlreadyThere (tag);

    if (request.mutate)
    {
        meta.description = juce::String ("Generated by Mutate (") + (request.mutateSettings.method == MutateMethod::crossover ? "CROSSOVER" : "SWAP")
                         + "), seed " + juce::String (static_cast<juce::int64> (options.seed)) + ", divergence "
                         + juce::String (juce::roundToInt (options.amount * 100.0f)) + " %"
                         + (source.presetName.isNotEmpty() ? ", from \"" + source.presetName + "\"" : juce::String())
                         + (report.partner >= 0 && report.partner < static_cast<int> (sources.refs.size())
                                ? ", with \"" + sources.refs[static_cast<size_t> (report.partner)].name + "\"" : juce::String()) + ".";
    }
    else
    {
        meta.description = "Generated by the Randomizer, seed " + juce::String (static_cast<juce::int64> (options.seed)) + ", amount "
                         + juce::String (juce::roundToInt (options.amount * 100.0f)) + " %"
                         + (source.presetName.isNotEmpty() ? ", from \"" + source.presetName + "\"" : juce::String()) + ".";
    }

    return meta;
}
}

GenerateResult generateBank (const GenerateRequest& request, const GenerateSource& source)
{
    GenerateResult out;

    if (const auto problem = requestProblem (request); problem.isNotEmpty())
    {
        out.error = problem;
        return out;
    }

    MutateSources sources;
    if (request.mutate)
        if (const auto problem = gatherMutateSources (request, source, sources); problem.isNotEmpty())
        {
            out.error = problem;
            return out;
        }

    // the bank, and where the numbering starts
    juce::StringArray existing;
    juce::String bank;

    if (const auto problem = openBank (request, bank, existing); problem.isNotEmpty())
    {
        out.error = problem;
        return out;
    }

    const auto firstNumber = generate::highestNumber (generate::cleanPrefix (request.prefix, 3), existing) + 1;
    const auto highest = firstNumber + request.count - 1;
    const int width = generate::numberWidth (highest);
    const auto prefix = generate::cleanPrefix (request.prefix, width);

    out.bank = bank;
    out.startSeed = request.startSeed != 0 ? request.startSeed
                                           : 1u + static_cast<uint64_t> (juce::Random::getSystemRandom().nextInt (std::max (1, 999999999 - request.count)));

    // what every preset of the series shares
    juce::StringArray chosenStyles;
    for (int s = 0; s < kNumStyles; ++s)
        if (((request.options.styles >> s) & 1u) != 0u)
            chosenStyles.add (PresetLibrary::categories()[s]);

    // LEARN FROM MY LIBRARY: learned once, before anything is written, so every preset of the batch follows the same ranges
    LearnedProfiles learned;
    auto context = source.context;
    if (! request.mutate && request.options.learn && request.options.styles != 0u)
    {
        learned = learnProfilesFromLibrary();
        context.learned = &learned;
    }

    juce::StringArray taken;
    for (const auto& name : existing)
        taken.add (name.toLowerCase());

    int number = firstNumber;

    for (int i = 0; i < request.count; ++i)
    {
        auto options = request.options;
        options.seed = out.startSeed + static_cast<uint64_t> (i);

        MutateReport report;
        RandomizerValues values;
        if (request.mutate)
        {
            auto settings = request.mutateSettings;
            settings.partner = -1;
            values = mutate (source.values, source.context, sources.values, options, settings, &report);
        }
        else
        {
            values = randomize (source.values, context, options);
        }

        juce::String name = generate::presetName (prefix, number, width);
        while (taken.contains (name.toLowerCase()) || PresetLibrary::exists ({ bank, name, {} }))   // never overwrite
            name = generate::presetName (prefix, ++number, width);

        const auto meta = metaFor (request, source, chosenStyles, options, report, sources);

        if (! PresetLibrary::save ({ bank, name, {} }, values, &meta, &source.macroLayer))
        {
            out.error = "Could not write the preset \"" + name + "\"."
                        + (out.written > 0 ? " The " + juce::String (out.written) + (out.written == 1 ? " preset" : " presets") + " before it " + (out.written == 1 ? "was" : "were")
                                                 + " written to the bank \"" + bank + "\"."
                                           : juce::String());
            return out;
        }

        taken.add (name.toLowerCase());
        if (out.written == 0)
            out.firstName = name;
        out.lastName = name;
        ++out.written;
        ++number;
    }

    out.ok = true;
    return out;
}
} // namespace ug

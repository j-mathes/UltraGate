// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "Settings.h"

#include "TransportClock.h"
namespace ug
{
namespace
{
    // The names of the elements of the settings file
    constexpr const char* kRootTag = "UltraGateSettings";
    constexpr const char* kMetersTag = "Meters";
    constexpr const char* kTransportTag = "Transport";
    constexpr const char* kRandomizerTag = "Randomizer";
    constexpr const char* kGenerateTag = "Generate";
    constexpr const char* kMutateTag = "Mutate";
    constexpr const char* kFavouriteTag = "Favourite";
    constexpr const char* kSeededBankTag = "SeededBank";

    int enumAttribute (const juce::XmlElement& xml, const char* name, int fallback, int count)
    {
        return juce::jlimit (0, count - 1, xml.getIntAttribute (name, fallback));
    }

    Settings::Meters sanitised (Settings::Meters m)
    {
        using M = Settings::Meters;
        m.releaseDbPerSecond = juce::jlimit (M::kMinRelease, M::kMaxRelease, m.releaseDbPerSecond);
        m.peakHoldMs = juce::jlimit (0, M::kMaxHoldMs, m.peakHoldMs);
        m.vuResolutionMs = juce::jlimit (M::kMinResolutionMs, M::kMaxResolutionMs, m.vuResolutionMs);
        m.rangeInertiaMs = juce::jlimit (M::kMinInertiaMs, M::kMaxInertiaMs, m.rangeInertiaMs);
        m.targetLufs = juce::jlimit (M::kMinTarget, M::kMaxTarget, m.targetLufs);
        m.toleranceTenths = juce::jlimit (M::kMinTolerance, M::kMaxTolerance, m.toleranceTenths);
        return m;
    }

    Settings::Transport sanitised (Settings::Transport t)
    {
        t.tempo = std::isfinite (t.tempo) ? juce::jlimit (kMinTempo, kMaxTempo, t.tempo) : kDefaultTempo;
        if (! isValidSignature (t.numerator, t.denominator))
        {
            t.numerator = 4;
            t.denominator = 4;
        }
        return t;
    }

    RandomizerOptions sanitised (RandomizerOptions r)
    {
        r.modules &= kAllRandomModules;
        r.amount = std::isfinite (r.amount) ? juce::jlimit (0.0f, 1.0f, r.amount) : 1.0f;
        r.reach = r.reach == Reach::wide ? Reach::wide : Reach::typical;
        r.combine = static_cast<int> (r.combine) >= 0 && static_cast<int> (r.combine) <= 2 ? r.combine : Combine::mix;
        r.styles &= (1u << kNumStyles) - 1u;
        r.patterns &= 15u;
        r.density = std::isfinite (r.density) && r.density >= 0.0f ? juce::jmin (1.0f, r.density) : -1.0f;
        r.ties = std::isfinite (r.ties) && r.ties >= 0.0f ? juce::jmin (1.0f, r.ties) : -1.0f;
        r.accent = std::isfinite (r.accent) ? juce::jlimit (0.0f, 1.0f, r.accent) : 0.5f;
        r.seed = 0;
        return r;
    }

    bool isDefault (const Settings::Meters& m)
    {
        const Settings::Meters d;
        return m.peakKind == d.peakKind && m.releaseDbPerSecond == d.releaseDbPerSecond
            && m.peakHoldMs == d.peakHoldMs && m.vuMode == d.vuMode && m.vuResolutionMs == d.vuResolutionMs
            && m.rangeInertiaMs == d.rangeInertiaMs && m.loudnessScale == d.loudnessScale && m.targetLufs == d.targetLufs
            && m.toleranceTenths == d.toleranceTenths && m.showMaximum == d.showMaximum && m.showRange == d.showRange
            && m.showHistogram == d.showHistogram;
    }
}

struct Settings::Cache
{
    bool loaded = false;
    bool lastSaveFailed = false;
    Values values;
    juce::File fileOverride;
};

Settings::Cache& Settings::cache()
{
    static Cache c;
    return c;
}

juce::File Settings::getFile()
{
    if (cache().fileOverride != juce::File())
        return cache().fileOverride;

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("UltraGate")
               .getChildFile ("settings.xml");
}

Settings::Values Settings::load()
{
    auto& state = cache();
    auto& c = state.values;

    if (! state.loaded)
    {
        state.loaded = true;

        if (const auto xml = juce::XmlDocument::parse (getFile()))
        {
            if (xml->hasTagName (kRootTag))
            {
                c.highContrast = xml->getBoolAttribute ("highContrast", false);
                c.smoothProgramChanges = xml->getBoolAttribute ("smoothProgramChanges", true);
                c.restartOnProgramChange = xml->getBoolAttribute ("restartOnProgramChange", false);
                c.keepPatternsOnLoad = xml->getBoolAttribute ("keepPatternsOnLoad", false);
                c.beatDividers = xml->getBoolAttribute ("beatDividers", true);
                c.timingExpanded = xml->getBoolAttribute ("timingExpanded", false);
                c.helpPopOut = xml->getBoolAttribute ("helpPopOut", false);
                c.helpWindow = xml->getStringAttribute ("helpWindow");
                c.tapTaps = juce::jlimit (Settings::kMinTapTaps, Settings::kMaxTapTaps,
                                          xml->getIntAttribute ("tapTaps", Settings::kDefaultTapTaps));
                c.glideTimeMs = juce::jlimit (Settings::kMinGlideMs, Settings::kMaxGlideMs,
                                              xml->getIntAttribute ("glideTimeMs", Settings::kDefaultGlideMs));

                c.defaultAuthor = xml->getStringAttribute ("defaultAuthor");
                c.lastFolder = xml->getStringAttribute ("lastFolder");

                if (const auto* m = xml->getChildByName (kMetersTag))
                {
                    using M = Settings::Meters;
                    const M d;
                    M& v = c.meters;
                    v.peakKind = static_cast<M::PeakKind> (enumAttribute (*m, "peak", static_cast<int> (d.peakKind), 2));
                    v.releaseDbPerSecond = m->getIntAttribute ("release", d.releaseDbPerSecond);
                    v.peakHoldMs = m->getIntAttribute ("hold", d.peakHoldMs);
                    v.vuMode = static_cast<M::VuMode> (enumAttribute (*m, "vu", static_cast<int> (d.vuMode), 4));
                    v.vuResolutionMs = m->getIntAttribute ("resolution", d.vuResolutionMs);
                    v.rangeInertiaMs = m->getIntAttribute ("inertia", d.rangeInertiaMs);
                    v.loudnessScale = static_cast<M::LoudnessScale> (enumAttribute (*m, "scale", static_cast<int> (d.loudnessScale), 3));
                    v.targetLufs = m->getIntAttribute ("target", d.targetLufs);
                    v.toleranceTenths = m->getIntAttribute ("tolerance", d.toleranceTenths);
                    v.showMaximum = m->getBoolAttribute ("showMax", d.showMaximum);
                    v.showRange = m->getBoolAttribute ("showRange", d.showRange);
                    v.showHistogram = m->getBoolAttribute ("showCurve", d.showHistogram);
                    v = sanitised (v);
                }

                if (const auto* t = xml->getChildByName (kTransportTag))
                {
                    Settings::Transport v;
                    v.tempo = t->getDoubleAttribute ("tempo", v.tempo);
                    v.numerator = t->getIntAttribute ("numerator", v.numerator);
                    v.denominator = t->getIntAttribute ("denominator", v.denominator);
                    c.transport = sanitised (v);
                }

                if (const auto* r = xml->getChildByName (kRandomizerTag))
                {
                    RandomizerOptions v;
                    v.modules = static_cast<uint32_t> (r->getIntAttribute ("modules", static_cast<int> (v.modules)));
                    v.changeTypes = r->getBoolAttribute ("changeTypes", v.changeTypes);
                    v.amount = static_cast<float> (r->getDoubleAttribute ("amount", v.amount));
                    v.reach = r->getIntAttribute ("reach", 0) == 1 ? Reach::wide : Reach::typical;
                    v.styles = static_cast<uint32_t> (r->getIntAttribute ("styles", 0));
                    v.combine = static_cast<Combine> (r->getIntAttribute ("combine", 0));
                    v.patterns = static_cast<uint32_t> (r->getIntAttribute ("patterns", 0));
                    v.selectedPatternOnly = r->getBoolAttribute ("selectedOnly", v.selectedPatternOnly);
                    v.density = static_cast<float> (r->getDoubleAttribute ("density", v.density));
                    v.accent = static_cast<float> (r->getDoubleAttribute ("accent", v.accent));
                    v.ties = static_cast<float> (r->getDoubleAttribute ("ties", v.ties));
                    v.euclidean = r->getBoolAttribute ("euclidean", v.euclidean);
                    v.learn = r->getBoolAttribute ("learn", v.learn);
                    c.randomizer = sanitised (v);
                }

                if (const auto* g = xml->getChildByName (kGenerateTag))
                {
                    c.generate.prefix = g->getStringAttribute ("prefix").substring (0, 40);
                    c.generate.count = juce::jlimit (1, 128, g->getIntAttribute ("count", 8));
                }

                if (const auto* g = xml->getChildByName (kMutateTag))
                {
                    c.generator.mutate = g->getBoolAttribute ("on", false);
                    c.generator.method = g->getIntAttribute ("method", 0) == 1 ? MutateMethod::crossover : MutateMethod::swap;
                    c.generator.scope = g->getIntAttribute ("scope", 1) == 0 ? MutateScope::bank : MutateScope::library;
                }

                for (const auto* favourite : xml->getChildWithTagNameIterator (kFavouriteTag))
                    if (const auto id = favourite->getStringAttribute ("id"); id.isNotEmpty() && c.favourites.size() < 5000)
                        c.favourites.addIfNotAlreadyThere (id);

                for (const auto* bank : xml->getChildWithTagNameIterator (kSeededBankTag))
                    if (const auto name = bank->getStringAttribute ("name"); name.isNotEmpty())
                        c.seededBanks[name] = bank->getIntAttribute ("revision", 0);
            }
        }
    }

    return c;
}

bool Settings::save (const Values& values)
{
    auto& state = cache();
    state.loaded = true;

    auto& c = state.values;
    c = values;
    c.glideTimeMs = juce::jlimit (kMinGlideMs, kMaxGlideMs, values.glideTimeMs);
    c.helpWindow = values.helpWindow.substring (0, 200);
    c.meters = sanitised (values.meters);
    c.transport = sanitised (values.transport);
    c.tapTaps = juce::jlimit (kMinTapTaps, kMaxTapTaps, values.tapTaps);
    c.randomizer = sanitised (values.randomizer);
    c.generate.prefix = values.generate.prefix.substring (0, 40);
    c.generate.count = juce::jlimit (1, 128, values.generate.count);

    juce::XmlElement xml (kRootTag);
    xml.setAttribute ("highContrast", values.highContrast ? 1 : 0);
    xml.setAttribute ("smoothProgramChanges", values.smoothProgramChanges ? 1 : 0);
    xml.setAttribute ("restartOnProgramChange", values.restartOnProgramChange ? 1 : 0);
    xml.setAttribute ("glideTimeMs", c.glideTimeMs);

    if (values.keepPatternsOnLoad)
        xml.setAttribute ("keepPatternsOnLoad", 1);

    if (! values.beatDividers)
        xml.setAttribute ("beatDividers", 0);

    if (values.timingExpanded)
        xml.setAttribute ("timingExpanded", 1);

    if (c.helpPopOut)
        xml.setAttribute ("helpPopOut", 1);

    if (c.helpWindow.isNotEmpty())
        xml.setAttribute ("helpWindow", c.helpWindow);

    if (c.tapTaps != kDefaultTapTaps)
        xml.setAttribute ("tapTaps", c.tapTaps);

    if (c.generate.prefix.isNotEmpty() || c.generate.count != 8)
    {
        auto* e = xml.createNewChildElement (kGenerateTag);
        e->setAttribute ("prefix", c.generate.prefix);
        e->setAttribute ("count", c.generate.count);
    }

    if (c.generator.mutate || c.generator.method != MutateMethod::swap || c.generator.scope != MutateScope::library)
    {
        auto* e = xml.createNewChildElement (kMutateTag);
        e->setAttribute ("on", c.generator.mutate ? 1 : 0);
        e->setAttribute ("method", c.generator.method == MutateMethod::crossover ? 1 : 0);
        e->setAttribute ("scope", c.generator.scope == MutateScope::bank ? 0 : 1);
    }

    if (c.randomizer != RandomizerOptions())
    {
        const auto& r = c.randomizer;
        auto* e = xml.createNewChildElement (kRandomizerTag);
        e->setAttribute ("modules", static_cast<int> (r.modules));
        e->setAttribute ("changeTypes", r.changeTypes ? 1 : 0);
        e->setAttribute ("amount", static_cast<double> (r.amount));
        e->setAttribute ("reach", r.reach == Reach::wide ? 1 : 0);
        e->setAttribute ("styles", static_cast<int> (r.styles));
        e->setAttribute ("combine", static_cast<int> (r.combine));
        e->setAttribute ("patterns", static_cast<int> (r.patterns));
        e->setAttribute ("selectedOnly", r.selectedPatternOnly ? 1 : 0);
        e->setAttribute ("density", static_cast<double> (r.density));
        e->setAttribute ("accent", static_cast<double> (r.accent));
        e->setAttribute ("ties", static_cast<double> (r.ties));
        e->setAttribute ("euclidean", r.euclidean ? 1 : 0);
        e->setAttribute ("learn", r.learn ? 1 : 0);
    }

    if (! isDefault (c.meters))
    {
        const auto& v = c.meters;
        auto* m = xml.createNewChildElement (kMetersTag);
        m->setAttribute ("peak", static_cast<int> (v.peakKind));
        m->setAttribute ("release", v.releaseDbPerSecond);
        m->setAttribute ("hold", v.peakHoldMs);
        m->setAttribute ("vu", static_cast<int> (v.vuMode));
        m->setAttribute ("resolution", v.vuResolutionMs);
        m->setAttribute ("inertia", v.rangeInertiaMs);
        m->setAttribute ("scale", static_cast<int> (v.loudnessScale));
        m->setAttribute ("target", v.targetLufs);
        m->setAttribute ("tolerance", v.toleranceTenths);
        m->setAttribute ("showMax", v.showMaximum ? 1 : 0);
        m->setAttribute ("showRange", v.showRange ? 1 : 0);
        m->setAttribute ("showCurve", v.showHistogram ? 1 : 0);
    }

    if (c.transport.tempo != kDefaultTempo || c.transport.numerator != 4 || c.transport.denominator != 4)
    {
        auto* t = xml.createNewChildElement (kTransportTag);
        t->setAttribute ("tempo", c.transport.tempo);
        t->setAttribute ("numerator", c.transport.numerator);
        t->setAttribute ("denominator", c.transport.denominator);
    }

    if (values.defaultAuthor.isNotEmpty())
        xml.setAttribute ("defaultAuthor", values.defaultAuthor);

    if (values.lastFolder.isNotEmpty())
        xml.setAttribute ("lastFolder", values.lastFolder);

    for (const auto& id : values.favourites)
        xml.createNewChildElement (kFavouriteTag)->setAttribute ("id", id);

    for (const auto& [name, revision] : c.seededBanks)
    {
        auto* bank = xml.createNewChildElement (kSeededBankTag);
        bank->setAttribute ("name", name);
        bank->setAttribute ("revision", revision);
    }

    const auto file = getFile();
    state.lastSaveFailed = ! file.getParentDirectory().createDirectory().wasOk() || ! xml.writeTo (file);
    return ! state.lastSaveFailed;
}

bool Settings::lastSaveFailed()          { return cache().lastSaveFailed; }

bool Settings::highContrast()            { return load().highContrast; }
bool Settings::smoothProgramChanges()    { return load().smoothProgramChanges; }
bool Settings::restartOnProgramChange()  { return load().restartOnProgramChange; }
bool Settings::keepPatternsOnLoad()      { return load().keepPatternsOnLoad; }
bool Settings::beatDividers()            { return load().beatDividers; }
bool Settings::timingExpanded()          { return load().timingExpanded; }
bool Settings::helpPopOut()              { return load().helpPopOut; }
juce::String Settings::helpWindow()      { return load().helpWindow; }
Settings::Meters Settings::meters()      { return load().meters; }
Settings::Transport Settings::transport() { return load().transport; }
int Settings::tapTaps()                  { return load().tapTaps; }
RandomizerOptions Settings::randomizer() { return load().randomizer; }
Settings::Generate Settings::generate()  { return load().generate; }
Settings::Generator Settings::generator() { return load().generator; }

void Settings::setGenerator (const Generator& values)
{
    auto all = load();
    all.generator = values;
    save (all);
}

void Settings::setGenerate (const Generate& values)
{
    auto all = load();
    all.generate = values;
    save (all);
}

void Settings::setRandomizer (const RandomizerOptions& options)
{
    auto all = load();
    all.randomizer = options;
    save (all);
}

void Settings::setTapTaps (int taps)
{
    auto all = load();
    all.tapTaps = taps;
    save (all);
}

void Settings::setTransport (const Transport& values)
{
    auto all = load();
    all.transport = values;
    save (all);
}

void Settings::setMeters (const Meters& values)
{
    auto all = load();
    all.meters = values;
    save (all);
}
int Settings::glideTimeMs()              { return load().glideTimeMs; }

void Settings::setGlideTimeMs (int milliseconds)
{
    auto values = load();
    values.glideTimeMs = milliseconds;
    save (values);
}

void Settings::setHighContrast (bool enabled)
{
    auto values = load();
    values.highContrast = enabled;
    save (values);
}

void Settings::setSmoothProgramChanges (bool enabled)
{
    auto values = load();
    values.smoothProgramChanges = enabled;
    save (values);
}

void Settings::setRestartOnProgramChange (bool enabled)
{
    auto values = load();
    values.restartOnProgramChange = enabled;
    save (values);
}

void Settings::setKeepPatternsOnLoad (bool enabled)
{
    auto values = load();
    values.keepPatternsOnLoad = enabled;
    save (values);
}

void Settings::setBeatDividers (bool shown)
{
    auto values = load();
    values.beatDividers = shown;
    save (values);
}

void Settings::setTimingExpanded (bool expanded)
{
    auto values = load();
    values.timingExpanded = expanded;
    save (values);
}

void Settings::setHelpPopOut (bool poppedOut)
{
    auto values = load();
    values.helpPopOut = poppedOut;
    save (values);
}

void Settings::setHelpWindow (const juce::String& state)
{
    auto values = load();
    values.helpWindow = state;
    save (values);
}

int Settings::seededBankRevision (const juce::String& bank)
{
    const auto values = load();
    const auto found = values.seededBanks.find (bank);
    return found == values.seededBanks.end() ? 0 : found->second;
}

void Settings::setSeededBankRevision (const juce::String& bank, int revision)
{
    auto values = load();
    values.seededBanks[bank] = revision;
    save (values);
}

juce::String Settings::defaultAuthor()
{
    return load().defaultAuthor;
}

void Settings::setDefaultAuthor (const juce::String& name)
{
    auto values = load();
    values.defaultAuthor = name.trim().substring (0, 64);
    save (values);
}

juce::String Settings::lastFolder()
{
    return load().lastFolder;
}

void Settings::setLastFolder (const juce::String& path)
{
    auto values = load();
    values.lastFolder = path;
    save (values);
}

bool Settings::isFavourite (const juce::String& presetId)
{
    return presetId.isNotEmpty() && load().favourites.contains (presetId);
}

void Settings::setFavourite (const juce::String& presetId, bool favourite)
{
    if (presetId.isEmpty())
        return;

    auto values = load();

    if (favourite == values.favourites.contains (presetId))
        return;

    if (favourite)
        values.favourites.add (presetId);
    else
        values.favourites.removeString (presetId);

    save (values);
}

juce::StringArray Settings::favourites()
{
    return load().favourites;
}

int Settings::removeFavourites (const juce::StringArray& presetIds)
{
    auto values = load();
    int removed = 0;

    for (const auto& id : presetIds)
        if (const int index = values.favourites.indexOf (id); index >= 0)
        {
            values.favourites.remove (index);
            ++removed;
        }

    if (removed > 0)
        save (values);   // once, however many there were

    return removed;
}

void Settings::setFileOverride (const juce::File& file)
{
    cache() = {};
    cache().fileOverride = file;
}
} // namespace ug

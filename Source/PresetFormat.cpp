// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PresetLibraryInternal.h"

#include <algorithm>
#include <cmath>

namespace ug::presetlib
{
/** The format version of a preset or bank file: its `formatVersion` marker, or for the files of 0.31 and 0.32 (which only had
    `version`) and of the original format (version 1) that number. */
int formatVersionOf (const juce::var& root)
{
    return root.hasProperty ("formatVersion") ? static_cast<int> (root.getProperty ("formatVersion", 0))
                                              : static_cast<int> (root.getProperty ("version", 0));
}

juce::String nowText()
{
    return juce::Time::getCurrentTime().toISO8601 (true);
}

void roundSwitches (PresetValues& values)
{
    for (int i = 0; i < kNumParams; ++i)
        if (isBoolParameter (i))
            values[static_cast<size_t> (i)] = values[static_cast<size_t> (i)] >= 0.5f ? 1.0f : 0.0f;
}

void setDefaults (PresetValues& values)
{
    for (int i = 0; i < kNumParams; ++i)
        values[static_cast<size_t> (i)] = defaultValue (i);
}

bool isNumber (const juce::var& v)
{
    return v.isInt() || v.isInt64() || v.isDouble() || v.isBool();
}

/** Reads the id, the metadata and the parameter values of a preset (a single file, or one entry of a bundle). A preset in the
    original format (`original`) has its patterns converted to the pattern parameters. */
bool readPresetObject (const juce::var& object, PresetMeta* meta, PresetValues* values, bool original, MacroLayer* macroLayer)
{
    if (object.getDynamicObject() == nullptr)
        return false;

    const auto params = object.getProperty ("params", {});
    const auto* paramObject = params.getDynamicObject();
    if (paramObject == nullptr)
        return false;

    if (macroLayer != nullptr)
    {
        *macroLayer = {};
        macros::fromVar (object.getProperty ("macros", {}), *macroLayer);   // a file without them (or a damaged block) has none
    }

    if (meta != nullptr)
    {
        *meta = {};
        meta->id = object.getProperty ("id", {}).toString().trim();

        const auto info = object.getProperty ("metadata", {});
        if (info.getDynamicObject() != nullptr)
        {
            meta->author      = info.getProperty ("author", {}).toString();
            meta->category    = info.getProperty ("category", {}).toString();
            meta->description = info.getProperty ("description", {}).toString();
            meta->createdAt   = info.getProperty ("createdAt", {}).toString();
            meta->modifiedAt  = info.getProperty ("modifiedAt", {}).toString();

            const auto tags = info.getProperty ("tags", {});
            if (const auto* list = tags.getArray())
                for (const auto& tag : *list)
                    if (tag.isString() && tag.toString().trim().isNotEmpty())
                        meta->tags.add (tag.toString().trim());
        }
    }

    if (values != nullptr)
    {
        setDefaults (*values);
        if (original)
            setLegacyDefaults (*values);

        for (const auto& property : paramObject->getProperties())
        {
            const int index = indexFromId (property.name.toString());

            if (index < 0 || ! isNumber (property.value))
                continue;

            const double value = static_cast<double> (property.value);
            if (std::isfinite (value))
                (*values)[static_cast<size_t> (index)] = juce::jlimit (0.0f, 1.0f, static_cast<float> (value));
        }

        roundSwitches (*values);

        if (original)
            convertLegacyPatterns (*values);
    }

    return true;
}

/** The XML presets of versions 0.10 to 0.12: <UltraGatePreset version="1"><Param id="p042" value="0.3"/>... */
bool readLegacyXml (const juce::XmlElement& xml, PresetValues* values)
{
    if (! xml.hasTagName (kLegacyRootTag))
        return false;

    if (values != nullptr)
    {
        setDefaults (*values);
        setLegacyDefaults (*values);

        for (const auto* param : xml.getChildWithTagNameIterator ("Param"))
        {
            const int index = indexFromId (param->getStringAttribute ("id"));
            const double value = param->getDoubleAttribute ("value", -1.0);

            if (index >= 0 && std::isfinite (value))
                (*values)[static_cast<size_t> (index)] = juce::jlimit (0.0f, 1.0f, static_cast<float> (value));
        }

        roundSwitches (*values);
        convertLegacyPatterns (*values);
    }

    return true;
}

juce::var makePresetVar (const juce::String& name, const PresetMeta& meta, const PresetValues& values, bool withFormat, const MacroLayer* macroLayer)
{
    auto* root = new juce::DynamicObject();
    juce::var result (root);

    if (withFormat)
    {
        root->setProperty ("format", kPresetFormat);
        root->setProperty ("version", PresetLibrary::kPresetVersion);              // (what 0.31 and 0.32 read)
        root->setProperty ("formatVersion", PresetLibrary::kPresetFormatVersion);  // the marker of the new format: a file without it is in the legacy format
    }

    root->setProperty ("id", meta.id);
    root->setProperty ("name", name);

    juce::Array<juce::var> tags;
    for (const auto& tag : meta.tags)
        tags.add (tag);

    auto* info = new juce::DynamicObject();
    info->setProperty ("author", meta.author);
    info->setProperty ("category", meta.category);
    info->setProperty ("tags", tags);
    info->setProperty ("description", meta.description);
    info->setProperty ("createdAt", meta.createdAt);
    info->setProperty ("modifiedAt", meta.modifiedAt);
    root->setProperty ("metadata", juce::var (info));

    auto* params = new juce::DynamicObject();
    for (int i = 0; i < kNumParams; ++i)
        if (! isLegacyPatternParameter (i) && ! ((isMacroParameter (i) || isPuckParameter (i) || isAnimatorParameter (i)) && values[static_cast<size_t> (i)] == 0.0f))   // the original's pattern parameters are not used any more; a macro, the puck or the animator at 0 is the default
            params->setProperty (paramId (i), std::round (static_cast<double> (values[static_cast<size_t> (i)]) * 1.0e6) / 1.0e6);
    root->setProperty ("params", juce::var (params));

    if (macroLayer != nullptr)
    {
        const auto layer = macros::toVar (*macroLayer);
        if (! layer.isVoid())
            root->setProperty ("macros", layer);
    }

    return result;
}

juce::String toJsonText (const juce::var& value)
{
    return juce::JSON::toString (value, juce::JSON::FormatOptions().withSpacing (juce::JSON::Spacing::multiLine)
                                                                     .withMaxDecimalPlaces (6));
}

/** Writes JSON through a temporary file, so an interrupted write leaves the old file intact; `makeFolder` first makes the folder it goes into. */
bool writeJsonFile (const juce::File& file, const juce::var& value, bool makeFolder)
{
    if (makeFolder && ! file.getParentDirectory().createDirectory().wasOk())
        return false;

    return file.replaceWithText (toJsonText (value), false, false, "\n");
}

bool writePresetFile (const juce::File& file, const juce::String& name, const PresetMeta& meta, const PresetValues& values, const MacroLayer* macroLayer)
{
    return writeJsonFile (file, makePresetVar (name, meta, values, true, macroLayer), true);
}

// --- bank.json ------------------------------------------------------------------------------------------
BankFile readBankFile (const juce::File& folder)
{
    BankFile result;
    const auto file = folder.getChildFile (kBankFileName);

    if (! file.existsAsFile() || file.getSize() > kMaxFileSize)
        return result;

    const auto root = juce::JSON::parse (file.loadFileAsString());
    if (root.getProperty ("format", {}).toString() != kBankFileFormat)
        return result;

    result.exists = true;

    const auto info = root.getProperty ("bankMetadata", {});
    result.author      = info.getProperty ("author", {}).toString();
    result.description = info.getProperty ("description", {}).toString();
    result.createdAt   = info.getProperty ("createdAt", {}).toString();
    result.revision    = info.getProperty ("revision", 0);

    const auto order = root.getProperty ("order", {});
    if (const auto* names = order.getArray())
        for (const auto& name : *names)
            if (name.toString().isNotEmpty())
                result.order.add (name.toString());

    return result;
}

bool writeBankFile (const juce::File& folder, const BankFile& bank)
{
    auto* root = new juce::DynamicObject();
    juce::var result (root);
    root->setProperty ("format", kBankFileFormat);
    root->setProperty ("version", PresetLibrary::kFormatVersion);

    auto* info = new juce::DynamicObject();
    info->setProperty ("author", bank.author);
    info->setProperty ("description", bank.description);
    info->setProperty ("createdAt", bank.createdAt);
    info->setProperty ("revision", bank.revision);
    root->setProperty ("bankMetadata", juce::var (info));

    juce::Array<juce::var> order;
    for (const auto& name : bank.order)
        order.add (name);
    root->setProperty ("order", order);

    return writeJsonFile (folder.getChildFile (kBankFileName), result, false);
}

// --- banks.json: the order of the banks ---------------------------------------------------------------
juce::StringArray readBankListOrder()
{
    juce::StringArray order;
    const auto file = PresetLibrary::getFolder().getChildFile (kBankListFileName);

    if (! file.existsAsFile() || file.getSize() > kMaxFileSize)
        return order;

    const auto root = juce::JSON::parse (file.loadFileAsString());
    if (root.getProperty ("format", {}).toString() != kBankListFormat)
        return order;

    if (const auto* names = root.getProperty ("order", {}).getArray())
        for (const auto& name : *names)
            if (name.toString().isNotEmpty())
                order.add (name.toString());

    return order;
}

bool writeBankListOrder (const juce::StringArray& order)
{
    auto* root = new juce::DynamicObject();
    juce::var result (root);
    root->setProperty ("format", kBankListFormat);
    root->setProperty ("version", PresetLibrary::kFormatVersion);

    juce::Array<juce::var> names;
    for (const auto& name : order)
        names.add (name);
    root->setProperty ("order", names);

    return writeJsonFile (PresetLibrary::getFolder().getChildFile (kBankListFileName), result, true);
}

bool readJsonPresetText (const juce::String& text, const ReadTargets& out)
{
    const auto root = juce::JSON::parse (text);

    if (root.getProperty ("format", {}).toString() != kPresetFormat)
        return false;

    const int version = formatVersionOf (root);
    if (version < 1 || version > PresetLibrary::kPresetFormatVersion)   // written by a newer UltraGate: do not guess
        return false;

    if (out.original != nullptr)
        *out.original = version < 2;

    if (out.formatVersion != nullptr)
        *out.formatVersion = version;

    return readPresetObject (root, out.meta, out.values, version < 2, out.macroLayer);
}

/** The XML presets of 0.10 to 0.12: always the original format, and they have no metadata. */
bool readLegacyXmlPresetText (const juce::String& text, const ReadTargets& out)
{
    const auto xml = juce::XmlDocument::parse (text);
    if (xml == nullptr)
        return false;

    if (out.meta != nullptr)
        *out.meta = {};

    if (out.original != nullptr)
        *out.original = true;

    if (out.formatVersion != nullptr)
        *out.formatVersion = 1;

    return readLegacyXml (*xml, out.values);
}

/** The name, notes and revision of a bundle, from its envelope; false when it is not a bundle this version can read. */
bool readBundleEnvelope (const juce::var& root, int& version, PresetLibrary::Bundle& bundle)
{
    if (root.getProperty ("format", {}).toString() != kBundleFormat)
        return false;

    version = formatVersionOf (root);
    if (version < 1 || version > PresetLibrary::kPresetFormatVersion)
        return false;

    const auto info = root.getProperty ("bankMetadata", {});
    bundle.name        = PresetLibrary::sanitiseName (info.getProperty ("name", {}).toString());
    bundle.author      = info.getProperty ("author", {}).toString();
    bundle.description = info.getProperty ("description", {}).toString();
    bundle.createdAt   = info.getProperty ("createdAt", {}).toString();
    bundle.revision    = juce::jmax (1, static_cast<int> (info.getProperty ("revision", 1)));

    return bundle.name.isNotEmpty();
}

/** The presets of a bundle, in order; an entry that cannot be read, or has no usable name, is left out. */
void readBundlePresets (const juce::Array<juce::var>& list, int version, PresetLibrary::Bundle& bundle)
{
    const bool original = version < 2;

    for (const auto& entry : list)
    {
        PresetInfo preset;
        if (! readPresetObject (entry, &preset.meta, &preset.values, original, &preset.macroLayer))
            continue;

        preset.legacy = original;
        preset.formatVersion = version;

        preset.ref = { bundle.name, PresetLibrary::sanitiseName (entry.getProperty ("name", {}).toString()) };
        if (preset.ref.isValid())
            bundle.presets.push_back (std::move (preset));
    }
}
} // namespace ug::presetlib

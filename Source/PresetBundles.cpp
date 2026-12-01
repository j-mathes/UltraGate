// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
// Bundles (.ugbank), the built-in banks, repairing ids, import and export: the part of PresetLibrary that moves whole banks and presets between files.
#include "PresetLibrary.h"

#include "PresetLibraryInternal.h"

#include <algorithm>
#include <cmath>
#include <set>

#include <BinaryData.h>

#include "Settings.h"

namespace ug
{
using namespace presetlib;

bool PresetLibrary::parseBundle (const juce::String& json, Bundle& result)
{
    const auto root = juce::JSON::parse (json);

    int version = 0;
    Bundle bundle;
    if (! readBundleEnvelope (root, version, bundle))
        return false;

    const auto presets = root.getProperty ("presets", {});
    const auto* list = presets.getArray();
    if (list == nullptr)
        return false;

    readBundlePresets (*list, version, bundle);

    result = std::move (bundle);
    return true;
}

int PresetLibrary::installBundle (const Bundle& bundle, const juce::String& bankName, bool overwrite, bool* orderSaved)
{
    if (orderSaved != nullptr)
        *orderSaved = false;

    const auto bank = sanitiseName (bankName.isNotEmpty() ? bankName : bundle.name);
    const auto folder = folderFor (bank);

    if (folder == juce::File() || ! folder.createDirectory().wasOk())
        return 0;

    auto bankFile = readBankFile (folder);
    const auto now = nowText();

    if (! bankFile.exists)
    {
        bankFile.author = bundle.author;
        bankFile.description = bundle.description;
        bankFile.createdAt = bundle.createdAt.isNotEmpty() ? bundle.createdAt : now;
    }

    bankFile.revision = juce::jmax (bankFile.revision, bundle.revision);

    int written = 0;

    for (const auto& preset : bundle.presets)
    {
        const auto name = sanitiseName (preset.ref.name);
        if (name.isEmpty())
            continue;

        const auto target = folder.getChildFile (name + kExtension);

        if (! target.existsAsFile() || overwrite)
        {
            auto meta = preset.meta;
            if (meta.id.isEmpty())
                meta.id = juce::Uuid().toString();
            if (meta.createdAt.isEmpty())
                meta.createdAt = now;
            if (meta.modifiedAt.isEmpty())
                meta.modifiedAt = now;

            if (writePresetFile (target, name, meta, preset.values, &preset.macroLayer))
                ++written;
        }

        if (! bankFile.order.contains (name, true))
            bankFile.order.add (name);
    }

    const bool saved = writeBankFile (folder, bankFile);
    if (orderSaved != nullptr)
        *orderSaved = saved;

    return written;
}

int PresetLibrary::installEmbedded (bool respectSeededRevision, bool overwrite)
{
    int total = 0;

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const char* resource = BinaryData::namedResourceList[i];

        if (! juce::String (BinaryData::getNamedResourceOriginalFilename (resource)).endsWithIgnoreCase (".ugbank"))
            continue;

        int size = 0;
        const char* data = BinaryData::getNamedResource (resource, size);

        Bundle bundle;
        if (data == nullptr || ! parseBundle (juce::String::fromUTF8 (data, size), bundle))
            continue;

        if (respectSeededRevision && Settings::seededBankRevision (bundle.name) >= bundle.revision)
            continue;   // already installed (and maybe deleted since): leave it alone

        total += installBundle (bundle, bundle.name, overwrite);
        Settings::setSeededBankRevision (bundle.name, bundle.revision);
    }

    return total;
}

int PresetLibrary::installEmbeddedBanks()
{
    return installEmbedded (true, false);
}

int PresetLibrary::restoreEmbeddedBanks (bool overwrite)
{
    return installEmbedded (false, overwrite);
}

int PresetLibrary::repairIds()
{
    int changed = 0;
    juce::StringArray seen;

    for (auto& bank : scan())
        for (auto& preset : bank.presets)
        {
            if (preset.meta.id.isNotEmpty() && ! seen.contains (preset.meta.id))
            {
                seen.add (preset.meta.id);
                continue;
            }

            auto meta = preset.meta;
            meta.id = juce::Uuid().toString();

            const auto now = nowText();
            if (meta.createdAt.isEmpty())
                meta.createdAt = now;
            if (meta.modifiedAt.isEmpty())
                meta.modifiedAt = now;

            if (writePresetFile (preset.file, preset.file.getFileNameWithoutExtension(), meta, preset.values, &preset.macroLayer))
            {
                seen.add (meta.id);
                ++changed;
            }
        }

    return changed;
}

// ---------------------------------------------------------------------------
// Import and export
// ---------------------------------------------------------------------------
namespace
{
    constexpr juce::int64 kMaxImportSize = 20 * 1024 * 1024;

    /** `name`, or `name (2)`, `name (3)`... until `isTaken` says it is free. A name is cut short to leave room for the suffix. */
    template <typename IsTaken>
    juce::String uniqueName (const juce::String& name, IsTaken isTaken)
    {
        if (! isTaken (name))
            return name;

        for (int n = 2; n < 1000; ++n)
        {
            const auto suffix = " (" + juce::String (n) + ")";
            const auto candidate = name.substring (0, PresetLibrary::kMaxNameLength - suffix.length()).trim() + suffix;

            if (! isTaken (candidate))
                return candidate;
        }

        return name + " " + juce::Uuid().toString().substring (0, 6);
    }
}

PresetLibrary::ImportResult PresetLibrary::importFile (const juce::File& file, const juce::String& targetBank)
{
    ImportResult result;

    if (! file.existsAsFile())
    {
        result.error = "The file does not exist.";
        return result;
    }

    if (file.getSize() > kMaxImportSize)
    {
        result.error = "The file is too large to be a preset or a bank.";
        return result;
    }

    const auto text = file.loadFileAsString();

    // a bank: a new bank (a folder) with fresh ids, so it never collides with what is there
    Bundle bundle;
    if (text.trimStart().startsWithChar ('{') && parseBundle (text, bundle))
    {
        if (bundle.presets.empty())
        {
            result.error = "The bank has no presets.";
            return result;
        }

        const auto bank = uniqueName (bundle.name, [] (const juce::String& candidate)
        {
            return candidate.equalsIgnoreCase (defaultBank()) || getFolder().getChildFile (candidate).exists();
        });

        juce::StringArray used;
        for (auto& preset : bundle.presets)
        {
            const auto name = uniqueName (sanitiseName (preset.ref.name), [&used] (const juce::String& candidate) { return used.contains (candidate, true); });
            used.add (name);
            preset.ref.name = name;
            preset.meta = cleanInfo (preset.meta);
            preset.meta.id = juce::Uuid().toString();
            preset.meta.createdAt = preset.meta.modifiedAt = nowText();
        }

        bool orderSaved = true;
        result.presets = installBundle (bundle, bank, false, &orderSaved);
        result.ok = result.presets > 0;
        result.bank = bank;

        if (! result.ok)
            result.error = "Could not write the bank.";
        else if (! orderSaved)
            result.note = "The play order of the presets could not be saved, so they are listed by name.";

        return result;
    }

    // one preset (JSON, or the XML of older versions), into the target bank under its file name
    PresetValues values {};
    PresetMeta meta;
    MacroLayer macroLayer;

    if (! readFile (file, &values, &meta, nullptr, nullptr, &macroLayer))
    {
        result.error = "This is not an UltraGate preset or bank file.";
        return result;
    }

    auto bank = sanitiseName (targetBank);
    if (bank.isEmpty())
        bank = defaultBank();

    auto name = sanitiseName (file.getFileNameWithoutExtension());
    if (name.isEmpty())
        name = "Imported preset";

    name = uniqueName (name, [&bank] (const juce::String& candidate) { return exists ({ bank, candidate }); });

    meta.id = {};   // a fresh id: the file may be a copy of a preset that is already here
    meta.createdAt = {};

    if (! save ({ bank, name }, values, &meta, &macroLayer))
    {
        result.error = "Could not write the preset.";
        return result;
    }

    result.ok = true;
    result.presets = 1;
    result.bank = bankNameOf (folderFor (bank));
    return result;
}

std::optional<PresetRef> PresetLibrary::saveAsNewFormat (const PresetRef& ref)
{
    PresetInfo info;
    if (! load (ref, info))
        return std::nullopt;

    const auto bank = info.ref.bank;
    const auto base = info.ref.name.substring (0, kMaxNameLength - 13).trim() + " (new format)";
    const auto name = uniqueName (sanitiseName (base), [&bank] (const juce::String& candidate) { return exists ({ bank, candidate }); });

    auto meta = info.meta;
    meta.id = {};          // a copy of its own: a new id and creation time
    meta.createdAt = {};

    const PresetRef target { bank, name };
    if (! save (target, info.values, &meta, &info.macroLayer))
        return std::nullopt;

    return target;
}

juce::String PresetLibrary::saveBankAsNewFormat (const juce::String& bank)
{
    const auto info = scanBank (bank);
    if (! info.has_value() || info->presets.empty())
        return {};

    const auto base = info->name.substring (0, kMaxNameLength - 13).trim() + " (new format)";
    const auto target = uniqueName (sanitiseName (base), [] (const juce::String& candidate)
    {
        return candidate.equalsIgnoreCase (defaultBank()) || getFolder().getChildFile (candidate).exists();
    });

    const auto now = nowText();
    Bundle bundle;
    bundle.name = target;
    bundle.author = info->author;
    bundle.description = info->description;
    bundle.createdAt = now;

    for (auto preset : info->presets)
    {
        preset.file = {};
        preset.legacy = false;
        preset.formatVersion = kPresetFormatVersion;
        preset.ref = { target, preset.ref.name };
        preset.meta.id = juce::Uuid().toString();
        preset.meta.createdAt = preset.meta.modifiedAt = now;
        bundle.presets.push_back (std::move (preset));
    }

    return installBundle (bundle, target, false) > 0 ? target : juce::String();
}

bool PresetLibrary::exportPreset (const PresetRef& ref, const juce::File& file)
{
    PresetInfo preset;

    if (! load (ref, preset) || file == juce::File())
        return false;

    return writeJsonFile (file, makePresetVar (preset.ref.name, preset.meta, preset.values, true, &preset.macroLayer), true);
}

bool PresetLibrary::exportBank (const juce::String& bank, const juce::File& file)
{
    const auto info = scanBank (bank);

    if (! info.has_value() || file == juce::File())
        return false;

    auto* root = new juce::DynamicObject();
    juce::var result (root);
    root->setProperty ("format", kBundleFormat);
    root->setProperty ("version", kPresetVersion);
    root->setProperty ("formatVersion", kPresetFormatVersion);

    auto* meta = new juce::DynamicObject();
    meta->setProperty ("name", info->name);
    meta->setProperty ("author", info->author);
    meta->setProperty ("description", info->description);
    meta->setProperty ("createdAt", nowText());
    meta->setProperty ("revision", 1);
    root->setProperty ("bankMetadata", juce::var (meta));

    juce::Array<juce::var> presets;
    for (const auto& preset : info->presets)
        presets.add (makePresetVar (preset.ref.name, preset.meta, preset.values, false, &preset.macroLayer));
    root->setProperty ("presets", presets);

    return writeJsonFile (file, result, true);
}
} // namespace ug

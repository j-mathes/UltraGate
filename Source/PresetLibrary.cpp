// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PresetLibrary.h"

#include "PresetLibraryInternal.h"

#include <algorithm>
#include <atomic>
#include <climits>
#include <cmath>
#include <map>
#include <set>

#include "Settings.h"

namespace ug
{
namespace
{
    juce::File& folderOverride()
    {
        static juce::File folder;
        return folder;
    }

    bool isReservedDeviceName (const juce::String& name)
    {
        static const char* const reserved[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6",
                                                "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6",
                                                "LPT7", "LPT8", "LPT9" };
        const auto upper = name.upToFirstOccurrenceOf (".", false, false).trim().toUpperCase();

        for (const auto* r : reserved)
            if (upper == r)
                return true;

        return false;
    }
}

namespace presetlib
{
bool isVisiblePresetFile (const juce::File& file)
{
    return ! file.getFileName().startsWith (".");   // temporary files are hidden by a leading dot
}

/** True if `name` can be used as a single path component: no separators or characters Windows does not allow, and
    not "." or "..". Names that already exist on disk are looked up as they are (they may be longer than a name typed
    in the plugin, which is limited to kMaxNameLength); only names that are typed or imported are sanitised. */
bool isSafeComponent (const juce::String& name)
{
    const auto trimmed = name.trim();
    return trimmed.isNotEmpty() && trimmed != "." && trimmed != ".." && ! trimmed.containsAnyOf ("\\/:*?\"<>|");
}

/** The folder of a bank. Presets outside any folder belong to the default bank, unless a folder of that name exists. */
juce::File folderFor (const juce::String& bank)
{
    if (! isSafeComponent (bank))
        return {};

    const auto clean = bank.trim();
    const auto root = PresetLibrary::getFolder();
    const auto sub = root.getChildFile (clean);

    if (clean.equalsIgnoreCase (PresetLibrary::defaultBank()) && ! sub.isDirectory())
        return root;

    return sub;
}

juce::String bankNameOf (const juce::File& folder)
{
    return folder == PresetLibrary::getFolder() ? PresetLibrary::defaultBank() : folder.getFileName();
}

juce::File findFile (const PresetRef& ref)
{
    if (! isSafeComponent (ref.name))
        return {};

    const auto name = ref.name.trim();
    const auto bank = ref.bank.isEmpty() ? PresetLibrary::defaultBank() : ref.bank;
    const auto folder = folderFor (bank);
    if (folder == juce::File())
        return {};

    auto file = folder.getChildFile (name + kExtension);

    if (! file.existsAsFile() && bank.equalsIgnoreCase (PresetLibrary::defaultBank()))
    {
        const auto rootFile = PresetLibrary::getFolder().getChildFile (name + kExtension);
        if (rootFile.existsAsFile())
            return rootFile;
    }

    return file;
}
} // namespace presetlib

using namespace presetlib;

const juce::String& PresetLibrary::defaultBank()
{
    static const juce::String name ("Uncategorized");
    return name;
}

juce::File PresetLibrary::getFolder()
{
    if (folderOverride() != juce::File())
        return folderOverride();

    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("UltraGate")
               .getChildFile ("Presets");
}

void PresetLibrary::setFolderOverride (const juce::File& folder)
{
    folderOverride() = folder;
    clearScanCache();
}

juce::File PresetLibrary::ensureFolder()
{
    const auto folder = getFolder();
    return folder.createDirectory().wasOk() && folder.isDirectory() ? folder : juce::File();
}

int PresetLibrary::filesRead()
{
    return presetlib::filesParsed();
}

void PresetLibrary::clearScanCache()
{
    presetlib::clearScanCache();
}

juce::String PresetLibrary::sanitiseName (const juce::String& name)
{
    auto cleaned = name.removeCharacters ("\\/:*?\"<>|");

    juce::String result;
    for (auto c : cleaned)
        if (c >= 32)   // no control characters
            result += c;

    result = result.trim();
    if (result.length() > kMaxNameLength)
        result = result.substring (0, kMaxNameLength).trim();

    while (result.endsWithChar ('.'))   // Windows drops trailing dots
        result = result.dropLastCharacters (1).trim();

    return isReservedDeviceName (result) ? juce::String() : result;
}

// ---------------------------------------------------------------------------
// Reading
// ---------------------------------------------------------------------------
bool PresetLibrary::readFile (const juce::File& file, PresetValues* values, PresetMeta* meta, bool* original, int* formatVersion, MacroLayer* macroLayer)
{
    if (original != nullptr)
        *original = false;

    if (formatVersion != nullptr)
        *formatVersion = kPresetFormatVersion;

    if (macroLayer != nullptr)
        *macroLayer = {};

    if (! file.existsAsFile() || file.getSize() > kMaxFileSize)
        return false;

    const auto text = file.loadFileAsString();
    const auto first = text.trimStart().substring (0, 1);
    const ReadTargets targets { values, meta, original, formatVersion, macroLayer };

    if (first == "{")
        return readJsonPresetText (text, targets);

    if (first == "<")
        return readLegacyXmlPresetText (text, targets);

    return false;
}

juce::StringArray PresetLibrary::listBanks()
{
    juce::StringArray names;
    const auto root = getFolder();

    for (const auto& folder : root.findChildFiles (juce::File::findDirectories, false))
        if (! folder.getFileName().startsWith ("."))
            names.add (folder.getFileName());

    bool looseDefault = false;
    for (const auto& file : root.findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExtension))
        looseDefault = looseDefault || isVisiblePresetFile (file);

    const bool hasDefault = names.contains (defaultBank(), true) || looseDefault;
    names.removeString (defaultBank(), true);
    names.sortNatural();

    // banks the user has placed come first, in their order
    juce::StringArray ordered;
    for (const auto& name : readBankListOrder())
    {
        const int found = names.indexOf (name, true);
        if (found >= 0)
        {
            ordered.add (names[found]);
            names.remove (found);
        }
    }

    ordered.addArray (names);
    names = ordered;

    if (hasDefault)
        names.add (defaultBank());   // the catch-all bank goes last

    return names;
}

std::optional<BankInfo> PresetLibrary::scanBank (const juce::String& bank)
{
    const auto folder = folderFor (bank);
    if (folder == juce::File() || ! folder.isDirectory())
        return std::nullopt;

    BankInfo info;
    info.name = bankNameOf (folder);
    info.folder = folder;

    std::vector<PresetInfo> found;
    scanFolder (folder, info.name, found);

    if (info.name.equalsIgnoreCase (defaultBank()) && folder != getFolder())
        scanFolder (getFolder(), info.name, found);   // loose presets still belong to the default bank when a folder of that name exists

    const auto bankFile = readBankFile (folder);
    info.author = bankFile.author;
    info.description = bankFile.description;
    info.presets = std::move (found);
    const auto position = [&bankFile] (const juce::String& name)
    {
        const int found = bankFile.order.indexOf (name, true);
        return found < 0 ? INT_MAX : found;
    };

    std::sort (info.presets.begin(), info.presets.end(), [&position] (const PresetInfo& a, const PresetInfo& b)
    {
        const int pa = position (a.ref.name), pb = position (b.ref.name);
        return pa != pb ? pa < pb : a.ref.name.compareNatural (b.ref.name, false) < 0;
    });

    return info;
}

std::vector<BankInfo> PresetLibrary::scan()
{
    std::vector<BankInfo> banks;

    for (const auto& name : listBanks())
        if (auto bank = scanBank (name))
            banks.push_back (std::move (*bank));

    return banks;
}

bool PresetLibrary::exists (const PresetRef& ref)
{
    return findFile (ref).existsAsFile();
}

int PresetLibrary::positionInBank (const PresetRef& ref)
{
    const auto bank = scanBank (ref.bank.isEmpty() ? defaultBank() : ref.bank);
    if (! bank.has_value())
        return 0;

    for (size_t i = 0; i < bank->presets.size(); ++i)
        if (bank->presets[i].ref.name.equalsIgnoreCase (ref.name.trim()))
            return static_cast<int> (i) + 1;

    return 0;
}

juce::String PresetLibrary::hostLimitNote (const PresetRef& ref)
{
    const int position = positionInBank (ref);

    return position > kMaxHostPrograms
               ? "Number " + juce::String (position) + ": past the " + juce::String (kMaxHostPrograms) + " host programs."
               : juce::String();
}

bool PresetLibrary::load (const PresetRef& ref, PresetInfo& result)
{
    const auto file = findFile (ref);
    if (file == juce::File() || ! file.existsAsFile())
        return false;

    PresetInfo loaded;
    if (! readFile (file, &loaded.values, &loaded.meta, &loaded.legacy, &loaded.formatVersion, &loaded.macroLayer))
        return false;

    loaded.file = file;
    loaded.ref = { bankNameOf (file.getParentDirectory()), file.getFileNameWithoutExtension() };
    result = std::move (loaded);
    return true;
}

std::optional<PresetRef> PresetLibrary::findById (const juce::String& id)
{
    if (id.isEmpty())
        return std::nullopt;

    for (const auto& bank : scan())
        for (const auto& preset : bank.presets)
            if (preset.meta.id == id)
                return preset.ref;

    return std::nullopt;
}

// ---------------------------------------------------------------------------
// Changing
// ---------------------------------------------------------------------------
bool PresetLibrary::save (const PresetRef& ref, const PresetValues& values, const PresetMeta* info, const MacroLayer* macroLayer)
{
    const auto name = sanitiseName (ref.name);
    const auto folder = folderFor (ref.bank.isEmpty() ? defaultBank() : ref.bank);

    if (name.isEmpty() || folder == juce::File())
        return false;

    const auto file = folder.getChildFile (name + kExtension);

    PresetMeta meta;
    if (file.existsAsFile())
        readFile (file, nullptr, &meta);   // keep the id, tags and notes of a preset that is being updated

    if (info != nullptr)
    {
        const auto cleaned = cleanInfo (*info);
        meta.author = cleaned.author;
        meta.category = cleaned.category;
        meta.tags = cleaned.tags;
        meta.description = cleaned.description;
    }

    if (meta.id.isEmpty())
        meta.id = juce::Uuid().toString();

    const auto now = nowText();
    if (meta.createdAt.isEmpty())
        meta.createdAt = now;
    meta.modifiedAt = now;

    return writePresetFile (file, name, meta, values, macroLayer);
}

bool PresetLibrary::updateInfo (const PresetRef& ref, const PresetMeta& info)
{
    const auto file = findFile (ref);
    PresetValues values {};
    PresetMeta meta;
    MacroLayer macroLayer;

    if (file == juce::File() || ! readFile (file, &values, &meta, nullptr, nullptr, &macroLayer))
        return false;

    const auto cleaned = cleanInfo (info);
    meta.author = cleaned.author;
    meta.category = cleaned.category;
    meta.tags = cleaned.tags;
    meta.description = cleaned.description;

    if (meta.id.isEmpty())
        meta.id = juce::Uuid().toString();

    const auto now = nowText();
    if (meta.createdAt.isEmpty())
        meta.createdAt = now;
    meta.modifiedAt = now;

    return writePresetFile (file, file.getFileNameWithoutExtension(), meta, values, &macroLayer);
}

const juce::StringArray& PresetLibrary::categories()
{
    static const juce::StringArray list { "Gates", "Delay", "Filter", "Modulation", "Chains", "Drums", "Bass", "Synths",
                                          "Guitars", "Keys", "Vocals", "FX", "Random", "Other" };
    return list;
}

juce::StringArray PresetLibrary::parseTags (const juce::String& text)
{
    juce::StringArray tags;

    for (auto tag : juce::StringArray::fromTokens (text.replaceCharacters ("\r\n;", "   "), ",", "\""))
    {
        tag = tag.trim().substring (0, 24).trim();

        if (tag.isNotEmpty() && ! tags.contains (tag, true) && tags.size() < 12)
            tags.add (tag);
    }

    return tags;
}

PresetMeta PresetLibrary::cleanInfo (PresetMeta info)
{
    info.author = info.author.replaceCharacters ("\r\n\t", "   ").trim().substring (0, 64);
    info.category = info.category.replaceCharacters ("\r\n\t", "   ").trim().substring (0, 32);
    info.description = info.description.trim().substring (0, 500);

    juce::StringArray tags;
    for (const auto& tag : info.tags)
        tags.addArray (parseTags (tag));   // also splits anything with a comma in it
    tags.removeDuplicates (true);
    while (tags.size() > 12)
        tags.remove (tags.size() - 1);

    info.tags = tags;
    return info;
}

bool PresetLibrary::remove (const PresetRef& ref)
{
    const auto file = findFile (ref);
    return file != juce::File() && file.existsAsFile() && file.deleteFile();
}

bool PresetLibrary::rename (const PresetRef& ref, const juce::String& newName)
{
    const auto from = findFile (ref);
    const auto clean = sanitiseName (newName);

    if (from == juce::File() || clean.isEmpty() || ! from.existsAsFile())
        return false;

    const auto to = from.getSiblingFile (clean + kExtension);
    const bool sameNameDifferentCase = from.getFileName().equalsIgnoreCase (to.getFileName());

    if (to.existsAsFile() && ! sameNameDifferentCase)
        return false;

    PresetValues values {};
    PresetMeta meta;
    MacroLayer macroLayer;
    const bool isJson = readFile (from, &values, &meta, nullptr, nullptr, &macroLayer) && juce::String (from.loadFileAsString()).trimStart().startsWithChar ('{');

    // Three things change together: the place in the bank's play order, the file name and the name inside the file. The order goes first,
    // while nothing else has changed, and a step that fails puts back what the steps before it did, so a failed rename leaves the preset as it was.
    const auto folder = to.getParentDirectory();
    const auto bankFile = readBankFile (folder);
    const int position = bankFile.order.indexOf (from.getFileNameWithoutExtension(), true);

    if (position >= 0)
    {
        auto renamed = bankFile;
        renamed.order.set (position, clean);

        if (! writeBankFile (folder, renamed))
            return false;
    }

    const auto putOrderBack = [&] { if (position >= 0) writeBankFile (folder, bankFile); };

    if (! from.moveFileTo (to))
    {
        putOrderBack();
        return false;
    }

    if (isJson)
    {
        meta.modifiedAt = nowText();

        if (! writePresetFile (to, clean, meta, values, &macroLayer))   // keep the name inside the file in step with the file name
        {
            to.moveFileTo (from);
            putOrderBack();
            return false;
        }
    }

    return true;
}

// ---------------------------------------------------------------------------
// Banks
// ---------------------------------------------------------------------------
namespace
{
    bool& useRecycleBin()
    {
        static bool use = true;
        return use;
    }

    /** The folder of an existing bank that is a real folder under the presets folder (not the home of loose presets). */
    juce::File realBankFolder (const juce::String& bank)
    {
        if (! isSafeComponent (bank))
            return {};

        const auto folder = PresetLibrary::getFolder().getChildFile (bank.trim());
        return folder.isDirectory() ? folder : juce::File();
    }
}

void PresetLibrary::setUseRecycleBin (bool use)
{
    useRecycleBin() = use;
}

bool PresetLibrary::createBank (const juce::String& name)
{
    const auto clean = sanitiseName (name);

    if (clean.isEmpty() || clean.equalsIgnoreCase (defaultBank()))
        return false;

    const auto folder = getFolder().getChildFile (clean);
    return ! folder.exists() && folder.createDirectory().wasOk();
}

bool PresetLibrary::renameBank (const juce::String& oldName, const juce::String& newName)
{
    const auto from = realBankFolder (oldName);
    const auto clean = sanitiseName (newName);

    if (from == juce::File() || clean.isEmpty() || clean.equalsIgnoreCase (defaultBank()))
        return false;

    const auto to = getFolder().getChildFile (clean);
    const bool sameNameDifferentCase = from.getFileName().equalsIgnoreCase (clean);

    if (to.exists() && ! sameNameDifferentCase)
        return false;

    const auto oldFolderName = from.getFileName();
    if (! from.moveFileTo (to))
        return false;

    // the bank keeps its place in the list of banks
    auto order = readBankListOrder();
    if (const int position = order.indexOf (oldFolderName, true); position >= 0)
    {
        order.set (position, clean);
        writeBankListOrder (order);
    }

    return true;
}

bool PresetLibrary::deleteBank (const juce::String& name)
{
    const auto folder = realBankFolder (name);

    if (folder == juce::File() || folder.getParentDirectory() != getFolder())
        return false;

    const auto folderName = folder.getFileName();

    if (! (useRecycleBin() ? folder.moveToTrash() : folder.deleteRecursively()))
        return false;

    auto order = readBankListOrder();
    if (order.contains (folderName, true))   // so a new bank of the same name does not inherit the place
    {
        order.removeString (folderName, true);
        writeBankListOrder (order);
    }

    return true;
}

bool PresetLibrary::movePresetInOrder (const PresetRef& ref, int delta)
{
    const auto bank = scanBank (ref.bank.isEmpty() ? defaultBank() : ref.bank);
    if (! bank.has_value())
        return false;

    juce::StringArray names;
    for (const auto& preset : bank->presets)
        names.add (preset.ref.name);

    const int from = names.indexOf (ref.name.trim(), true);
    if (from < 0)
        return false;

    const int to = juce::jlimit (0, names.size() - 1, from + delta);
    if (to == from)
        return false;

    const auto name = names[from];
    names.remove (from);
    names.insert (to, name);

    auto file = readBankFile (bank->folder);
    if (! file.exists)
        file.createdAt = nowText();

    file.order = names;
    return writeBankFile (bank->folder, file);
}

bool PresetLibrary::moveBankInOrder (const juce::String& bank, int delta)
{
    auto names = listBanks();
    names.removeString (defaultBank(), true);   // it stays last

    const int from = names.indexOf (bank.trim(), true);
    if (from < 0)
        return false;

    const int to = juce::jlimit (0, names.size() - 1, from + delta);
    if (to == from)
        return false;

    const auto name = names[from];
    names.remove (from);
    names.insert (to, name);
    return writeBankListOrder (names);
}

bool PresetLibrary::updateBankInfo (const juce::String& bank, const juce::String& author, const juce::String& description)
{
    const auto folder = folderFor (bank);
    if (folder == juce::File() || ! folder.isDirectory())
        return false;

    auto file = readBankFile (folder);
    if (! file.exists)
        file.createdAt = nowText();

    file.author = author.replaceCharacters ("\r\n\t", "   ").trim().substring (0, 64);
    file.description = description.trim().substring (0, 500);
    return writeBankFile (folder, file);
}

std::optional<PresetRef> PresetLibrary::movePreset (const PresetRef& ref, const juce::String& targetBank)
{
    const auto from = findFile (ref);
    const auto folder = folderFor (targetBank);

    if (from == juce::File() || ! from.existsAsFile() || folder == juce::File() || ! folder.isDirectory())
        return std::nullopt;

    if (from.getParentDirectory() == folder)
        return std::nullopt;

    const auto to = folder.getChildFile (from.getFileName());
    if (to.exists() || ! from.moveFileTo (to))
        return std::nullopt;

    // the play order: the preset leaves its old place, and goes last where the new bank keeps an order
    const auto name = from.getFileNameWithoutExtension();

    auto source = readBankFile (from.getParentDirectory());
    if (const int position = source.order.indexOf (name, true); position >= 0)
    {
        source.order.remove (position);
        writeBankFile (from.getParentDirectory(), source);
    }

    auto target = readBankFile (folder);
    if (target.exists)
    {
        target.order.add (name);
        writeBankFile (folder, target);
    }

    return PresetRef { bankNameOf (folder), name };
}


int steppedProgramIndex (int current, int delta, int count) noexcept
{
    if (count <= 0)
        return 0;

    return ((current + delta) % count + count) % count;
}
} // namespace ug

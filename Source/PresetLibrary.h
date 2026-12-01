// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <optional>

#include <juce_core/juce_core.h>

#include "PresetTypes.h"

namespace ug
{
/**
 * The preset library: banks (folders) of presets in the user's application-data folder,
 * `%APPDATA%\UltraGate\Presets` on Windows.
 *
 *   Presets\<Bank>\<Preset>.ugpreset   one preset, JSON (format "ultragate-preset"), values keyed by parameter id
 *   Presets\<Bank>\bank.json           optional: bank notes and the play order of its presets
 *   Presets\banks.json                 optional: the order of the banks in the list
 *   Presets\<Preset>.ugpreset          presets outside any folder belong to the bank "Uncategorized"
 *
 * The folder is the bank and the file name is the preset name, so moving or renaming files in Explorer just works.
 * Older presets written as XML (`<UltraGatePreset>`) are still read and become JSON when they are saved again.
 * A bank can also travel as one `.ugbank` file (format "ultragate-bank"): see Bundle.
 *
 * Message thread only. Files are written through a temporary file, so a crash cannot leave half a preset behind.
 */
class PresetLibrary
{
public:
    static constexpr int kMaxNameLength = 48;
    static constexpr int kFormatVersion = 1;       // bank.json and banks.json
    /** The version of presets and bundles. 2 keeps the steps and ties of the four patterns as the pattern parameters (see
        ParameterSpec.h); a preset or bundle of version 1 is in the original format and is converted when it is read. */
    static constexpr int kPresetVersion = 2;
    /** The marker of the new preset format (`formatVersion` in a preset or bank file; 0.31 and 0.32 only wrote `version`, which is still
        written). A file without a marker is read by its `version`: 1 is the original format, converted when it is read. */
    static constexpr int kPresetFormatVersion = 2;
    /** How many programs the host's program list has (and MIDI program change can reach). Presets after the first
        kMaxHostPrograms of a bank still load from the browser and the < > buttons, but not from the host. */
    static constexpr int kMaxHostPrograms = 128;

    /** Bank for presets that do not live in a folder. */
    static const juce::String& defaultBank();

    static juce::File getFolder();

    /** The presets folder, created first if it does not exist yet (what OPEN PRESETS FOLDER opens). Returns File() if it cannot be made. */
    static juce::File ensureFolder();
    /** Uses the given folder instead of the user's one (for tests). */
    static void setFolderOverride (const juce::File& folder);

    /** Makes a name safe to use as a file or folder name: removes characters Windows does not allow, trims, limits the
        length. Returns an empty string if nothing usable is left (or the name is reserved, such as "CON"). */
    static juce::String sanitiseName (const juce::String& name);

    // --- reading ---------------------------------------------------------------------------------------------
    /** Names of the banks in the order the user chose (see moveBankInOrder), the others after them sorted by name, and
        "Uncategorized" last. Only looks at the folder names and banks.json. */
    static juce::StringArray listBanks();
    /** One bank with all its presets (values included), in play order: the order listed in bank.json first, then the
        rest sorted by name with numbers in natural order (Drums2 before Drums10). Unreadable files are skipped. Files
        that have not changed since an earlier scan are not read again (see filesRead), so scanning a large library
        again costs a directory listing. */
    static std::optional<BankInfo> scanBank (const juce::String& bank);
    static std::vector<BankInfo> scan();
    /** How many preset files scans have read and parsed so far (cached ones do not count). For tests and measuring. */
    static int filesRead();
    /** Forgets what scans have cached, so that every file is read again. */
    static void clearScanCache();

    static bool exists (const PresetRef& ref);
    /** The preset's place in its bank's play order, counting from 1; 0 if it is not there. */
    static int positionInBank (const PresetRef& ref);
    /** "Number 130: past the 128 host programs." for a preset that the host's program list cannot reach, else empty. */
    static juce::String hostLimitNote (const PresetRef& ref);
    /** Reads a preset. Missing values keep their default; values are limited to 0..1. */
    static bool load (const PresetRef& ref, PresetInfo& result);
    /** Reads one preset file. `meta` and `values` may be null. `original` (may be null) is set to whether the file is in the original
        format (version 1 JSON, or the XML of 0.10 to 0.12): its patterns were converted when it was read. `macroLayer` (may be null) gets the
        macro names and assignments (empty when the file has none). */
    static bool readFile (const juce::File& file, PresetValues* values, PresetMeta* meta, bool* original = nullptr, int* formatVersion = nullptr,
                          MacroLayer* macroLayer = nullptr);
    /** Finds a preset by its id wherever it is (used when its name or bank changed). */
    static std::optional<PresetRef> findById (const juce::String& id);

    // --- changing --------------------------------------------------------------------------------------------
    /** Saves a preset (creating its bank folder if needed). Saving over an existing preset keeps its id and creation
        time and updates the values and the modified time; its author, category, tags and description are kept too
        unless `info` is given, which replaces them. `macroLayer` is what the preset keeps of the macros (none when null). */
    static bool save (const PresetRef& ref, const PresetValues& values, const PresetMeta* info = nullptr, const MacroLayer* macroLayer = nullptr);
    /** Replaces the author, category, tags and description of a preset and keeps its values. */
    static bool updateInfo (const PresetRef& ref, const PresetMeta& info);

    /** Updates a preset to the new format without touching the original: its converted settings are saved as a new preset in the same
        bank, named after it with " (new format)" (numbered if that is taken), with a new id and the same author, category, tags and
        notes. Returns the new preset, or nothing if the preset is missing or could not be written. Works for a preset that is already in
        the new format too (it is simply copied). */
    static std::optional<PresetRef> saveAsNewFormat (const PresetRef& ref);
    /** The same for a whole bank: a new bank named "<bank> (new format)" (numbered if taken) with a converted copy of every preset,
        in the same order and with the same notes. The original bank is not changed. Returns the new bank's name, or an empty
        string if the bank is missing or empty. */
    static juce::String saveBankAsNewFormat (const juce::String& bank);
    static bool remove (const PresetRef& ref);
    /** Renames a preset inside its bank. Fails if the new name is empty or already taken by another preset. */
    static bool rename (const PresetRef& ref, const juce::String& newName);

    // --- banks -----------------------------------------------------------------------------------------------
    /** Makes an empty bank (a folder). Fails for an empty or unusable name, a name that is taken (without regard to
        case) and for "Uncategorized", which always exists as the home of loose presets. */
    static bool createBank (const juce::String& name);
    /** Renames a bank's folder; its presets, notes and order go with it. Fails if the new name is unusable or taken by
        another bank, or for "Uncategorized" while it is only the home of loose presets. Changing only the case works. */
    static bool renameBank (const juce::String& oldName, const juce::String& newName);
    /** Deletes a bank and its presets: the folder goes to the Recycle Bin (see setUseRecycleBin). Fails for the home of
        loose presets, which is the presets folder itself. */
    static bool deleteBank (const juce::String& name);
    /** Moves a preset into another existing bank, keeping its file name and id, and its place in the banks' play order
        (it goes last in the new bank when that has an order list). Returns the new reference, or nothing if the preset or
        the bank is missing, they are the same bank, or the bank already has a preset of that name. */
    static std::optional<PresetRef> movePreset (const PresetRef& ref, const juce::String& targetBank);
    /** Deleting a bank sends it to the Recycle Bin (default). Tests turn this off so they do not fill the user's bin. */
    static void setUseRecycleBin (bool use);

    // --- order and notes -------------------------------------------------------------------------------------
    /** Moves a preset `delta` places up (negative) or down in its bank's play order, stopping at either end. The whole
        order is written to the bank's bank.json, so the presets keep these places from now on. The play order decides
        the preset's program number for the host. Returns false if the preset is missing or did not move. */
    static bool movePresetInOrder (const PresetRef& ref, int delta);
    /** Moves a bank `delta` places up (negative) or down in the list of banks. The order is kept in `banks.json` in the
        presets folder; banks that are not in it (new folders, made by hand) follow the others, sorted by name.
        "Uncategorized" always stays last and cannot be moved. Returns false if the bank is missing or did not move. */
    static bool moveBankInOrder (const juce::String& bank, int delta);
    /** Replaces a bank's author and description (limited in length) and keeps the rest of its bank.json. Works for
        "Uncategorized" too. Returns false if the bank does not exist or the file could not be written. */
    static bool updateBankInfo (const juce::String& bank, const juce::String& author, const juce::String& description);

    // --- descriptive information -----------------------------------------------------------------------------
    /** The categories offered when saving a preset. A preset may carry any other category (made by hand or by a bundle). */
    static const juce::StringArray& categories();
    /** "a, b ,,c" -> { "a", "b", "c" }: trimmed, without empty or repeated entries, limited in number and length. */
    static juce::StringArray parseTags (const juce::String& text);
    /** Limits the length of every field, as done on saving. */
    static PresetMeta cleanInfo (PresetMeta info);

    // --- bundles (.ugbank) and built-in banks ---------------------------------------------------------------
    struct Bundle
    {
        juce::String name, author, description, createdAt;
        int revision = 0;                   // raised when a built-in bank gains presets
        std::vector<PresetInfo> presets;    // in play order; `file` is empty
    };

    static bool parseBundle (const juce::String& json, Bundle& result);
    /** Writes the bundle's presets into the bank folder `bankName` (the bundle's own name if empty) and records the
        play order. Presets that already exist are kept unless `overwrite` is set. Returns how many were written. `orderSaved`
        (may be null) is set to whether the bank's bank.json (its notes and the play order) could be written. */
    static int installBundle (const Bundle& bundle, const juce::String& bankName = {}, bool overwrite = false, bool* orderSaved = nullptr);

    /** Installs the banks built into the plugin (BinaryData `.ugbank` files) the first time, and again when a bank has a
        newer revision, adding the presets that are missing without touching the ones that exist. Returns how many
        presets were written. */
    static int installEmbeddedBanks();
    /** Installs the built-in banks again whatever the recorded revision: the presets that are missing come back, and with
        `overwrite` the ones that exist (including ones you changed) are reset to the original. Returns how many were written. */
    static int restoreEmbeddedBanks (bool overwrite);

    /** Gives an id to every preset that has none (made by hand, or an XML preset of 0.10 to 0.12) and a new one to every
        preset whose id another preset already has (a copied file); the first of them, in bank and play order, keeps it.
        The files concerned are rewritten as JSON with everything else unchanged. Returns how many presets changed. */
    static int repairIds();

    // --- sharing: import and export --------------------------------------------------------------------------
    struct ImportResult
    {
        bool ok = false;
        int presets = 0;          // how many presets were added
        juce::String bank;        // the bank they went into
        juce::String error;       // what went wrong, for the user
        juce::String note;        // something that went wrong without stopping the import (it is ok), for the user
    };

    /** Reads a `.ugbank` or a `.ugpreset` (JSON, or the XML of older versions) from anywhere.
        A bank becomes a new bank folder (a numbered name such as "Drums (2)" if that one exists) and every preset in it
        gets a new id. A single preset goes into `targetBank` ("Uncategorized" if empty, created if missing), named after
        the file (numbered if that name is taken) and also gets a new id. Nothing that exists is overwritten. */
    static ImportResult importFile (const juce::File& file, const juce::String& targetBank);
    /** Writes one preset as a `.ugpreset` file (JSON), wherever `file` is. */
    static bool exportPreset (const PresetRef& ref, const juce::File& file);
    /** Writes a whole bank as one `.ugbank` file: its notes and its presets in play order. */
    static bool exportBank (const juce::String& bank, const juce::File& file);

private:
    static int installEmbedded (bool respectSeededRevision, bool overwrite);
};

/** Program index after moving by `delta` (negative = previous) from `current`, wrapping around a bank of `count`. */
int steppedProgramIndex (int current, int delta, int count) noexcept;
} // namespace ug

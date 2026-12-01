// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
// What the files of the preset library share: the names and formats of the files, the readers and writers, the folders and the scan cache.
// Internal to PresetLibrary*.cpp; the public interface is PresetLibrary.h.
#pragma once

#include <vector>

#include <juce_core/juce_core.h>

#include "PresetLibrary.h"

namespace ug::presetlib
{
constexpr const char* kExtension = ".ugpreset";
constexpr const char* kBankFileName = "bank.json";
constexpr const char* kPresetFormat = "ultragate-preset";
constexpr const char* kBundleFormat = "ultragate-bank";
constexpr const char* kBankFileFormat = "ultragate-bank-info";
constexpr const char* kBankListFileName = "banks.json";
constexpr const char* kBankListFormat = "ultragate-bank-list";
constexpr const char* kLegacyRootTag = "UltraGatePreset";
constexpr juce::int64 kMaxFileSize = 2 * 1024 * 1024;   // a preset is a few kilobytes; anything bigger is not one

// ---- the files: what is in a preset, bank.json and banks.json (PresetFormat.cpp) -------------------------------------------------
int formatVersionOf (const juce::var& root);
juce::String nowText();

/** Reads the id, the metadata and the parameter values of a preset (a single file, or one entry of a bundle). A preset in the original format (`original`) has its patterns
    converted to the pattern parameters. */
bool readPresetObject (const juce::var& object, PresetMeta* meta, PresetValues* values, bool original, MacroLayer* macroLayer = nullptr);
bool readLegacyXml (const juce::XmlElement& xml, PresetValues* values);
juce::var makePresetVar (const juce::String& name, const PresetMeta& meta, const PresetValues& values, bool withFormat, const MacroLayer* macroLayer = nullptr);
juce::String toJsonText (const juce::var& value);
/** Writes JSON through a temporary file, so an interrupted write leaves the old file intact; `makeFolder` first makes the folder it goes into. */
bool writeJsonFile (const juce::File& file, const juce::var& value, bool makeFolder);
bool writePresetFile (const juce::File& file, const juce::String& name, const PresetMeta& meta, const PresetValues& values, const MacroLayer* macroLayer = nullptr);

struct BankFile
{
    bool exists = false;
    juce::String author, description, createdAt;
    int revision = 0;
    juce::StringArray order;
};

BankFile readBankFile (const juce::File& folder);
bool writeBankFile (const juce::File& folder, const BankFile& bank);
juce::StringArray readBankListOrder();
bool writeBankListOrder (const juce::StringArray& order);

/** Where readFile puts what it finds; every part is optional. */
struct ReadTargets
{
    PresetValues* values = nullptr;
    PresetMeta* meta = nullptr;
    bool* original = nullptr;
    int* formatVersion = nullptr;
    MacroLayer* macroLayer = nullptr;
};

bool readJsonPresetText (const juce::String& text, const ReadTargets& out);
/** The XML presets of 0.10 to 0.12: always the original format, and they have no metadata. */
bool readLegacyXmlPresetText (const juce::String& text, const ReadTargets& out);

/** The name, notes and revision of a bundle, from its envelope; false when it is not a bundle this version can read. */
bool readBundleEnvelope (const juce::var& root, int& version, PresetLibrary::Bundle& bundle);
/** The presets of a bundle, in order; an entry that cannot be read, or has no usable name, is left out. */
void readBundlePresets (const juce::Array<juce::var>& list, int version, PresetLibrary::Bundle& bundle);

// ---- the folders (PresetLibrary.cpp) ----------------------------------------------------------------------------------------------
bool isVisiblePresetFile (const juce::File& file);
bool isSafeComponent (const juce::String& name);
juce::File folderFor (const juce::String& bank);
juce::String bankNameOf (const juce::File& folder);
juce::File findFile (const PresetRef& ref);

// ---- the scan cache (PresetScanCache.cpp) -----------------------------------------------------------------------------------------
/** Adds the presets of one folder to `out`, reading only the files that are new or changed since the last scan. */
void scanFolder (const juce::File& directory, const juce::String& bankName, std::vector<PresetInfo>& out);
/** How many preset files scans have read and parsed so far (cached ones do not count). */
int filesParsed();
/** Forgets what scans have cached, so that every file is read again. */
void clearScanCache();
} // namespace ug::presetlib

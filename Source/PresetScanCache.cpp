// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PresetLibraryInternal.h"

#include <atomic>
#include <map>
#include <set>

namespace ug::presetlib
{
namespace
{
/** What a scan read from one preset file, kept for as long as the file is unchanged. The file's size and modification
    time say whether it changed (so edits made in Explorer are noticed), and a file modified in the last couple of
    seconds is always read again: two writes within the clock's resolution could otherwise look the same. */
struct CachedRead
{
    juce::int64 size = 0, modified = 0, readAt = 0;
    bool ok = false;   // a preset (false: damaged, or not a preset)
    bool legacy = false;   // in the original format
    int formatVersion = PresetLibrary::kPresetFormatVersion;   // the file's format (1: the legacy format)
    PresetMeta meta;
    PresetValues values {};
    MacroLayer macroLayer;
};

struct ScanCache
{
    juce::CriticalSection lock;
    std::map<juce::String, std::map<juce::String, CachedRead>> folders;   // folder path -> file name -> what was read
    std::atomic<int> parsed { 0 };
};

ScanCache& scanCache()
{
    static ScanCache cache;
    return cache;
}

constexpr juce::int64 kRacyMillis = 2000;

}

/** Adds the presets of one folder to `out`, reading only the files that are new or changed since the last scan. */
void scanFolder (const juce::File& directory, const juce::String& bankName, std::vector<PresetInfo>& out)
{
    auto& cache = scanCache();
    const juce::ScopedLock lock (cache.lock);

    auto& known = cache.folders[directory.getFullPathName()];
    std::set<juce::String> seen;
    const auto now = juce::Time::currentTimeMillis();

    for (const auto& entry : juce::RangedDirectoryIterator (directory, false, juce::String ("*") + kExtension, juce::File::findFiles))
    {
        const auto file = entry.getFile();
        if (! isVisiblePresetFile (file))
            continue;

        const auto key = file.getFileName();
        const auto size = static_cast<juce::int64> (entry.getFileSize());
        const auto modified = entry.getModificationTime().toMilliseconds();
        seen.insert (key);

        auto& item = known[key];
        const bool unchanged = item.readAt > 0 && item.size == size && item.modified == modified
                                && item.readAt - modified >= kRacyMillis;

        if (! unchanged)
        {
            item = {};
            item.size = size;
            item.modified = modified;
            item.readAt = now;
            item.ok = PresetLibrary::readFile (file, &item.values, &item.meta, &item.legacy, &item.formatVersion, &item.macroLayer);
            ++cache.parsed;
        }

        if (! item.ok)
            continue;   // not a preset (or damaged): skip it

        PresetInfo preset;
        preset.ref = { bankName, file.getFileNameWithoutExtension() };
        preset.file = file;
        preset.meta = item.meta;
        preset.values = item.values;
        preset.macroLayer = item.macroLayer;
        preset.legacy = item.legacy;
        preset.formatVersion = item.formatVersion;
        out.push_back (std::move (preset));
    }

    for (auto it = known.begin(); it != known.end();)   // forget files that are gone
        it = seen.count (it->first) > 0 ? std::next (it) : known.erase (it);
}

int filesParsed()
{
    return scanCache().parsed.load();
}

void clearScanCache()
{
    const juce::ScopedLock lock (scanCache().lock);
    scanCache().folders.clear();
}
} // namespace ug::presetlib

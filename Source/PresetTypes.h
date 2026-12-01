// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <vector>

#include <juce_core/juce_core.h>

#include "Macros.h"
#include "ParameterSpec.h"

namespace ug
{
using PresetValues = std::array<float, kNumParams>;

/** A preset is identified by its bank (the folder it lives in) and its name (the file name without extension).
    Comparison ignores case, like the file system does. `id` is the preset's id when it is known (a loaded preset has
    one); it is not part of the comparison, and lets an undo step find its preset again after it was renamed or moved. */
struct PresetRef
{
    juce::String bank, name, id;

    bool isValid() const noexcept                       { return name.isNotEmpty(); }
    bool operator== (const PresetRef& other) const      { return bank.equalsIgnoreCase (other.bank) && name.equalsIgnoreCase (other.name); }
    bool operator!= (const PresetRef& other) const      { return ! (*this == other); }
};

/** Descriptive information stored with a preset. Everything is optional except that a saved preset always has an id. */
struct PresetMeta
{
    juce::String id, author, category, description, createdAt, modifiedAt;
    juce::StringArray tags;
};

struct PresetInfo
{
    PresetRef ref;
    juce::File file;          // empty for a preset that only exists inside a bundle
    PresetMeta meta;
    PresetValues values {};
    MacroLayer macroLayer;    // the names and assignments of the macros (empty for a preset that has none; see Macros.h)
    bool legacy = false;      // the file is in the original format (version 1): `values` were converted when it was read
    int formatVersion = 2;    // the format the file is in: 1 for the legacy format, 2 for the new one (kPresetFormatVersion); kept in the scan cache
};

/** A bank: a folder of presets, listed in play order. */
struct BankInfo
{
    juce::String name;
    juce::File folder;
    juce::String author, description;
    std::vector<PresetInfo> presets;
};
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <juce_core/juce_core.h>

namespace ug::tools
{
/** Makes the generated banks (UltraGate Essentials, UltraGate Explorations and UltraGate Motion) with the Randomizer and writes them below `outputFolder`:
    one folder of presets for each bank (with its bank.json) and one `.ugbank` file for each bank next to the folders.

    The Motion bank is Essentials-style sounds with a motion layer: the default macros, four random morph snapshots and the animator on a path. With `motionOnly` only that
    bank is made (and written), so the other two are left exactly as they are; its names avoid those of the banks already in `outputFolder`.

    Every candidate is rendered through the plug-in's own signal path and is dropped when it is silent, clips, or does not gate (a Motion preset must also be audible and not
    clip with the puck at each of the four corners). The seeds are fixed, so the same build makes the same banks (only ids and times differ). Nothing outside `outputFolder`
    and the temporary folder is touched. Returns 0 when the banks were made and read back. Run as: UltraGateSmokeTest --make-banks <folder> [--motion-only] */
int makeBanks (const juce::File& outputFolder, bool motionOnly = false);
} // namespace ug::tools

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"
#include "PresetTypes.h"

namespace ug
{
/** The file dialogs of the preset library and the debug report: import, export, SAVE DEBUG REPORT, and restoring the built-in presets. It tells the editor what
    happened through two callbacks. Message thread only; a dialog that is still open when this is destroyed does nothing. */
class LibraryFiles
{
public:
    /** What a file operation did, for the browser (when it is open) or the footer: the text, whether it is an error, and the bank to select. */
    using Report = std::function<void (const juce::String& text, bool isError, const juce::String& selectBank)>;
    /** A short message for the footer. */
    using Status = std::function<void (const juce::String& text)>;

    LibraryFiles (UltraGateAudioProcessor& processor, Report reportChange, Status showStatus);

    /** Asks which `.ugbank` and `.ugpreset` files to import into `targetBank` (a new bank for a bank file). */
    void importPresets (const juce::String& targetBank);
    void exportBank (const juce::String& bank);
    void exportPreset (const PresetRef& ref);
    /** SETTINGS > HELP > SAVE DEBUG REPORT: asks where to save, then writes `<name>.json` and `<name>.html` (see DebugReport.h). */
    void saveDebugReport();
    /** Puts the built-in banks back; with `overwrite` the presets that exist are reset to the original too. */
    void restoreBuiltIn (bool overwrite);

private:
    juce::File chooserStart() const;
    void importFiles (const juce::Array<juce::File>& files, const juce::String& targetBank);
    void writeDebugReport (const juce::File& chosen);

    UltraGateAudioProcessor& proc;
    Report onReport;
    Status onStatus;
    std::shared_ptr<juce::FileChooser> fileChooser;   // alive while a file dialog is open

    JUCE_DECLARE_WEAK_REFERENCEABLE (LibraryFiles)
};
} // namespace ug

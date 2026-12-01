// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "LibraryFiles.h"

#include "DebugReport.h"
#include "PresetLibrary.h"
#include "Settings.h"

namespace ug
{
LibraryFiles::LibraryFiles (UltraGateAudioProcessor& processor, Report reportChange, Status showStatus)
    : proc (processor), onReport (std::move (reportChange)), onStatus (std::move (showStatus))
{
}

juce::File LibraryFiles::chooserStart() const
{
    const juce::File last (Settings::lastFolder());
    return last.isDirectory() ? last : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
}

void LibraryFiles::importPresets (const juce::String& targetBank)
{
    fileChooser = std::make_shared<juce::FileChooser> ("Import presets or a bank", chooserStart(), "*.ugbank;*.ugpreset");
    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::canSelectMultipleItems,
                              [safe = juce::WeakReference<LibraryFiles> (this), targetBank] (const juce::FileChooser& chooser)
                              {
                                  if (safe != nullptr)
                                      safe->importFiles (chooser.getResults(), targetBank);
                              });
}

void LibraryFiles::importFiles (const juce::Array<juce::File>& files, const juce::String& targetBank)
{
    if (files.isEmpty())
        return;   // the dialog was cancelled

    Settings::setLastFolder (files[0].getParentDirectory().getFullPathName());

    int added = 0, failed = 0;
    juce::String bank, problem, note;

    for (const auto& file : files)
    {
        const auto result = PresetLibrary::importFile (file, targetBank);

        if (result.ok)
        {
            added += result.presets;
            bank = result.bank;
            if (result.note.isNotEmpty())
                note = result.note;
        }
        else
        {
            ++failed;
            problem = file.getFileName() + ": " + result.error;
        }
    }

    proc.refreshLibrary();

    juce::String text;
    if (added > 0)
        text = "Imported " + juce::String (added) + (added == 1 ? " preset" : " presets") + " into " + bank
               + (failed > 0 ? ". " + juce::String (failed) + " file(s) could not be read." : juce::String ("."))
               + (note.isNotEmpty() ? " " + note : juce::String());
    else
        text = problem;

    onReport (text, added == 0, bank);
}

void LibraryFiles::exportBank (const juce::String& bank)
{
    if (bank.isEmpty())
        return;

    fileChooser = std::make_shared<juce::FileChooser> ("Export bank", chooserStart().getChildFile (bank + ".ugbank"), "*.ugbank");
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::WeakReference<LibraryFiles> (this), bank] (const juce::FileChooser& chooser)
                              {
                                  if (safe == nullptr || chooser.getResult() == juce::File())
                                      return;

                                  auto file = chooser.getResult();
                                  if (file.getFileExtension().isEmpty())
                                      file = file.withFileExtension ("ugbank");

                                  Settings::setLastFolder (file.getParentDirectory().getFullPathName());
                                  const bool ok = PresetLibrary::exportBank (bank, file);
                                  safe->onReport (ok ? "Exported " + bank + " to " + file.getFileName() + "."
                                                   : "Could not write " + file.getFileName() + ".", ! ok, {});
                              });
}

void LibraryFiles::saveDebugReport()
{
    fileChooser = std::make_shared<juce::FileChooser> ("Save the debug report (a .json and a .html file are made)", chooserStart().getChildFile (report::suggestedName() + ".html"), "*.html;*.json");
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::WeakReference<LibraryFiles> (this)] (const juce::FileChooser& chooser)
                              {
                                  if (safe == nullptr || chooser.getResult() == juce::File())
                                      return;

                                  Settings::setLastFolder (chooser.getResult().getParentDirectory().getFullPathName());
                                  safe->writeDebugReport (chooser.getResult());
                              });
}

void LibraryFiles::writeDebugReport (const juce::File& chosen)
{
    const auto result = report::write (proc, chosen);
    onStatus (result.ok ? "Saved the debug report: " + result.htmlFile.getFileName() + " and " + result.jsonFile.getFileName()
                      : "The debug report could not be saved. " + result.error);
}

void LibraryFiles::exportPreset (const PresetRef& ref)
{
    if (! ref.isValid())
        return;

    fileChooser = std::make_shared<juce::FileChooser> ("Export preset", chooserStart().getChildFile (ref.name + ".ugpreset"), "*.ugpreset");
    fileChooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                  | juce::FileBrowserComponent::warnAboutOverwriting,
                              [safe = juce::WeakReference<LibraryFiles> (this), ref] (const juce::FileChooser& chooser)
                              {
                                  if (safe == nullptr || chooser.getResult() == juce::File())
                                      return;

                                  auto file = chooser.getResult();
                                  if (file.getFileExtension().isEmpty())
                                      file = file.withFileExtension ("ugpreset");

                                  Settings::setLastFolder (file.getParentDirectory().getFullPathName());
                                  const bool ok = PresetLibrary::exportPreset (ref, file);
                                  safe->onReport (ok ? "Exported " + ref.name + " to " + file.getFileName() + "."
                                                   : "Could not write " + file.getFileName() + ".", ! ok, {});
                              });
}

void LibraryFiles::restoreBuiltIn (bool overwrite)
{
    const int written = PresetLibrary::restoreEmbeddedBanks (overwrite);
    proc.refreshLibrary();

    onReport (written == 0 ? "All built-in presets are already there."
                         : (overwrite ? "Reset " : "Restored ") + juce::String (written)
                               + (written == 1 ? " built-in preset." : " built-in presets."), false, {});
}
} // namespace ug

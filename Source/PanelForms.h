// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "PresetTypes.h"
#include "SavePresetPage.h"
#include "SidePanel.h"

class UltraGateAudioProcessor;

namespace ug
{
/** The titles of the side panel's pages. The side panel knows its page by title, and the editor opens, toggles and tests for them by it. */
namespace panels
{
inline const juce::String presets { "PRESETS" }, settings { "SETTINGS" }, saveAs { "SAVE AS" }, presetInfo { "PRESET INFO" };
inline const juce::String newBank { "NEW BANK" }, renameBank { "RENAME BANK" }, bankNotes { "BANK NOTES" };
inline const juce::String randomizer { "RANDOMIZE / MUTATE" }, generateBank { "GENERATE BANK" }, morph { "MORPH" };
} // namespace panels

/** The forms that go in the side panel in place of the preset browser or the RANDOMIZER panel: SAVE AS, PRESET INFO, NEW BANK, RENAME BANK, BANK NOTES and GENERATE BANK.
    SAVE (toolbar and Ctrl+S) starts here too, because it can end in SAVE AS. A form is opened by a button of the page it replaces, so the `...Later` functions wait until that
    button's click is finished. Message thread only; a call that is still waiting when this is destroyed does nothing. */
class PanelForms
{
public:
    struct Host
    {
        /** A short message for the footer. */
        std::function<void (const juce::String& text)> flash;
        /** Opens the panel with this title (closes it if it is the one open). */
        std::function<void (const juce::String& title)> showPanel;
    };

    PanelForms (UltraGateAudioProcessor& processor, SlidePanel& sidePanel, Host host);

    /** SAVE: updates the loaded preset, or opens SAVE AS when there is none to update. */
    void save();

    /** Opens SAVE AS or PRESET INFO from the browser. */
    void showFormLater (SavePresetPage::Mode mode, const PresetRef& target);
    /** Opens NEW BANK (no name) or RENAME BANK (the bank to rename). */
    void showBankPromptLater (const juce::String& bank);
    void showBankInfoLater (const juce::String& bank);
    void showGenerateBankLater();

    /** The bank the browser should show first (one that was just made, renamed or generated); empty after it was taken. */
    juce::String takePendingBank();

private:
    bool isFormOpen() const;
    void showForm (SavePresetPage::Mode mode, const PresetRef& target, bool fromBrowser);
    void showBankPrompt (const juce::String& bank);
    void showBankInfo (const juce::String& bank);
    void showGenerateBank();
    void showPanelLater (const juce::String& title);
    /** Closes a form: back to the browser, or the panel away. Deferred, because it is called from one of the form's own buttons. */
    void leaveForm (bool backToBrowser);

    UltraGateAudioProcessor& proc;
    SlidePanel& sidePanel;
    Host host;
    juce::String pendingBank;

    JUCE_DECLARE_WEAK_REFERENCEABLE (PanelForms)
};
} // namespace ug

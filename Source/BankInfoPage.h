// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"

namespace ug
{
/** A form in the side panel for a bank's notes: its author and a description. It is shown with BANK NOTES in the
    BANKS menu of the browser. SAVE runs `save` with the cleaned text; it returns false when the notes could not be
    written. The notes are kept in the bank's bank.json and travel with the bank in a `.ugbank` file. */
class BankInfoPage : public juce::Component
{
public:
    struct Actions
    {
        std::function<bool (const juce::String& author, const juce::String& description)> save;
        std::function<void()> done;     // after a successful save
        std::function<void()> cancel;
    };

    BankInfoPage (const juce::String& bank, int presetCount, const juce::String& author, const juce::String& description,
                  Actions actions);

    void resized() override;

    void setAuthor (const juce::String& text)        { authorField.setText (text, true); }
    void setDescription (const juce::String& text)   { descriptionField.setText (text, true); }
    /** What the SAVE button does. Returns true if the notes were written. */
    bool saveClicked();
    juce::String getMessage() const                  { return message.getText(); }

private:
    Actions actions;
    juce::Label bankLabel, authorLabel, descriptionLabel, message;
    juce::TextEditor authorField, descriptionField;
    StateButton saveButton, cancelButton;
};
} // namespace ug

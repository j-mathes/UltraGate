// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"

namespace ug
{
/** A one-field form in the side panel for naming a bank: NEW BANK or RENAME BANK. OK runs `apply` with the cleaned
    name; it returns an empty string for success, or the message to show. The page stays open until it succeeds. */
class BankNamePage : public juce::Component
{
public:
    struct Actions
    {
        std::function<juce::String (const juce::String& name)> apply;
        std::function<void (const juce::String& name)> done;   // after a successful apply
        std::function<void()> cancel;
    };

    /** `startName` is the current name when renaming (empty for a new bank). */
    BankNamePage (const juce::String& startName, bool renaming, Actions actions);

    void resized() override;

    void setName (const juce::String& name) override { nameField.setText (name, true); }
    /** What the OK button does. Returns true if the name was accepted. */
    bool okClicked();
    juce::String getMessage() const { return message.getText(); }

private:
    Actions actions;
    juce::Label nameLabel, hint, message;
    juce::TextEditor nameField;
    StateButton okButton, cancelButton;
};
} // namespace ug

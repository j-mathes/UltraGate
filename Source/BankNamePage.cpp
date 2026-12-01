// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "BankNamePage.h"

#include "FormHelpers.h"
#include "PresetLibrary.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
BankNamePage::BankNamePage (const juce::String& startName, bool renaming, Actions a) : actions (std::move (a))
{
    setTitle (renaming ? "Rename bank" : "New bank");

    nameLabel.setText ("NAME", juce::dontSendNotification);
    nameLabel.setFont (UltraGateLookAndFeel::labelFont());
    nameLabel.setColour (juce::Label::textColourId, ug::theme::textSecondary);
    addAndMakeVisible (nameLabel);

    hint.setText (renaming ? "The bank's folder is renamed; its presets stay in it."
                           : "A bank is a folder of presets. Save presets into it from SAVE AS, or move them with MOVE.",
                  juce::dontSendNotification);
    hint.setFont (UltraGateLookAndFeel::noteFont());
    hint.setColour (juce::Label::textColourId, ug::theme::textDim);
    hint.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (hint);

    nameField.setFont (UltraGateLookAndFeel::bodyFont());
    nameField.setTitle (renaming ? "New bank name" : "Bank name");
    nameField.setInputRestrictions (PresetLibrary::kMaxNameLength);
    nameField.setText (startName, false);
    nameField.selectAll();
    nameField.onReturnKey = [this] { okClicked(); };
    nameField.onEscapeKey = [this] { if (actions.cancel) actions.cancel(); };
    addAndMakeVisible (nameField);

    form::setUpButton (*this, okButton, renaming ? "RENAME" : "CREATE", renaming ? "Rename the bank" : "Create the bank", [this] { okClicked(); });
    form::setUpButton (*this, cancelButton, "CANCEL", "Go back without changing anything", [this] { if (actions.cancel) actions.cancel(); });

    message.setFont (UltraGateLookAndFeel::noteFont());
    message.setColour (juce::Label::textColourId, ug::theme::danger);
    message.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (message);

    nameField.setExplicitFocusOrder (1);
    okButton.setExplicitFocusOrder (2);
    cancelButton.setExplicitFocusOrder (3);
    setFocusContainerType (FocusContainerType::focusContainer);
}

void BankNamePage::resized()
{
    auto area = getLocalBounds();

    auto row = area.removeFromTop (24);
    nameLabel.setBounds (row.removeFromLeft (60));
    nameField.setBounds (row);
    area.removeFromTop (8);

    message.setBounds (area.removeFromTop (18));
    area.removeFromTop (4);
    hint.setBounds (area.removeFromTop (48));

    auto bottom = area.removeFromBottom (26);
    const int buttonWidth = (bottom.getWidth() - 8) / 2;
    okButton.setBounds (bottom.removeFromLeft (buttonWidth));
    bottom.removeFromLeft (8);
    cancelButton.setBounds (bottom);
}

bool BankNamePage::okClicked()
{
    const auto name = PresetLibrary::sanitiseName (nameField.getText());

    if (name.isEmpty())
    {
        message.setText ("Type a name for the bank first.", juce::dontSendNotification);
        return false;
    }

    const auto problem = actions.apply ? actions.apply (name) : juce::String();

    if (problem.isNotEmpty())
    {
        message.setText (problem, juce::dontSendNotification);
        return false;
    }

    message.setText ({}, juce::dontSendNotification);

    if (actions.done)
        actions.done (name);

    return true;
}
} // namespace ug

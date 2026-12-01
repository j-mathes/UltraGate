// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "BankInfoPage.h"

#include "FormHelpers.h"
#include "PresetLibrary.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
BankInfoPage::BankInfoPage (const juce::String& bank, int presetCount, const juce::String& author,
                            const juce::String& description, Actions a)
    : actions (std::move (a))
{
    setTitle ("Bank notes");

    const auto setUpLabel = [this] (juce::Label& label, const juce::String& text, bool bold)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (UltraGateLookAndFeel::uiFont (11.0f, bold));
        label.setColour (juce::Label::textColourId, bold ? ug::theme::textSecondary : ug::theme::textDim);
        label.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);
    };

    setUpLabel (bankLabel, bank + ", " + juce::String (presetCount) + (presetCount == 1 ? " preset" : " presets"), false);
    bankLabel.setFont (UltraGateLookAndFeel::uiFont (12.0f, true));
    bankLabel.setColour (juce::Label::textColourId, ug::theme::accent);
    setUpLabel (authorLabel, "AUTHOR", true);
    setUpLabel (descriptionLabel, "NOTES", true);

    authorField.setFont (UltraGateLookAndFeel::bodyFont());
    authorField.setTitle ("Bank author");
    authorField.setInputRestrictions (64);
    authorField.setText (author, false);
    authorField.onReturnKey = [this] { saveClicked(); };
    authorField.onEscapeKey = [this] { if (actions.cancel) actions.cancel(); };
    addAndMakeVisible (authorField);

    descriptionField.setFont (UltraGateLookAndFeel::bodyFont());
    descriptionField.setTitle ("Bank notes");
    descriptionField.setInputRestrictions (500);
    descriptionField.setMultiLine (true, true);
    descriptionField.setReturnKeyStartsNewLine (true);
    descriptionField.setTextToShowWhenEmpty ("What the bank is for, who made it", ug::theme::textDim);
    descriptionField.setText (description, false);
    descriptionField.onEscapeKey = [this] { if (actions.cancel) actions.cancel(); };
    addAndMakeVisible (descriptionField);

    form::setUpButton (*this, saveButton, "SAVE", "Save the notes", [this] { saveClicked(); });
    form::setUpButton (*this, cancelButton, "CANCEL", "Go back without saving", [this] { if (actions.cancel) actions.cancel(); });

    message.setFont (UltraGateLookAndFeel::noteFont());
    message.setColour (juce::Label::textColourId, ug::theme::danger);
    message.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (message);

    authorField.setExplicitFocusOrder (1);
    descriptionField.setExplicitFocusOrder (2);
    saveButton.setExplicitFocusOrder (3);
    cancelButton.setExplicitFocusOrder (4);
    setFocusContainerType (FocusContainerType::focusContainer);
}

void BankInfoPage::resized()
{
    auto area = getLocalBounds();
    constexpr int labelWidth = 74, gap = 8, rowHeight = 24;

    bankLabel.setBounds (area.removeFromTop (rowHeight));
    area.removeFromTop (gap);

    auto row = area.removeFromTop (rowHeight);
    authorLabel.setBounds (row.removeFromLeft (labelWidth));
    authorField.setBounds (row);
    area.removeFromTop (gap);

    auto bottom = area.removeFromBottom (26);
    const int buttonWidth = (bottom.getWidth() - gap) / 2;
    saveButton.setBounds (bottom.removeFromLeft (buttonWidth));
    bottom.removeFromLeft (gap);
    cancelButton.setBounds (bottom);
    area.removeFromBottom (gap);
    message.setBounds (area.removeFromBottom (16));
    area.removeFromBottom (gap);

    descriptionLabel.setBounds (area.removeFromTop (rowHeight).removeFromLeft (labelWidth));
    descriptionField.setBounds (area);
}

bool BankInfoPage::saveClicked()
{
    if (actions.save && ! actions.save (authorField.getText(), descriptionField.getText()))
    {
        message.setText ("Could not save the notes.", juce::dontSendNotification);
        return false;
    }

    message.setText ({}, juce::dontSendNotification);

    if (actions.done)
        actions.done();

    return true;
}
} // namespace ug

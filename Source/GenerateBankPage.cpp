// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "GenerateBankPage.h"
#include "FormHelpers.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kRowHeight = 26, kLabelWidth = 120;

    void styleLabel (juce::Label& label, const juce::String& text, juce::Colour colour, float height, bool bold)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (UltraGateLookAndFeel::uiFont (height, bold));
        label.setColour (juce::Label::textColourId, colour);
        label.setBorderSize ({});
        label.setJustificationType (juce::Justification::centredLeft);
    }
}

GenerateBankPage::GenerateBankPage (Start s, Actions a) : start (std::move (s)), actions (std::move (a))
{
    setTitle ("Generate bank");

    styleLabel (prefixLabel, "NAME PREFIX", theme::textSecondary, 11.0f, true);
    styleLabel (countLabel, "HOW MANY", theme::textSecondary, 11.0f, true);
    styleLabel (bankLabel, "BANK", theme::textSecondary, 11.0f, true);
    styleLabel (seedLabel, "START SEED", theme::textSecondary, 11.0f, true);
    styleLabel (countValue, {}, theme::textPrimary, 12.0f, true);
    styleLabel (example, {}, theme::accent, 11.0f, true);
    styleLabel (summary, {}, theme::textDim, 10.5f, false);
    styleLabel (message, {}, theme::danger, 11.0f, false);
    summary.setJustificationType (juce::Justification::topLeft);
    message.setJustificationType (juce::Justification::topLeft);
    for (auto* l : { &prefixLabel, &countLabel, &bankLabel, &seedLabel, &countValue, &example, &summary, &message })
        addAndMakeVisible (*l);

    const auto setUpField = [this] (juce::TextEditor& field, const juce::String& title, const juce::String& hint, int maxLength, const juce::String& allowed)
    {
        field.setFont (UltraGateLookAndFeel::bodyFont());
        field.setTitle (title);
        field.setDescription (hint);
        field.setTooltip (hint);
        field.setInputRestrictions (maxLength, allowed);
        addAndMakeVisible (field);
    };

    setUpField (prefixField, "Name prefix", "The presets are called prefix-01, prefix-02, ... (three digits from 100)", 40, {});
    prefixField.setText (start.prefix, false);
    prefixField.setTextToShowWhenEmpty ("for example Rubber", theme::textDim);
    prefixField.onTextChange = [this] { updateExample(); };
    prefixField.onEscapeKey = [this] { if (actions.cancel) actions.cancel(); };
    prefixField.onReturnKey = [this] { generateNow(); };

    setUpField (bankField, "New bank name", "The name of the new bank. Empty: the prefix. A number is added if the name is taken", PresetLibrary::kMaxNameLength, {});
    bankField.setTextToShowWhenEmpty ("same as the prefix", theme::textDim);
    bankField.onReturnKey = [this] { generateNow(); };

    setUpField (seedField, "Start seed", "The seed of the first preset (the next ones follow). Empty: a new seed", 9, "0123456789");
    seedField.setTextToShowWhenEmpty ("new each time", theme::textDim);
    seedField.onReturnKey = [this] { generateNow(); };

    countSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    countSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    countSlider.setRange (1.0, static_cast<double> (generate::kMaxCount), 1.0);
    countSlider.setWantsKeyboardFocus (true);
    countSlider.setColour (juce::Slider::trackColourId, theme::accent);
    countSlider.setColour (juce::Slider::backgroundColourId, theme::cellOff);
    countSlider.step = 1.0;
    countSlider.fineStep = 1.0;
    countSlider.pageStep = 8.0;
    countSlider.setTitle ("How many presets");
    countSlider.setDescription ("How many presets to make, 1 to 128");
    countSlider.setTooltip ("How many presets to make (1 to 128: the host sees 128 programs)");
    countSlider.setValue (juce::jlimit (1, generate::kMaxCount, start.count), juce::dontSendNotification);
    countSlider.onValueChange = [this] { updateExample(); };
    addAndMakeVisible (countSlider);

    form::setUpButton (*this, newButton, "NEW BANK", "Put the presets in a new bank", [this] { setNewBank (true); });
    newButton.isLit = [this] { return newBank; };
    newButton.accessibleToggle = true;
    form::setUpButton (*this, existingButton, "ADD TO A BANK", "Add the presets to a bank that exists; the numbering continues after the highest number it has", [this] { setNewBank (false); });
    existingButton.isLit = [this] { return ! newBank; };
    existingButton.accessibleToggle = true;
    form::setUpButton (*this, chooseButton, "CHOOSE...", "Choose the bank to add to", [this] { showBankMenu(); });
    chooseButton.getText = [this] { return existingBank.isNotEmpty() ? existingBank : juce::String ("CHOOSE A BANK..."); };
    form::setUpButton (*this, generateButton, "GENERATE", "Make the presets", [this] { generateNow(); });
    form::setUpButton (*this, cancelButton, "CANCEL", "Go back without making anything", [this] { if (actions.cancel) actions.cancel(); });

    existingBank = start.bank;
    summary.setText (generate::describeOptions (start.options, start.mutate ? &start.mutateSettings : nullptr)
                         + "\nStarting from " + (start.sourceName.isNotEmpty() ? "\"" + start.sourceName + "\"" : juce::String ("the current sound"))
                         + (start.mutate ? ". Each preset gets its own seed (start seed, +1, +2, ...) and so its own mix of other presets; the category stays the starting sound's, and the loaded sound is not changed."
                                         : ". Each preset gets its own seed (start seed, +1, +2, ...). The category comes from the style, and the loaded sound is not changed.")
                         + " Change the options in the RANDOMIZE / MUTATE panel.",
                     juce::dontSendNotification);

    prefixField.setExplicitFocusOrder (1);
    countSlider.setExplicitFocusOrder (2);
    newButton.setExplicitFocusOrder (3);
    existingButton.setExplicitFocusOrder (4);
    bankField.setExplicitFocusOrder (5);
    seedField.setExplicitFocusOrder (6);
    generateButton.setExplicitFocusOrder (7);
    cancelButton.setExplicitFocusOrder (8);
    setFocusContainerType (FocusContainerType::focusContainer);

    setNewBank (true);
    updateExample();
}

void GenerateBankPage::setNewBank (bool shouldBeNew)
{
    newBank = shouldBeNew;
    bankField.setVisible (newBank);
    chooseButton.setVisible (! newBank);

    for (auto* b : { &newButton, &existingButton, &chooseButton })
        b->refresh();

    updateExample();
    resized();
}

void GenerateBankPage::setExistingBank (const juce::String& name)
{
    existingBank = name;
    chooseButton.refresh();
    updateExample();
}

void GenerateBankPage::showBankMenu()
{
    const auto names = actions.banks ? actions.banks() : juce::StringArray();
    juce::PopupMenu menu;

    for (int i = 0; i < names.size(); ++i)
        menu.addItem (i + 1, names[i], true, names[i].equalsIgnoreCase (existingBank));

    if (names.isEmpty())
        menu.addItem (1, "(no banks yet)", false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chooseButton).withMinimumWidth (chooseButton.getWidth()),
                        [safe = juce::Component::SafePointer<GenerateBankPage> (this), names] (int result)
                        {
                            if (safe != nullptr && result > 0 && result <= names.size())
                                safe->setExistingBank (names[result - 1]);
                        });
}

void GenerateBankPage::updateExample()
{
    const int count = juce::roundToInt (countSlider.getValue());
    countValue.setText (juce::String (count), juce::dontSendNotification);

    const int width = generate::numberWidth (count);
    const auto prefix = generate::cleanPrefix (prefixField.getText(), width);

    if (prefix.isEmpty())
        example.setText ({}, juce::dontSendNotification);
    else if (newBank)
        example.setText (count == 1 ? generate::presetName (prefix, 1, width)
                                    : generate::presetName (prefix, 1, width) + ", " + generate::presetName (prefix, 2, width)
                                          + (count > 2 ? ", ... " + generate::presetName (prefix, count, width) : juce::String()),
                         juce::dontSendNotification);
    else
        example.setText (prefix + "-NN: the numbers continue after the highest one in the bank", juce::dontSendNotification);
}

bool GenerateBankPage::generateNow()
{
    GenerateRequest request;
    request.prefix = prefixField.getText();
    request.count = juce::roundToInt (countSlider.getValue());
    request.newBank = newBank;
    request.bank = newBank ? bankField.getText().trim() : existingBank;
    request.startSeed = seedField.getText().isNotEmpty() ? static_cast<uint64_t> (seedField.getText().getLargeIntValue()) : 0u;
    request.options = start.options;
    request.mutate = start.mutate;
    request.mutateSettings = start.mutateSettings;

    if (! newBank && existingBank.isEmpty())
    {
        message.setText ("Choose the bank to add to first.", juce::dontSendNotification);
        return false;
    }

    const auto result = actions.generate ? actions.generate (request) : GenerateResult();

    if (! result.ok)
    {
        message.setText (result.error.isNotEmpty() ? result.error : juce::String ("Could not make the presets."), juce::dontSendNotification);
        return false;
    }

    message.setText ({}, juce::dontSendNotification);

    if (actions.done)
        actions.done (result);

    return true;
}

void GenerateBankPage::resized()
{
    auto area = getLocalBounds();

    auto row = [&] (juce::Label& label)
    {
        auto r = area.removeFromTop (kRowHeight);
        label.setBounds (r.removeFromLeft (kLabelWidth));
        area.removeFromTop (6);
        return r;
    };

    prefixField.setBounds (row (prefixLabel));

    {
        auto r = row (countLabel);
        countValue.setBounds (r.removeFromRight (34));
        countSlider.setBounds (r.withTrimmedRight (6));
    }

    {
        auto r = row (bankLabel);
        const int half = (r.getWidth() - 6) / 2;
        newButton.setBounds (r.removeFromLeft (half).withHeight (24));
        r.removeFromLeft (6);
        existingButton.setBounds (r.withHeight (24));
    }

    {
        auto r = area.removeFromTop (kRowHeight);
        r.removeFromLeft (kLabelWidth);
        bankField.setBounds (r);
        chooseButton.setBounds (r.withHeight (24));
        area.removeFromTop (6);
    }

    seedField.setBounds (row (seedLabel));

    example.setBounds (area.removeFromTop (20));
    area.removeFromTop (6);
    summary.setBounds (area.removeFromTop (74));
    area.removeFromTop (4);
    message.setBounds (area.removeFromTop (34));

    auto bottom = area.removeFromBottom (28);
    const int buttonWidth = (bottom.getWidth() - 8) / 2;
    generateButton.setBounds (bottom.removeFromLeft (buttonWidth));
    bottom.removeFromLeft (8);
    cancelButton.setBounds (bottom);
}
} // namespace ug

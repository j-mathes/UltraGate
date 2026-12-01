// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "SavePresetPage.h"
#include "FormHelpers.h"
#include "Settings.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kNoCategory = 1;   // combo box item ids: 1 is "(none)", the categories follow
}

SavePresetPage::SavePresetPage (const Request& r, Actions a) : request (r), actions (std::move (a))
{
    const bool saveAs = request.mode == Mode::saveAs;
    setTitle (saveAs ? "Save preset as" : "Preset information");

    const auto setUpLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (UltraGateLookAndFeel::labelFont());
        label.setColour (juce::Label::textColourId, ug::theme::textSecondary);
        label.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);
    };

    setUpLabel (nameLabel, "NAME");
    setUpLabel (bankLabel, "BANK");
    setUpLabel (categoryLabel, "CATEGORY");
    setUpLabel (authorLabel, "AUTHOR");
    setUpLabel (tagsLabel, "TAGS");
    setUpLabel (descriptionLabel, "NOTES");

    const auto setUpField = [this] (juce::TextEditor& field, const juce::String& title, int maxLength)
    {
        field.setFont (UltraGateLookAndFeel::bodyFont());
        field.setTitle (title);
        field.setInputRestrictions (maxLength);
        field.onEscapeKey = [this] { if (actions.cancel) actions.cancel(); };
        addAndMakeVisible (field);
    };

    setUpField (nameField, "Preset name", PresetLibrary::kMaxNameLength);
    setUpField (authorField, "Author", 64);
    setUpField (tagsField, "Tags, separated by commas", 200);
    setUpField (descriptionField, "Notes", 500);

    nameField.onReturnKey = [this] { saveClicked(); };
    authorField.onReturnKey = [this] { saveClicked(); };
    tagsField.onReturnKey = [this] { saveClicked(); };
    descriptionField.setMultiLine (true, true);
    descriptionField.setReturnKeyStartsNewLine (true);
    tagsField.setTextToShowWhenEmpty ("e.g. Bass, Sparse, Dark", ug::theme::textDim);
    descriptionField.setTextToShowWhenEmpty ("What the preset is for", ug::theme::textDim);

    nameField.setText (request.target.name, false);
    authorField.setText (request.info.author, false);
    tagsField.setText (request.info.tags.joinIntoString (", "), false);
    descriptionField.setText (request.info.description, false);

    // bank: the banks that exist, and any name typed in
    bankBox.setEditableText (true);
    bankBox.setTitle ("Bank");
    bankBox.setTooltip ("Pick a bank, or type the name of a new one");
    int id = 1;
    for (const auto& bank : PresetLibrary::listBanks())
        bankBox.addItem (bank, id++);
    bankBox.setText (request.target.bank.isNotEmpty() ? request.target.bank : PresetLibrary::defaultBank(), juce::dontSendNotification);
    addAndMakeVisible (bankBox);

    categoryBox.setTitle ("Category");
    categoryBox.addItem ("(none)", kNoCategory);
    auto categories = PresetLibrary::categories();
    if (request.info.category.isNotEmpty() && ! categories.contains (request.info.category, true))
        categories.add (request.info.category);   // a category from a file made elsewhere stays selectable
    for (int i = 0; i < categories.size(); ++i)
        categoryBox.addItem (categories[i], kNoCategory + 1 + i);
    setCategory (request.info.category);
    addAndMakeVisible (categoryBox);

    if (! saveAs)
    {
        nameField.setReadOnly (true);
        bankBox.setEnabled (false);
        bankBox.setEditableText (false);
        nameField.setTooltip ("Use RENAME in the browser to change the name");
    }

    form::setUpButton (*this, saveButton, "SAVE", saveAs ? "Save the current settings as this preset" : "Save the information",
                       [this] { saveClicked(); });
    form::setUpButton (*this, cancelButton, "CANCEL", "Go back without saving", [this] { if (actions.cancel) actions.cancel(); });

    message.setFont (UltraGateLookAndFeel::noteFont());
    message.setJustificationType (juce::Justification::centredLeft);
    message.setMinimumHorizontalScale (0.8f);
    addAndMakeVisible (message);

    int order = 1;
    for (auto* c : std::initializer_list<juce::Component*> { &nameField, &bankBox, &categoryBox, &authorField, &tagsField,
                                                              &descriptionField, &saveButton, &cancelButton })
        c->setExplicitFocusOrder (order++);

    setFocusContainerType (FocusContainerType::focusContainer);
}

PresetMeta SavePresetPage::startingInfo (const PresetMeta& loaded, const juce::String& savedAuthor)
{
    auto info = loaded;
    info.id = {};
    info.author = savedAuthor;
    return info;
}

void SavePresetPage::resized()
{
    auto area = getLocalBounds();
    constexpr int labelWidth = 74, gap = 8;
    const int rowHeight = 24;

    const auto row = [&] (juce::Label& label, juce::Component& field, int height = 0)
    {
        auto r = area.removeFromTop (height > 0 ? height : rowHeight);
        label.setBounds (r.removeFromLeft (labelWidth).withHeight (rowHeight));
        field.setBounds (r);
        area.removeFromTop (gap);
    };

    row (nameLabel, nameField);
    row (bankLabel, bankBox);
    row (categoryLabel, categoryBox);
    row (authorLabel, authorField);
    row (tagsLabel, tagsField);

    // buttons and message sit at the bottom; the notes take what is left
    auto bottom = area.removeFromBottom (26);
    const int buttonWidth = (bottom.getWidth() - gap) / 2;
    saveButton.setBounds (bottom.removeFromLeft (buttonWidth));
    bottom.removeFromLeft (gap);
    cancelButton.setBounds (bottom);
    area.removeFromBottom (gap);
    message.setBounds (area.removeFromBottom (16));
    area.removeFromBottom (gap);

    row (descriptionLabel, descriptionField, juce::jmax (rowHeight, area.getHeight()));
}

PresetRef SavePresetPage::getTarget() const
{
    if (request.mode == Mode::editInfo)
        return request.target;

    auto bank = PresetLibrary::sanitiseName (bankBox.getText());
    if (bank.isEmpty())
        bank = PresetLibrary::defaultBank();

    return { bank, PresetLibrary::sanitiseName (nameField.getText()) };
}

PresetMeta SavePresetPage::getInfo() const
{
    PresetMeta info;
    info.author = authorField.getText();
    info.category = categoryBox.getSelectedId() == kNoCategory ? juce::String() : categoryBox.getText();
    info.tags = PresetLibrary::parseTags (tagsField.getText());
    info.description = descriptionField.getText();
    return PresetLibrary::cleanInfo (info);
}

void SavePresetPage::setCategory (const juce::String& category)
{
    for (int i = 0; i < categoryBox.getNumItems(); ++i)
        if (categoryBox.getItemText (i).equalsIgnoreCase (category) && categoryBox.getItemId (i) != kNoCategory)
        {
            categoryBox.setSelectedItemIndex (i, juce::dontSendNotification);
            return;
        }

    categoryBox.setSelectedId (kNoCategory, juce::dontSendNotification);
}

void SavePresetPage::showMessage (const juce::String& text, bool isError)
{
    message.setColour (juce::Label::textColourId, isError ? ug::theme::danger : ug::theme::textSecondary);
    message.setText (text, juce::dontSendNotification);
}

void SavePresetPage::confirm (const juce::String& question, std::function<void()> onYes)
{
    if (actions.confirm)
    {
        actions.confirm (question, std::move (onYes));
        return;
    }

    juce::PopupMenu menu;
    menu.addItem (1, question);
    menu.addItem (2, "Cancel");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveButton).withMinimumWidth (220),
                        [safe = juce::Component::SafePointer<SavePresetPage> (this), onYes = std::move (onYes)] (int result)
                        {
                            if (safe != nullptr && result == 1)
                                onYes();
                        });
}

bool SavePresetPage::store (const PresetRef& target)
{
    const auto info = getInfo();

    if (! actions.save || ! actions.save (target, info))
    {
        showMessage (request.mode == Mode::saveAs ? "Could not save the preset." : "Could not save the information.", true);
        return false;
    }

    if (request.mode == Mode::saveAs && info.author.isNotEmpty())
        Settings::setDefaultAuthor (info.author);   // offered again the next time

    if (actions.done)
        actions.done();

    return true;
}

bool SavePresetPage::saveClicked()
{
    const auto target = getTarget();

    if (! target.isValid())
    {
        showMessage ("Type a name for the preset first.", true);
        return false;
    }

    const auto current = actions.current ? actions.current() : PresetRef();

    // saving over another preset needs a confirmation; saving over the loaded one (the usual "update") does not
    if (request.mode == Mode::saveAs && PresetLibrary::exists (target) && target != current)
    {
        confirm ("Overwrite \"" + target.name + "\"", [this, target] { store (target); });
        return false;
    }

    return store (target);
}
} // namespace ug

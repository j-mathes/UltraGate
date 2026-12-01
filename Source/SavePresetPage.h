// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ParamControls.h"
#include "PresetLibrary.h"

namespace ug
{
/** The form behind SAVE AS and INFO in the side panel: name, bank, category, author, tags and description of a preset.

    SAVE AS stores the current settings as a new (or an existing) preset. INFO edits the descriptive information of a
    stored preset and leaves its settings alone; the name and bank are then shown but cannot be changed (use RENAME in
    the browser). The bank box takes a bank that exists or the name of a new one, which is created when the preset is
    saved. Saving over a different existing preset asks first. */
class SavePresetPage : public juce::Component
{
public:
    enum class Mode { saveAs, editInfo };

    struct Request
    {
        Mode mode = Mode::saveAs;
        PresetRef target;    // the name and bank to start with (editInfo: the preset being edited)
        PresetMeta info;     // author, category, tags and description to start with
    };

    struct Actions
    {
        std::function<PresetRef()> current;                                // the loaded preset: saving over it needs no question
        std::function<bool (const PresetRef&, const PresetMeta&)> save;    // stores the preset (saveAs) or its information (editInfo)
        std::function<void()> done, cancel;                                // after a successful save / when the form is dismissed
        /** Asks a yes / no question and calls `onYes` for yes. Optional: a small popup menu next to SAVE is used without it. */
        std::function<void (const juce::String& question, std::function<void()> onYes)> confirm;
    };

    SavePresetPage (const Request& request, Actions actions);

    /** The information SAVE AS starts from: that of the loaded preset (a copy keeps its category, tags and notes), without
        its id, and with the author you used last (`savedAuthor`, empty if none) instead of the loaded preset's, so a copy
        of someone else's preset does not carry their name. */
    static PresetMeta startingInfo (const PresetMeta& loaded, const juce::String& savedAuthor);

    void resized() override;

    // The form's current content, as it would be saved.
    PresetRef getTarget() const;
    PresetMeta getInfo() const;
    void setName (const juce::String& name) override { nameField.setText (name, true); }
    void setBank (const juce::String& bank)        { bankBox.setText (bank, juce::sendNotification); }
    void setCategory (const juce::String& category);
    void setAuthor (const juce::String& author)    { authorField.setText (author, true); }
    void setTags (const juce::String& tags)        { tagsField.setText (tags, true); }
    void setDescription (const juce::String& text) { descriptionField.setText (text, true); }

    /** What the SAVE button does. Returns false if nothing was saved (an empty name, or the save failed). */
    bool saveClicked();

private:
    void showMessage (const juce::String& text, bool isError);
    void confirm (const juce::String& question, std::function<void()> onYes);
    bool store (const PresetRef& target);

    Request request;
    Actions actions;

    juce::Label nameLabel, bankLabel, categoryLabel, authorLabel, tagsLabel, descriptionLabel, message;
    juce::TextEditor nameField, authorField, tagsField, descriptionField;
    juce::ComboBox bankBox, categoryBox;
    StateButton saveButton, cancelButton;
};
} // namespace ug

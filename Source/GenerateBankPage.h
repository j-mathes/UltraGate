// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>

#include <juce_gui_basics/juce_gui_basics.h>

#include "GenerateBank.h"
#include "ParamControls.h"
#include "NudgeSlider.h"

namespace ug
{
/** The GENERATE BANK form in the side panel (an in-panel form, like NEW BANK): a name prefix, how many presets, a new bank or an existing one, and a
    starting seed. GENERATE runs `generate` with the request; the page stays open (with the reason) until it succeeds. The Randomizer's options
    are shown in a line of text: they are the ones of the RANDOMIZER panel. */
class GenerateBankPage : public juce::Component
{
public:
    struct Actions
    {
        std::function<GenerateResult (const GenerateRequest&)> generate;
        std::function<void (const GenerateResult&)> done;      // after a successful generate
        std::function<void()> cancel;
        std::function<juce::StringArray()> banks;              // the existing banks, for ADD TO
    };

    struct Start
    {
        juce::String prefix;                // what was typed last time
        int count = 8;
        RandomizerOptions options;          // the options of the panel
        bool mutate = false;                // the panel's mode: make the presets with Mutate
        MutateSettings mutateSettings;      // its method and scope
        juce::String sourceName;            // the loaded preset (empty: "the current sound")
        juce::String bank;                  // the bank that is open, offered for ADD TO
    };

    GenerateBankPage (Start start, Actions actions);

    void resized() override;

    // what the buttons and fields do, for tests
    void setPrefix (const juce::String& text) { prefixField.setText (text, true); }
    void setCount (int count) { countSlider.setValue (count, juce::sendNotificationSync); }
    void setNewBank (bool shouldBeNew);
    void setBankName (const juce::String& text) { bankField.setText (text, true); }
    void setExistingBank (const juce::String& name);
    void setSeedText (const juce::String& text) { seedField.setText (text, false); }
    /** What the GENERATE button does. Returns true if the presets were made. */
    bool generateNow();
    juce::String getMessage() const { return message.getText(); }
    juce::String getExample() const { return example.getText(); }

private:
    void updateExample();
    void showBankMenu();

    Start start;
    Actions actions;
    bool newBank = true;
    juce::String existingBank;

    juce::Label prefixLabel, countLabel, bankLabel, seedLabel, example, summary, message, countValue;
    juce::TextEditor prefixField, bankField, seedField;
    NudgeSlider countSlider;
    StateButton newButton, existingButton, generateButton, cancelButton, chooseButton;
};
} // namespace ug

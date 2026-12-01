// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <memory>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ModuleTree.h"
#include "ParamControls.h"
#include "Randomizer.h"
#include "NudgeSlider.h"
#include "Settings.h"

namespace ug
{
/** The RANDOMIZER panel (PLAN_generators.md 3.4 and 4.1), after the Mutate / Randomize panes of Massive XL.

    At the top: the mode (RANDOMIZE makes new values, MUTATE takes modules and patterns from other presets), one slider (AMOUNT, or DIVERGENCE in MUTATE), the big ALL button
    (which keeps locked modules) and the seed. Two tabs follow. MODULES is the tree: GATE and PATTERN, CHANNEL 1 and CHANNEL 2, each group with a lock and an icon that
    triggers the group, and a numbered circle for every module that triggers that one module, with what it holds now and a lock of its own. A trigger always runs, even on a
    locked module; the locks only guard ALL, the toolbar's RND / MUT button and GENERATE BANK. OPTIONS holds the style, the pattern options, and for MUTATE the source and method.

    Every change is saved at once through `setOptions` / `setGenerator`; the page keeps no state of its own except the seed typed in the box and the last result shown. The same
    options and mode are what the toolbar's RND button uses. */
class RandomizerPage : public juce::Component, private juce::Timer
{
public:
    struct RunResult
    {
        uint64_t seed = 0;
        juce::String message;   // what happened, for the result line ("Mutated Ch1 Filter, Ch2 Delay from 3 presets, seed 482913")
    };

    struct Actions
    {
        std::function<RandomizerOptions()> getOptions;                       // the saved options
        std::function<void (const RandomizerOptions&)> setOptions;           // saves them
        std::function<Settings::Generator()> getGenerator;                   // RANDOMIZE or MUTATE, and the Mutate settings
        std::function<void (const Settings::Generator&)> setGenerator;       // saves them
        std::function<RunResult (const RandomizerOptions&)> run;             // randomizes or mutates with these options (the seed is the one typed, or 0)
        std::function<uint64_t()> lastSeed;                                  // the seed of the last result, by the panel or the toolbar (0 = none yet)
        std::function<juce::String()> lastMessage;                           // the message of the last result
        std::function<RandomizerValues()> currentValues;                     // the sound as it is now (for what each slot holds)
        std::function<RandomizerContext()> context;                          // the bar of the time signature and the selected pattern
        std::function<void()> generateBank;                                  // opens the GENERATE BANK form
        std::function<juce::String()> learnedSummary;                        // what LEARN FROM MY LIBRARY learns from now ("Learned from: Drums 21, ...")
    };

    enum Tab { modulesTab = 0, optionsTab = 1 };
    enum Group { gateGroup = 0, patternGroup = 1, channel1Group = 2, channel2Group = 3 };

    explicit RandomizerPage (Actions actions);
    ~RandomizerPage() override;

    void resized() override;

    int getTab() const noexcept { return tab; }
    void showTab (int newTab);

    /** The options and mode as the page has them now, for tests. */
    const RandomizerOptions& getOptions() const noexcept   { return options; }
    const Settings::Generator& getGenerator() const noexcept { return generator; }
    void setMutateMode (bool mutate);

    juce::String getSeedText() const { return seedBox.getText(); }
    void setSeedText (const juce::String& text) { seedBox.setText (text, juce::dontSendNotification); }
    juce::String getResultText() const { return resultLabel.getText(); }
    juce::String getLearnNote() const { return learnNote->getText(); }

    /** What the big button does: changes every module that is not locked. */
    void runAll();
    /** What a circle does: changes that one module, locked or not. A pattern is 1 to 4. */
    void triggerModule (int module);
    void triggerPattern (int pattern);
    /** What an icon does: changes the modules of the group that are not locked (all of them when the whole group is locked). */
    void triggerGroup (int group);

    /** The slots and groups, for tests. */
    ModuleSlot* slotForModule (int module);
    ModuleSlot* slotForPattern (int pattern);
    ModuleGroup* groupAt (int group);

private:
    StateButton& makeButton (const juce::String& text, const juce::String& tip, std::function<bool()> lit, std::function<void()> click,
                             juce::Colour accent, float fontHeight = 10.5f);
    juce::Label& makeLabel (const juce::String& text, juce::Colour colour, float fontHeight, bool bold);
    void setUpSlider (NudgeSlider& slider, double minimum, double maximum, const juce::String& title, const juce::String& tip);
    void buildTree();
    void commit();            // saves the options and brings every control up to date
    void commitGenerator();
    void refreshControls();
    void updateLearnNote (bool reread = false);   // the line beside LEARN FROM MY LIBRARY (rereading the library only when the tab opens or the button is pressed)
    void refreshSlots();
    void toggleModuleLock (int module);
    void togglePatternLock (int pattern);
    void toggleGroupLock (int group);
    void toggleStyle (int style);
    uint32_t groupMask (int group) const noexcept;
    int styleCount() const noexcept;
    int selectedPattern() const;
    RunResult runWith (RandomizerOptions options);
    void timerCallback() override;

    Actions callbacks;
    RandomizerOptions options;
    Settings::Generator generator;
    int tab = modulesTab;
    bool syncing = false;
    uint64_t shownSeed = 0;
    RandomizerValues shownValues {};
    int shownSelected = 1;
    bool haveValues = false;
    juce::String learnedText;   // what the library offered the last time it was read

    juce::OwnedArray<StateButton> buttons;
    juce::OwnedArray<juce::Label> labels;
    std::vector<juce::Component*> modulesParts, optionsParts;   // what each tab shows

    std::unique_ptr<ModuleGroup> groups[4];

    StateButton* randomizeMode = nullptr;
    StateButton* mutateMode = nullptr;
    StateButton* allButton = nullptr;
    StateButton* useSeedButton = nullptr;
    StateButton* modulesTabButton = nullptr;
    StateButton* optionsTabButton = nullptr;
    StateButton* typesButton = nullptr;
    StateButton* reachButton = nullptr;
    StateButton* euclidButton = nullptr;
    StateButton* combineButton = nullptr;
    StateButton* learnButton = nullptr;
    StateButton* followButton = nullptr;
    StateButton* sourceButton = nullptr;
    StateButton* methodButton = nullptr;
    StateButton* densityAuto = nullptr;
    StateButton* tiesAuto = nullptr;
    StateButton* generateButton = nullptr;
    std::array<StateButton*, kNumStyles> styleButtons {};

    juce::TextEditor seedBox;
    juce::Label* seedLabel = nullptr;
    juce::Label* amountLabel = nullptr;
    juce::Label* densityLabel = nullptr;
    juce::Label* accentLabel = nullptr;
    juce::Label* tiesLabel = nullptr;
    juce::Label* styleLabel = nullptr;
    juce::Label* resultHeading = nullptr;
    juce::Label* sourceNote = nullptr;
    juce::Label* learnNote = nullptr;
    juce::Label resultLabel;
    NudgeSlider amountSlider, densitySlider, accentSlider, tiesSlider;
};
} // namespace ug

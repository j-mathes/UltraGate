// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "NudgeSlider.h"
#include "ParamControls.h"

namespace ug
{
/** The settings panel: six tabs (AUDIO, INTERFACE, TRANSPORT, METERS, HELP, ABOUT). Every group of options is headed PER SESSION (saved with the
    project or the Standalone's state) or PER USER (saved on this computer, shared by every instance). METERS holds the meters and their settings,
    ABOUT its text, and HELP a summary and a button for the full help. */
class SettingsPage : public juce::Component, private juce::Timer
{
public:
    enum Tab { audioTab, interfaceTab, transportTab, metersTab, helpTab, aboutTab, numTabs };

    struct Actions
    {
        std::function<void()> toggleHighContrast, toggleSmoothing, toggleRestart, toggleKeepPatterns, toggleBeatDividers, toggleOversampleDrive, toggleSoftClip,
                              showHelp, showTutorial, saveReport,
                              openProjectPage;                   // ABOUT: open the project's page in the user's web browser
        std::function<bool()> isSmoothing, isRestart, isKeepPatterns, isBeatDividers, isOversampleDrive, isSoftClip,   // current state of the options
                              isStandalone;                      // the Standalone's own transport is in use (not a host's)
        std::function<std::unique_ptr<juce::Component>()> createMetersView;   // the meters and their settings, shown on the METERS tab
        std::function<int()> getGlideMs;                // glide time in milliseconds
        std::function<void (int milliseconds, bool save)> setGlideMs;   // save = false while the slider is being dragged
        std::function<double()> getTempo;               // the Standalone's tempo, which is also the one it starts with
        std::function<void (double bpm, bool save)> setTempo;
        std::function<int()> getNumerator, getDenominator;
        std::function<void (int numerator, int denominator)> setSignature;
        std::function<int()> getTapTaps;                // how many taps the tap tempo averages
        std::function<void (int taps)> setTapTaps;
        std::function<void (int tab)> tabChanged;       // so the editor can open the panel on the same tab next time
    };

    explicit SettingsPage (Actions actions, int initialTab = audioTab);
    ~SettingsPage() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    int getTab() const noexcept { return currentTab; }
    void showTab (int tab);
    StateButton& getReportButton() noexcept { return reportButton; }   // for tests
    StateButton& getProjectButton() noexcept { return projectButton; }
    StateButton& getTutorialButton() noexcept { return tutorialButton; }

private:
    struct Item
    {
        int tab, height, gapBefore;
        std::function<void (juce::Rectangle<int>)> place;
    };

    void timerCallback() override;
    void updateGlideLabel();
    void updateTempoLabel();
    void updateTapLabel();
    void commitTempoText();
    void nudgeTempo (double delta);
    void updateTransportEnabled();
    void showNumeratorMenu();
    void showDenominatorMenu();

    // what the constructor builds: the buttons, then the tab buttons, then each tab in turn
    void setUpButtons();
    void buildTabButtons();
    void buildAudioTab();
    void buildInterfaceTab();
    void buildTransportTab();
    void buildTempoRows();
    void buildSignatureRow();
    void buildTapRow();
    void buildMetersTab();
    void buildHelpTab();
    void buildAboutTab();

    // building blocks of the tabs
    juce::Label& makeLabel (int tab, const juce::String& text, juce::Colour colour, float fontHeight, bool bold);
    void addHeading (int tab, const juce::String& text);
    void addNote (int tab, const juce::String& text, int height);
    void addToggleRow (int tab, StateButton& button, const juce::String& note);
    void adopt (int tab, juce::Component& component);

    Actions callbacks;
    int currentTab = audioTab;
    std::array<StateButton, numTabs> tabButtons;
    std::vector<Item> items;
    std::vector<std::pair<int, juce::Component*>> members;   // every child and the tab it belongs to
    juce::OwnedArray<juce::Label> labels;

    StateButton contrastButton, smoothButton, restartButton, keepButton, dividersButton, oversampleButton, softClipButton,
                helpButton, tutorialButton, reportButton, projectButton, numeratorButton, denominatorButton, tempoDownButton, tempoUpButton;
    juce::Label glideLabel, tempoLabel, bpmLabel, tapLabel, signatureLabel, standaloneNote;
    juce::TextEditor tempoField;
    NudgeSlider glideSlider, tapSlider;
    TempoSlider tempoSlider;
    std::unique_ptr<juce::Component> metersView;
    bool glideEnabled = true;
    bool standalone = true;
};
} // namespace ug

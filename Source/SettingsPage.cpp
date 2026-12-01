// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "SettingsPage.h"

#include <algorithm>
#include <cmath>
#include "ProjectInfo.h"
#include "Settings.h"
#include "TransportClock.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kTabHeight = 26, kRowHeight = 38, kButtonWidth = 236, kGap = 12, kLabelWidth = 190;

    const char* const kTabNames[SettingsPage::numTabs] = { "AUDIO", "INTERFACE", "TRANSPORT", "METERS", "HELP", "ABOUT" };

    const char* const kPerSession = "PER SESSION   saved with the project (or the Standalone's state)";
    const char* const kPerUser = "PER USER   saved on this computer, the same in every instance";
}

// ---------------------------------------------------------------------------
// SettingsPage
// ---------------------------------------------------------------------------
juce::Label& SettingsPage::makeLabel (int tab, const juce::String& text, juce::Colour colour, float fontHeight, bool bold)
{
    auto& label = *labels.add (new juce::Label);
    label.setFont (UltraGateLookAndFeel::uiFont (fontHeight, bold));
    label.setColour (juce::Label::textColourId, colour);
    label.setBorderSize ({});
    label.setJustificationType (juce::Justification::topLeft);
    label.setText (text, juce::dontSendNotification);
    adopt (tab, label);
    return label;
}

void SettingsPage::adopt (int tab, juce::Component& component)
{
    addChildComponent (component);
    members.push_back ({ tab, &component });
}

void SettingsPage::addHeading (int tab, const juce::String& text)
{
    auto& label = makeLabel (tab, text, ug::theme::textSecondary, 10.5f, true);
    label.setJustificationType (juce::Justification::centredLeft);
    const bool first = ! std::any_of (items.begin(), items.end(), [tab] (const Item& i) { return i.tab == tab; });
    items.push_back ({ tab, 20, first ? 0 : 14, [&label] (juce::Rectangle<int> r) { label.setBounds (r); } });
}

void SettingsPage::addNote (int tab, const juce::String& text, int height)
{
    auto& label = makeLabel (tab, text, ug::theme::textDim, 10.5f, false);
    items.push_back ({ tab, height, 4, [&label] (juce::Rectangle<int> r) { label.setBounds (r); } });
}

void SettingsPage::addToggleRow (int tab, StateButton& button, const juce::String& note)
{
    auto& label = makeLabel (tab, note, ug::theme::textDim, 10.5f, false);
    label.setJustificationType (juce::Justification::centredLeft);
    adopt (tab, button);
    items.push_back ({ tab, kRowHeight, 0, [&button, &label] (juce::Rectangle<int> r)
                       {
                           button.setBounds (r.removeFromLeft (kButtonWidth).withHeight (26));
                           r.removeFromLeft (kGap);
                           label.setBounds (r.withTrimmedBottom (2));
                       } });
}

SettingsPage::SettingsPage (Actions actions, int initialTab) : callbacks (std::move (actions))
{
    setTitle ("Settings");

    setUpButtons();
    buildTabButtons();
    buildAudioTab();
    buildInterfaceTab();
    buildTransportTab();
    buildMetersTab();
    buildHelpTab();
    buildAboutTab();

    for (auto* b : { &contrastButton, &smoothButton, &restartButton, &keepButton, &dividersButton, &oversampleButton, &softClipButton,
                     &helpButton, &tutorialButton, &reportButton, &projectButton, &numeratorButton, &denominatorButton })
        b->refresh();

    for (auto& b : tabButtons)
        b.refresh();

    showTab (juce::jlimit (0, numTabs - 1, initialTab));
    updateTransportEnabled();
    startTimerHz (10);
}

void SettingsPage::setUpButtons()
{
    const auto toggle = [] (StateButton& b, const juce::String& text, std::function<bool()> lit, std::function<void()> click,
                            const juce::String& tooltip, const juce::String& description)
    {
        b.getText = [text] { return text; };
        b.isLit = std::move (lit);
        b.accessibleToggle = true;
        b.onClick = [&b, click = std::move (click)] { if (click) click(); b.refresh(); };
        b.setTooltip (tooltip);
        b.setDescription (description);
    };

    toggle (contrastButton, "HIGH CONTRAST", [] { return ug::theme::isHighContrast(); },
            [this] { if (callbacks.toggleHighContrast) callbacks.toggleHighContrast(); },
            "High-contrast theme on / off. Saved as a user setting.", "High-contrast theme on or off");

    toggle (dividersButton, "BEAT DIVIDERS", [this] { return callbacks.isBeatDividers && callbacks.isBeatDividers(); },
            [this] { if (callbacks.toggleBeatDividers) callbacks.toggleBeatDividers(); },
            "On: a faint line separates each beat in the step grid (and a brighter line the end of the bar). Off: no beat lines.",
            "Beat dividers in the step grid, on or off");

    toggle (smoothButton, "SMOOTH PROGRAM CHANGES", [this] { return callbacks.isSmoothing && callbacks.isSmoothing(); },
            [this] { if (callbacks.toggleSmoothing) callbacks.toggleSmoothing(); },
            "On: the effect settings glide to their new values over about 50 ms when a program or preset is loaded, "
            "so it does not click. Off: they change at once (apart from the 15 ms smoothing every knob has).",
            "Smooth program changes on or off");

    toggle (restartButton, "RESTART PATTERN ON CHANGE", [this] { return callbacks.isRestart && callbacks.isRestart(); },
            [this] { if (callbacks.toggleRestart) callbacks.toggleRestart(); },
            "On: loading a program or preset starts the pattern chain (1>2, 3>4, 1>4) over at the next bar. "
            "Off: the chain carries on from where it was. Has no effect in Selected mode.",
            "Restart the pattern chain when a program is loaded, on or off");

    toggle (keepButton, "KEEP MY PATTERNS", [this] { return callbacks.isKeepPatterns && callbacks.isKeepPatterns(); },
            [this] { if (callbacks.toggleKeepPatterns) callbacks.toggleKeepPatterns(); },
            "On: loading a preset leaves the steps, ties and the four stored patterns as they are, and takes "
            "everything else (gate, effects) from the preset. Off: a preset brings its own patterns. "
            "INIT always resets everything.",
            "Keep my patterns when a preset is loaded, on or off");

    toggle (oversampleButton, "OVERSAMPLE DRIVE (2x)", [this] { return callbacks.isOversampleDrive && callbacks.isOversampleDrive(); },
            [this] { if (callbacks.toggleOversampleDrive) callbacks.toggleOversampleDrive(); },
            "On: the DRIVE of the EQ stages runs at twice the sample rate, so its harsh high harmonics are filtered "
            "out instead of folding back as aliasing (no extra delay, a little more CPU). Off: the original sound. "
            "Saved with this session, not with presets.",
            "Oversample the drive 2x, on or off");

    toggle (softClipButton, "SOFT CLIP OUTPUT", [this] { return callbacks.isSoftClip && callbacks.isSoftClip(); },
            [this] { if (callbacks.toggleSoftClip) callbacks.toggleSoftClip(); },
            "On: loud peaks are bent smoothly towards full scale instead of being cut off at it (the signal is left "
            "alone up to about -3 dB, and nothing reaches 0 dB). Gentler than the hard clip, with no extra delay. "
            "Off: the original hard clip at 0 dB. Saved with this session, not with presets.",
            "Soft clip the output instead of hard clipping, on or off");

    helpButton.getText = [] { return juce::String ("OPEN HELP GUIDE"); };
    helpButton.onClick = [this] { if (callbacks.showHelp) callbacks.showHelp(); };
    helpButton.setTooltip ("Open the guide: what everything is for, page by page, with a contents list (F1 opens it at the page for the control under the mouse)");

    tutorialButton.getText = [] { return juce::String ("OPEN TUTORIAL"); };
    tutorialButton.onClick = [this] { if (callbacks.showTutorial) callbacks.showTutorial(); };
    tutorialButton.setTooltip ("Open the tutorial: short lessons to follow with the plug-in open, from your first rhythm to the morph pad");

    reportButton.getText = [] { return juce::String ("SAVE DEBUG REPORT"); };
    reportButton.onClick = [this] { if (callbacks.saveReport) callbacks.saveReport(); };
    reportButton.setTooltip ("Save a JSON file and a formatted HTML page that describe this instance: the plug-in and host, the loaded preset and what differs from it, "
                             "every setting, the macros, the morph and the animator, the options and the undo history. For bug reports; it holds no license key, user name or file path.");

    projectButton.getText = [] { return juce::String ("VIEW SOURCE ON GITHUB"); };
    projectButton.onClick = [this] { if (callbacks.openProjectPage) callbacks.openProjectPage(); };
    projectButton.setTooltip ("Open the project's page in your web browser: the source code, the releases and the issue tracker. "
                              "UltraGate itself never connects to the internet; this opens your browser, only when you click it.");
}

void SettingsPage::buildTabButtons()
{
    for (int t = 0; t < numTabs; ++t)
    {
        auto& b = tabButtons[static_cast<size_t> (t)];
        b.getText = [t] { return juce::String (kTabNames[t]); };
        b.isLit = [this, t] { return currentTab == t; };
        b.accessibleToggle = true;
        b.onClick = [this, t] { showTab (t); };
        b.setTooltip (juce::String (kTabNames[t]) + " settings");
        b.setDescription (juce::String (kTabNames[t]) + " settings tab");
        addAndMakeVisible (b);
    }
}

void SettingsPage::buildAudioTab()
{
    addHeading (audioTab, kPerSession);
    addToggleRow (audioTab, oversampleButton, "The EQ drive runs at 2x the sample rate: less aliasing, a little more CPU.");
    addToggleRow (audioTab, softClipButton, "Bends loud peaks towards full scale instead of cutting them off.");

    addHeading (audioTab, kPerUser);
    addToggleRow (audioTab, smoothButton, "The effects glide to the new settings when a program or preset is loaded.");
    addToggleRow (audioTab, restartButton, "A new program starts the pattern chain over at the next bar.");
    addToggleRow (audioTab, keepButton, "A preset leaves your steps, ties and patterns as they are.");

    glideSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    glideSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    glideSlider.setRange (static_cast<double> (Settings::kMinGlideMs), static_cast<double> (Settings::kMaxGlideMs), 1.0);
    glideSlider.setSkewFactorFromMidPoint (60.0);   // more room at the short end
    glideSlider.setDoubleClickReturnValue (true, static_cast<double> (Settings::kDefaultGlideMs));
    glideSlider.setWantsKeyboardFocus (true);
    glideSlider.setColour (juce::Slider::trackColourId, ug::theme::accent);
    glideSlider.setColour (juce::Slider::backgroundColourId, ug::theme::cellOff);
    glideSlider.textFromValueFunction = [] (double value) { return juce::String (juce::roundToInt (value)) + " ms"; };
    glideSlider.setTitle ("Glide time");
    glideSlider.setDescription ("How long the effect settings glide when a program or preset is loaded, in milliseconds");
    glideSlider.setTooltip ("How long the glide takes when a program or preset is loaded. Double-click to reset to "
                            + juce::String (Settings::kDefaultGlideMs) + " ms.");
    glideSlider.setValue (callbacks.getGlideMs ? callbacks.getGlideMs() : Settings::kDefaultGlideMs, juce::dontSendNotification);
    glideSlider.onValueChange = [this]
    {
        if (callbacks.setGlideMs)
            callbacks.setGlideMs (juce::roundToInt (glideSlider.getValue()), ! glideSlider.isMouseButtonDown());   // saved when released
        updateGlideLabel();
    };
    glideSlider.onDragEnd = [this]
    {
        if (callbacks.setGlideMs)
            callbacks.setGlideMs (juce::roundToInt (glideSlider.getValue()), true);
    };
    glideLabel.setFont (UltraGateLookAndFeel::labelFont());
    glideLabel.setJustificationType (juce::Justification::centredLeft);
    adopt (audioTab, glideLabel);
    adopt (audioTab, glideSlider);
    items.push_back ({ audioTab, 28, 4, [this] (juce::Rectangle<int> r)
                       {
                           glideLabel.setBounds (r.removeFromLeft (kLabelWidth));
                           glideSlider.setBounds (r.withTrimmedRight (4));
                       } });
    updateGlideLabel();
}

void SettingsPage::buildInterfaceTab()
{
    addHeading (interfaceTab, kPerUser);
    addToggleRow (interfaceTab, contrastButton, "Black background, white text and brighter outlines.");
    addToggleRow (interfaceTab, dividersButton, "A faint line after each beat in the step grid; a brighter one after the bar.");
    addNote (interfaceTab, "The window size is remembered too (drag the corner to resize). The window is a little taller while the pattern has "
                           "more than 16 steps.", 40);
}

void SettingsPage::buildTransportTab()
{
    addHeading (transportTab, kPerUser);
    buildTempoRows();
    buildSignatureRow();
    buildTapRow();
}

void SettingsPage::buildTempoRows()
{
    standaloneNote.setFont (UltraGateLookAndFeel::uiFont (10.5f, false));
    standaloneNote.setColour (juce::Label::textColourId, ug::theme::textDim);
    standaloneNote.setBorderSize ({});
    standaloneNote.setJustificationType (juce::Justification::topLeft);
    adopt (transportTab, standaloneNote);
    items.push_back ({ transportTab, 40, 4, [this] (juce::Rectangle<int> r) { standaloneNote.setBounds (r); } });

    tempoSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    tempoSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    tempoSlider.setRange (kMinTempo, kMaxTempo, 0.1);
    tempoSlider.setDoubleClickReturnValue (true, kDefaultTempo);
    tempoSlider.setWantsKeyboardFocus (true);
    tempoSlider.setColour (juce::Slider::trackColourId, ug::theme::accent);
    tempoSlider.setColour (juce::Slider::backgroundColourId, ug::theme::cellOff);
    tempoSlider.step = 0.1;       // the arrow keys move a tenth of a BPM, Shift one BPM, Page Up / Down ten
    tempoSlider.fineStep = 1.0;
    tempoSlider.pageStep = 10.0;
    tempoSlider.setTitle ("Tempo");
    tempoSlider.setDescription ("The tempo of the Standalone transport in beats per minute, which it also starts with. Dragging moves one BPM at a time; "
                                "the arrow keys move a tenth, with Shift one");
    tempoSlider.setTooltip ("The Standalone's tempo (20 to 400 BPM); it starts with the tempo it had last. Drag for whole BPM, or use the arrow keys (0.1, "
                            "Shift: 1) or the mouse wheel (1, Shift: 0.1). Double-click to reset to 120.");
    tempoSlider.setValue (callbacks.getTempo ? callbacks.getTempo() : kDefaultTempo, juce::dontSendNotification);
    tempoSlider.onValueChange = [this]
    {
        if (callbacks.setTempo)
            callbacks.setTempo (tempoSlider.getValue(), ! tempoSlider.isMouseButtonDown());   // saved when released
        updateTempoLabel();
    };
    tempoSlider.onDragEnd = [this] { if (callbacks.setTempo) callbacks.setTempo (tempoSlider.getValue(), true); };

    tempoLabel.setFont (UltraGateLookAndFeel::labelFont());
    tempoLabel.setJustificationType (juce::Justification::centredLeft);
    tempoLabel.setText ("TEMPO", juce::dontSendNotification);
    bpmLabel.setFont (UltraGateLookAndFeel::labelFont());
    bpmLabel.setJustificationType (juce::Justification::centredLeft);
    bpmLabel.setText ("BPM", juce::dontSendNotification);

    tempoField.setFont (UltraGateLookAndFeel::bodyFont());
    tempoField.setInputRestrictions (6, "0123456789.,");
    tempoField.setJustification (juce::Justification::centredRight);
    tempoField.setTitle ("Tempo value");
    tempoField.setDescription ("Type the tempo in beats per minute (20 to 400, tenths allowed) and press Enter");
    tempoField.setTooltip ("Type a tempo (20 to 400, tenths allowed) and press Enter.");
    tempoField.onReturnKey = [this] { commitTempoText(); tempoField.selectAll(); };
    tempoField.onFocusLost = [this] { commitTempoText(); };
    tempoField.onEscapeKey = [this]
    {
        tempoField.setText (juce::String (tempoSlider.getValue(), 1), false);
        tempoField.giveAwayKeyboardFocus();
    };

    const auto setUpNudge = [this] (StateButton& b, const juce::String& text, double delta, const juce::String& tip)
    {
        b.getText = [text] { return text; };
        b.onClick = [this, delta] { nudgeTempo (delta); };
        b.setTooltip (tip);
        b.setDescription (tip);
        b.refresh();
    };
    setUpNudge (tempoDownButton, "-", -0.1, "Tempo down by a tenth of a BPM");
    setUpNudge (tempoUpButton, "+", 0.1, "Tempo up by a tenth of a BPM");

    adopt (transportTab, tempoLabel);
    adopt (transportTab, tempoField);
    adopt (transportTab, bpmLabel);
    adopt (transportTab, tempoDownButton);
    adopt (transportTab, tempoUpButton);
    adopt (transportTab, tempoSlider);
    items.push_back ({ transportTab, 28, 8, [this] (juce::Rectangle<int> r)
                       {
                           tempoLabel.setBounds (r.removeFromLeft (kLabelWidth));
                           tempoField.setBounds (r.removeFromLeft (72).withSizeKeepingCentre (72, 24));
                           r.removeFromLeft (6);
                           bpmLabel.setBounds (r.removeFromLeft (34));
                           r.removeFromLeft (12);
                           tempoDownButton.setBounds (r.removeFromLeft (30).withSizeKeepingCentre (30, 24));
                           r.removeFromLeft (4);
                           tempoUpButton.setBounds (r.removeFromLeft (30).withSizeKeepingCentre (30, 24));
                       } });
    items.push_back ({ transportTab, 22, 2, [this] (juce::Rectangle<int> r) { tempoSlider.setBounds (r.withTrimmedRight (4)); } });
    updateTempoLabel();

    addNote (transportTab, "WAYS TO SET THE TEMPO (here and in the footer)\n"
                           "TYPE  a value and press Enter: tenths are fine (101.5). Escape puts the old value back.\n"
                           "DRAG  the slider: one whole BPM at a time.\n"
                           "- / +  buttons, or the arrow keys: 0.1 BPM. Shift + arrow: 1 BPM. Page Up / Page Down: 10 BPM.\n"
                           "WHEEL  over the slider: 1 BPM a notch; Shift + wheel: 0.1 BPM.\n"
                           "DOUBLE-CLICK  this slider: back to 120. In the footer, double-click the tempo to type it.\n"
                           "TAP  in the footer: the average of the last taps (see TAPS AVERAGED below).", 94);
}

void SettingsPage::buildSignatureRow()
{
    numeratorButton.getText = [this] { return juce::String (callbacks.getNumerator ? callbacks.getNumerator() : 4); };
    numeratorButton.onClick = [this] { showNumeratorMenu(); };
    numeratorButton.setTooltip ("Beats per bar (1 to 32). Click to choose.");
    numeratorButton.setDescription ("Time signature: beats per bar");
    denominatorButton.getText = [this] { return juce::String (callbacks.getDenominator ? callbacks.getDenominator() : 4); };
    denominatorButton.onClick = [this] { showDenominatorMenu(); };
    denominatorButton.setTooltip ("The note value of a beat (4 = a quarter note). Click to choose.");
    denominatorButton.setDescription ("Time signature: the note value of a beat");
    signatureLabel.setFont (UltraGateLookAndFeel::labelFont());
    signatureLabel.setJustificationType (juce::Justification::centredLeft);
    signatureLabel.setText ("TIME SIGNATURE", juce::dontSendNotification);
    adopt (transportTab, signatureLabel);
    adopt (transportTab, numeratorButton);
    adopt (transportTab, denominatorButton);
    items.push_back ({ transportTab, 30, 8, [this] (juce::Rectangle<int> r)
                       {
                           signatureLabel.setBounds (r.removeFromLeft (kLabelWidth));
                           numeratorButton.setBounds (r.removeFromLeft (64).withHeight (26));
                           r.removeFromLeft (4);
                           r.removeFromLeft (12);   // the slash, drawn in paint()
                           denominatorButton.setBounds (r.removeFromLeft (64).withHeight (26));
                       } });
}

void SettingsPage::buildTapRow()
{
    tapSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    tapSlider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    tapSlider.setRange (static_cast<double> (Settings::kMinTapTaps), static_cast<double> (Settings::kMaxTapTaps), 1.0);
    tapSlider.setDoubleClickReturnValue (true, static_cast<double> (Settings::kDefaultTapTaps));
    tapSlider.setWantsKeyboardFocus (true);
    tapSlider.setColour (juce::Slider::trackColourId, ug::theme::accent);
    tapSlider.setColour (juce::Slider::backgroundColourId, ug::theme::cellOff);
    tapSlider.step = 1.0;
    tapSlider.fineStep = 1.0;
    tapSlider.pageStep = 2.0;
    tapSlider.setTitle ("Taps averaged");
    tapSlider.setDescription ("How many taps the tap tempo averages");
    tapSlider.setTooltip ("How many taps the TAP button averages (more is steadier, fewer follows you faster). "
                          "Double-click to reset to " + juce::String (Settings::kDefaultTapTaps) + ".");
    tapSlider.setValue (callbacks.getTapTaps ? callbacks.getTapTaps() : Settings::kDefaultTapTaps, juce::dontSendNotification);
    tapSlider.onValueChange = [this]
    {
        if (callbacks.setTapTaps)
            callbacks.setTapTaps (juce::roundToInt (tapSlider.getValue()));
        updateTapLabel();
    };
    tapLabel.setFont (UltraGateLookAndFeel::labelFont());
    tapLabel.setJustificationType (juce::Justification::centredLeft);
    adopt (transportTab, tapLabel);
    adopt (transportTab, tapSlider);
    items.push_back ({ transportTab, 28, 8, [this] (juce::Rectangle<int> r)
                       {
                           tapLabel.setBounds (r.removeFromLeft (kLabelWidth));
                           tapSlider.setBounds (r.removeFromLeft (200));
                       } });
    updateTapLabel();

    addNote (transportTab, "TAP in the footer sets the tempo from the average of this many taps. A pause of more than two seconds starts again. "
                           "The tempo and the time signature are the ones the footer's transport shows, and the Standalone always starts stopped.", 54);
}

void SettingsPage::buildMetersTab()
{
    addHeading (metersTab, kPerUser);

    if (callbacks.createMetersView)
    {
        metersView = callbacks.createMetersView();
        adopt (metersTab, *metersView);
        items.push_back ({ metersTab, 10000, 6, [this] (juce::Rectangle<int> r) { metersView->setBounds (r); } });   // all the room that is left
    }
}

void SettingsPage::buildHelpTab()
{
    {
        auto& heading = makeLabel (helpTab, "KEYBOARD AND MOUSE", ug::theme::textSecondary, 10.5f, true);
        items.push_back ({ helpTab, 20, 0, [&heading] (juce::Rectangle<int> r) { heading.setBounds (r); } });

        auto& body = makeLabel (helpTab,
                                "Tab moves between controls. Space or Enter presses a button.\n"
                                "Arrow keys adjust a knob (Shift: fine, Home: default) or move around the step grid, where Space toggles a cell.\n"
                                "Drag a knob to change it; Ctrl+click resets it; double-click to type a value.\n"
                                "Ctrl+Z undoes and Ctrl+Y redoes. Ctrl+S saves the loaded preset.\n"
                                "Escape closes a panel; so does a click outside it.\n"
                                "F1 opens the guide at the page for the control under the mouse.",
                                ug::theme::textSecondary, 11.0f, false);
        items.push_back ({ helpTab, 96, 6, [&body] (juce::Rectangle<int> r) { body.setBounds (r); } });
    }
    adopt (helpTab, helpButton);
    items.push_back ({ helpTab, 34, 8, [this] (juce::Rectangle<int> r) { helpButton.setBounds (r.removeFromLeft (kButtonWidth).withHeight (26)); } });
    addNote (helpTab, "The guide explains every part of the window in the order you meet it, with a contents list. Press F1 over a control to open it at that page.", 30);

    adopt (helpTab, tutorialButton);
    items.push_back ({ helpTab, 34, 8, [this] (juce::Rectangle<int> r) { tutorialButton.setBounds (r.removeFromLeft (kButtonWidth).withHeight (26)); } });
    addNote (helpTab, "The tutorial is ten short lessons to follow with the plug-in open: a rhythm, patterns, effects, presets, macros, the morph pad and the dice.", 30);

    {
        auto& heading = makeLabel (helpTab, "DEBUG REPORT", ug::theme::textSecondary, 10.5f, true);
        items.push_back ({ helpTab, 20, 14, [&heading] (juce::Rectangle<int> r) { heading.setBounds (r); } });
    }
    adopt (helpTab, reportButton);
    items.push_back ({ helpTab, 34, 6, [this] (juce::Rectangle<int> r) { reportButton.setBounds (r.removeFromLeft (kButtonWidth).withHeight (26)); } });
    addNote (helpTab, "Saves two files you choose the name of: a JSON file and a formatted HTML page that describe this plug-in as it is now (the loaded preset and what "
                      "differs from it, every setting, the macros, the morph and the animator, the options and the undo history). Use it for bug reports. "
                      "It holds no license key, user name or file path, so it can be shared. To report a problem, attach both files to an issue on the project's page (ABOUT tab).", 58);
}

void SettingsPage::buildAboutTab()
{
    {
        auto& title = makeLabel (aboutTab, juce::String ("UltraGate ") + JucePlugin_VersionString, ug::theme::textPrimary, 13.0f, true);
        items.push_back ({ aboutTab, 22, 0, [&title] (juce::Rectangle<int> r) { title.setBounds (r); } });

        auto& body = makeLabel (aboutTab,
                                "A rhythmic gate of up to 32 steps with tie support, four switchable patterns, any tempo and time signature, "
                                "and two parallel effect channels (delay, filter, chorus / flanger / phaser, EQ and drive). It can also make new "
                                "sounds: the Randomizer varies a sound, and GENERATE BANK writes a numbered series of variations as presets.\n\n"
                                "The window size and the PER USER settings are remembered; drive oversampling and the soft clip are saved with the session.\n\n"
                                "Presets and banks are kept in %APPDATA%\\UltraGate\\Presets (the FOLDER button in the preset browser opens it), "
                                "and the user settings in %APPDATA%\\UltraGate\\settings.xml.\n\n"
                                "Formats: VST3 and Standalone.\n\n"
                                "Free software under the GNU Affero General Public License, version 3 or later. Copyright (C) 2026 Jared Mathes. "
                                "The presets were made with the Randomizer and GENERATE BANK. The licence, the third-party notices and the full source code are in the project's repository.",
                                ug::theme::textSecondary, 11.0f, false);
        items.push_back ({ aboutTab, 200, 6, [&body] (juce::Rectangle<int> r) { body.setBounds (r); } });
    }

    adopt (aboutTab, projectButton);
    items.push_back ({ aboutTab, 34, 8, [this] (juce::Rectangle<int> r) { projectButton.setBounds (r.removeFromLeft (kButtonWidth).withHeight (26)); } });
    addNote (aboutTab, juce::String (ug::project::kRepositoryUrl) + "\n"
                       "UltraGate itself makes no network requests. This button opens the page in your web browser, only when you click it.", 44);
}

SettingsPage::~SettingsPage()
{
    // make sure the glide time is saved, however it was changed (double-click reset, keyboard, drag)
    if (callbacks.setGlideMs)
        callbacks.setGlideMs (juce::roundToInt (glideSlider.getValue()), true);
}

void SettingsPage::showTab (int tab)
{
    tab = juce::jlimit (0, numTabs - 1, tab);
    const bool changed = tab != currentTab;
    currentTab = tab;

    for (auto& [owner, component] : members)
        component->setVisible (owner == currentTab);

    for (auto& b : tabButtons)
        b.refresh();

    resized();
    repaint();

    if (changed && callbacks.tabChanged)
        callbacks.tabChanged (currentTab);
}

void SettingsPage::resized()
{
    auto area = getLocalBounds();

    const int gap = 4;
    const int tabWidth = (area.getWidth() - gap * (numTabs - 1)) / numTabs;
    auto tabRow = area.removeFromTop (kTabHeight);
    for (auto& b : tabButtons)
    {
        b.setBounds (tabRow.removeFromLeft (tabWidth));
        tabRow.removeFromLeft (gap);
    }

    area.removeFromTop (16);

    for (const auto& item : items)
    {
        if (item.tab != currentTab)
            continue;

        area.removeFromTop (item.gapBefore);
        item.place (area.removeFromTop (item.height));
    }
}

void SettingsPage::paint (juce::Graphics& g)
{
    if (currentTab != transportTab || ! numeratorButton.isVisible())
        return;

    g.setColour (ug::theme::textPrimary);
    g.setFont (UltraGateLookAndFeel::uiFont (13.0f, true));
    g.drawText ("/", numeratorButton.getRight(), numeratorButton.getY(), 20, numeratorButton.getHeight(), juce::Justification::centred, false);
}

void SettingsPage::updateGlideLabel()
{
    glideLabel.setText ("GLIDE TIME   " + glideSlider.getTextFromValue (glideSlider.getValue()), juce::dontSendNotification);
    glideLabel.setColour (juce::Label::textColourId, glideEnabled ? ug::theme::textSecondary : ug::theme::textDim);
}

void SettingsPage::updateTempoLabel()
{
    tempoLabel.setColour (juce::Label::textColourId, standalone ? ug::theme::textSecondary : ug::theme::textDim);
    bpmLabel.setColour (juce::Label::textColourId, standalone ? ug::theme::textSecondary : ug::theme::textDim);

    if (! tempoField.hasKeyboardFocus (false))   // not while it is being typed in
        tempoField.setText (juce::String (tempoSlider.getValue(), 1), false);
}

void SettingsPage::commitTempoText()
{
    const auto text = tempoField.getText();

    if (text.containsAnyOf ("0123456789"))
    {
        const double typed = text.retainCharacters ("0123456789.,").replaceCharacter (',', '.').getDoubleValue();
        tempoSlider.setValue (juce::jlimit (kMinTempo, kMaxTempo, std::round (typed * 10.0) / 10.0), juce::sendNotificationSync);
    }

    tempoField.setText (juce::String (tempoSlider.getValue(), 1), false);   // shows what was kept (limited to the range)
}

void SettingsPage::nudgeTempo (double delta)
{
    if (standalone)
        tempoSlider.setValue (tempoSlider.getValue() + delta, juce::sendNotificationSync);
}

void SettingsPage::updateTapLabel()
{
    tapLabel.setText ("TAPS AVERAGED   " + juce::String (juce::roundToInt (tapSlider.getValue())), juce::dontSendNotification);
    tapLabel.setColour (juce::Label::textColourId, standalone ? ug::theme::textSecondary : ug::theme::textDim);
}

void SettingsPage::updateTransportEnabled()
{
    standalone = ! callbacks.isStandalone || callbacks.isStandalone();

    for (auto* c : std::initializer_list<juce::Component*> { &tempoSlider, &tempoField, &tempoDownButton, &tempoUpButton, &tapSlider, &numeratorButton, &denominatorButton })
        c->setEnabled (standalone);

    standaloneNote.setText (standalone ? "The Standalone has a transport of its own. These are its tempo, time signature and tap tempo."
                                       : "A host sends its own tempo and time signature, so the tempo and the time signature below are only used by the Standalone. "
                                         "The tap tempo is not used in a host either.",
                            juce::dontSendNotification);
    updateTempoLabel();
    updateTapLabel();
}

void SettingsPage::showNumeratorMenu()
{
    if (! standalone)
        return;

    juce::PopupMenu menu;
    const int current = callbacks.getNumerator ? callbacks.getNumerator() : 4;
    for (int n = 1; n <= kMaxNumerator; ++n)
        menu.addItem (n, juce::String (n) + (n == 1 ? " beat per bar" : " beats per bar"), true, n == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&numeratorButton).withMinimumNumColumns (4),
                        [safe = juce::Component::SafePointer<SettingsPage> (this)] (int choice)
    {
        if (safe != nullptr && choice > 0 && safe->callbacks.setSignature)
        {
            safe->callbacks.setSignature (choice, safe->callbacks.getDenominator ? safe->callbacks.getDenominator() : 4);
            safe->numeratorButton.refresh();
            safe->denominatorButton.refresh();
        }
    });
}

void SettingsPage::showDenominatorMenu()
{
    if (! standalone)
        return;

    juce::PopupMenu menu;
    const int current = callbacks.getDenominator ? callbacks.getDenominator() : 4;
    for (int d = 1; d <= kMaxDenominator; d *= 2)
        menu.addItem (d, "1/" + juce::String (d) + " note per beat", true, d == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&denominatorButton),
                        [safe = juce::Component::SafePointer<SettingsPage> (this)] (int choice)
    {
        if (safe != nullptr && choice > 0 && safe->callbacks.setSignature)
        {
            safe->callbacks.setSignature (safe->callbacks.getNumerator ? safe->callbacks.getNumerator() : 4, choice);
            safe->numeratorButton.refresh();
            safe->denominatorButton.refresh();
        }
    });
}

void SettingsPage::timerCallback()
{
    for (auto* b : { &contrastButton, &smoothButton, &restartButton, &keepButton, &dividersButton, &oversampleButton, &softClipButton,
                     &numeratorButton, &denominatorButton })
        b->refresh();

    // the glide time only matters while smoothing is on
    const bool smoothing = callbacks.isSmoothing && callbacks.isSmoothing();
    if (smoothing != glideEnabled)
    {
        glideEnabled = smoothing;
        glideSlider.setEnabled (smoothing);
        updateGlideLabel();
    }

    const bool nowStandalone = ! callbacks.isStandalone || callbacks.isStandalone();
    if (nowStandalone != standalone)
        updateTransportEnabled();

    // the footer's transport (or a tap) may have changed the tempo
    if (standalone && callbacks.getTempo && ! tempoSlider.isMouseButtonDown() && ! tempoSlider.hasKeyboardFocus (false) && ! tempoField.hasKeyboardFocus (false)
        && std::abs (callbacks.getTempo() - tempoSlider.getValue()) > 0.05)
    {
        tempoSlider.setValue (callbacks.getTempo(), juce::dontSendNotification);
        updateTempoLabel();
    }
}
} // namespace ug
// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- tooltip: every pixel of the window is painted (no unpainted rounded-corner areas) ---------------------------------
void testTooltipPainting (const TestEnv&)
{
    UltraGateLookAndFeel laf;
    juce::Image image (juce::Image::ARGB, 120, 24, true);   // starts fully transparent
    {
        juce::Graphics g (image);
        laf.drawTooltip (g, "Gate Gain: 4.1 dB", 120, 24);
    }

    bool allOpaque = true;
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 120; ++x)
            allOpaque = allOpaque && image.getPixelAt (x, y).getAlpha() == 255;
    CHECK (allOpaque);

    const juce::Rectangle<int> area (0, 0, 800, 600);
    const auto nearEdge = laf.getTooltipBounds ("Gate Gain: 4.1 dB", { 790, 590 }, area);
    CHECK (area.contains (nearEdge) && nearEdge.getWidth() > 16 && nearEdge.getHeight() > 8);
}

// ---- knob interactions: reset to default and dynamic tooltip ------------------------------------------------------
void testKnobInteractions (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    auto* parameter = proc.apvts.getParameter (ug::paramId (ug::idx::gateGain));
    ug::LabeledKnob knob (*parameter, "GAIN", "Gate Gain", ug::theme::cyan);

    setParam (proc, ug::idx::gateGain, 0.3f);
    CHECK (knob.getTooltipText().startsWith ("Gate Gain: "));
    CHECK (knob.getTooltipText().endsWith (parameter->getCurrentValueAsText()));

    knob.resetToDefault();
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - ug::defaultValue (ug::idx::gateGain)) < 1.0e-5f);

    // keyboard: arrows change the value by 1% (Shift 0.1%) as undoable edits, Home resets
    auto& slider = static_cast<ug::KnobSlider&> (knob.getSlider());
    proc.undoHistory.clear();
    const float before = getParam (proc, ug::idx::gateGain);
    CHECK (slider.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - (before + 0.01f)) < 1.0e-4f);
    CHECK (slider.keyPressed (juce::KeyPress (juce::KeyPress::downKey, juce::ModifierKeys::shiftModifier, 0)));
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - (before + 0.009f)) < 1.0e-4f);
    CHECK (proc.undoHistory.undo() && ! proc.undoHistory.canUndo());   // the two quick key presses are one step
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - before) < 1.0e-4f);
    CHECK (! slider.keyPressed (juce::KeyPress ('q')));   // other keys are left to the editor
    setParam (proc, ug::idx::gateGain, 0.3f);
    CHECK (slider.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)));
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - ug::defaultValue (ug::idx::gateGain)) < 1.0e-5f);

    // the dial has no number: the label under it shows the value while the name is pointed at (or the dial is dragged), the set value, and the name again afterwards
    {
        knob.setSize (60, 70);
        const auto eventOn = [] (juce::Component& on, juce::Point<int> p)
        {
            const auto position = p.toFloat();
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), position, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &on, &on,
                                     juce::Time::getCurrentTime(), position, juce::Time::getCurrentTime(), 1, false);
        };

        CHECK (static_cast<bool> (slider.getProperties().getWithDefault ("noReadout", false)));
        setParam (proc, ug::idx::gateGain, 0.3f);
        const auto valueText = ug::formatParameterValueShort (ug::idx::gateGain, getParam (proc, ug::idx::gateGain));
        CHECK (valueText.isNotEmpty() && valueText != "GAIN");
        CHECK (knob.getLabelText() == "GAIN" && ! knob.isShowingValue() && knob.getLabelArea().getBottom() == 70 && knob.getLabelArea().getHeight() == 13);

        knob.mouseMove (eventOn (knob, { 30, 65 }));   // on the label
        CHECK (knob.isShowingValue() && knob.getLabelText() == valueText);
        setParam (proc, ug::idx::gateGain, 0.6f);
        CHECK (knob.getLabelText() == ug::formatParameterValueShort (ug::idx::gateGain, getParam (proc, ug::idx::gateGain)) && knob.getLabelText() != valueText);
        knob.mouseMove (eventOn (slider, { 10, 10 }));   // on the dial
        CHECK (! knob.isShowingValue() && knob.getLabelText() == "GAIN");
        knob.mouseMove (eventOn (knob, { 30, 65 }));
        knob.mouseExit (eventOn (knob, { 30, 80 }));     // off the knob
        CHECK (! knob.isShowingValue() && knob.getLabelText() == "GAIN");

        slider.onDragStart();   // while the dial is dragged
        CHECK (knob.isShowingValue() && knob.getLabelText() == ug::formatParameterValueShort (ug::idx::gateGain, getParam (proc, ug::idx::gateGain)));
        slider.onDragEnd();
        CHECK (! knob.isShowingValue() && knob.getLabelText() == "GAIN");

        // a knob that a macro drives shows the value that is set (the live one is the dot on the ring)
        ug::LabeledKnob::MacroInfo driven;
        driven.macro = 2;
        driven.amount = 0.4f;
        driven.effective = 0.9f;
        knob.setMacroInfo (driven);
        knob.mouseMove (eventOn (knob, { 30, 65 }));
        CHECK (knob.getLabelText() == ug::formatParameterValueShort (ug::idx::gateGain, getParam (proc, ug::idx::gateGain)));
        knob.mouseExit (eventOn (knob, { 30, 80 }));
        knob.setMacroInfo ({});
    }
}

// ---- undo: quick edits of one setting are one step, and a preview says what an entry would change -------------------------
void testQuickEditUndo (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    auto& history = proc.undoHistory;
    uint32_t clock = 1000;
    history.setClock ([&clock] { return clock; });
    history.clear();

    const auto gesture = [&proc] (int index, float value)
    {
        auto* parameter = proc.apvts.getParameter (ug::paramId (index));
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (value);
        parameter->endChangeGesture();
    };
    const auto text = [&proc] (int index, float value) { return proc.apvts.getParameter (ug::paramId (index))->getText (value, 0); };

    // quick edits of one setting merge, and the step is named after the whole change
    setParam (proc, ug::idx::gateGain, 0.2f);
    gesture (ug::idx::gateGain, 0.3f);
    clock += 100;
    gesture (ug::idx::gateGain, 0.4f);
    clock += 100;
    gesture (ug::idx::gateGain, 0.5f);
    CHECK (history.getUndoNames().size() == 1);
    CHECK (history.getUndoNames()[0] == ug::describeParameterChange (ug::idx::gateGain, 0.2f, 0.5f, text));
    CHECK (history.undo() && std::abs (getParam (proc, ug::idx::gateGain) - 0.2f) < 1.0e-4f && ! history.canUndo());
    CHECK (history.redo() && std::abs (getParam (proc, ug::idx::gateGain) - 0.5f) < 1.0e-4f);

    // not merged: after a pause, after another setting, after an undo, with merging off, and cells of the grid
    history.clear();
    gesture (ug::idx::gateGain, 0.6f);
    clock += 2000;
    gesture (ug::idx::gateGain, 0.7f);
    CHECK (history.getUndoNames().size() == 2);
    clock += 50;
    gesture (ug::idx::attack, 0.3f);
    gesture (ug::idx::gateGain, 0.8f);
    CHECK (history.getUndoNames().size() == 4);

    CHECK (history.undo());
    clock += 50;
    gesture (ug::idx::gateGain, 0.1f);
    CHECK (! history.canRedo() && history.getUndoNames().size() == 4);   // a new step, and the undone one is gone

    history.setMergeWindowMs (0);
    history.clear();
    setParam (proc, ug::idx::decay, 0.9f);
    gesture (ug::idx::decay, 0.3f);
    gesture (ug::idx::decay, 0.4f);
    CHECK (history.getUndoNames().size() == 2);
    history.setMergeWindowMs (ug::UndoHistory::kDefaultMergeWindowMs);

    history.clear();
    setParam (proc, ug::idx::patternStep (1, 3), 0.0f);
    gesture (ug::idx::patternStep (1, 3), 1.0f);
    gesture (ug::idx::patternStep (1, 3), 0.0f);
    CHECK (history.getUndoNames().size() == 2);                                              // cells are never merged

    history.clear();
    {
        ug::ScopedUndoGroup group (history, "Group");
        gesture (ug::idx::shuffle, 0.2f);
        gesture (ug::idx::shuffle, 0.4f);
    }
    clock += 50;
    gesture (ug::idx::shuffle, 0.6f);
    CHECK (history.getUndoNames().size() == 2 && history.getUndoNames()[1] == "Group");   // a group's step is never joined

    // preview: the net change of the nearest steps, without doing anything
    history.clear();
    setParam (proc, ug::idx::gateGain, 0.2f);
    setParam (proc, ug::idx::attack, 0.1f);
    clock += 5000;
    gesture (ug::idx::gateGain, 0.5f);
    clock += 5000;
    gesture (ug::idx::attack, 0.4f);
    clock += 5000;
    gesture (ug::idx::gateGain, 0.8f);

    auto preview = history.preview (true, 1);
    CHECK (preview.steps == 1 && preview.changes.size() == 1 && preview.changes[0].index == ug::idx::gateGain);
    CHECK (std::abs (preview.changes[0].from - 0.8f) < 1.0e-4f && std::abs (preview.changes[0].to - 0.5f) < 1.0e-4f);
    preview = history.preview (true, 3);
    CHECK (preview.steps == 3 && preview.changes.size() == 2);
    CHECK (std::abs (getParam (proc, ug::idx::gateGain) - 0.8f) < 1.0e-4f);              // nothing was changed by looking
    CHECK (history.preview (true, 99).steps == 3 && history.preview (false, 1).steps == 0);

    const auto lines = ug::describePreview (preview, true, 3, text);
    CHECK (lines[0] == "Undo 3 steps:" && lines.size() == 3 && lines.joinIntoString ("|").contains ("Gate Gain: "));

    CHECK (history.undoSteps (1) == 1);
    preview = history.preview (false, 1);                                                    // and the way back
    CHECK (preview.steps == 1 && preview.changes.size() == 1 && std::abs (preview.changes[0].to - 0.8f) < 1.0e-4f);
    CHECK (ug::describePreview (preview, false, 1, text)[0] == "Redo 1 step:");

    // steps that cancel each other out
    history.clear();
    const float original = getParam (proc, ug::idx::decay);
    clock += 5000;
    gesture (ug::idx::decay, original > 0.5f ? 0.1f : 0.9f);
    clock += 5000;
    gesture (ug::idx::decay, original);
    preview = history.preview (true, 2);
    CHECK (preview.steps == 2 && preview.changes.empty());
    CHECK (ug::describePreview (preview, true, 2, text)[1].startsWith ("No change"));

    // cells of a pattern that is not selected, and a preset load
    history.clear();
    setParam (proc, ug::idx::patternStep (2, 3), 0.0f);
    gesture (ug::idx::patternStep (2, 3), 1.0f);
    gesture (ug::idx::patternTie (4, 7), 1.0f);
    preview = history.preview (true, 2);
    CHECK (preview.changes.size() == 2);
    CHECK (preview.changes[0].pattern == 2 && preview.changes[0].index == 3 && preview.changes[0].from > 0.5f && preview.changes[0].to < 0.5f);   // step 3 of pattern 2...
    CHECK (preview.changes[1].pattern == 4 && preview.changes[1].index == ug::kMaxSteps + 7);                                                  // ...and a tie counts after the steps
    preview = history.preview (true, 1);
    CHECK (preview.changes.size() == 1 && preview.changes[0].pattern == 4 && ug::describePreview (preview, true, 1, text)[1] == "Pattern 4: Tie 7 off");
    CHECK (ug::describePreview (history.preview (true, 2), true, 2, text).joinIntoString ("|").contains ("Pattern 2: Step 3 off"));

    ug::UndoHistory::Values vBefore {}, vAfter {};
    for (int i = 0; i < ug::kNumParams; ++i)
        vBefore[static_cast<size_t> (i)] = vAfter[static_cast<size_t> (i)] = getParam (proc, i);
    vBefore[static_cast<size_t> (ug::idx::gateGain)] = 0.1f;
    history.recordBulkChange ("Load preset", vBefore, {}, vAfter, { "Bank", "Preset", "id" });
    preview = history.preview (true, 1);
    CHECK (preview.presetChanges && ! preview.preset.isValid());
    CHECK (ug::describePreview (preview, true, 1, text).contains ("Preset: Init"));
    CHECK (preview.changes.size() == 1 && preview.changes[0].index == ug::idx::gateGain);   // what differs from the loaded settings

    // a long list is cut, and the log follows when the history is cleared
    ug::UndoHistory::Preview many;
    many.steps = 1;
    for (int i = 0; i < 12; ++i)
        many.changes.push_back ({ ug::idx::chain (0, i % 4), 0, 0.1f, 0.2f });
    const auto cut = ug::describePreview (many, true, 1, text, 7);
    CHECK (cut.size() == 7 && cut[6].startsWith ("...and "));

    history.clear();
    CHECK (history.preview (true, 5).steps == 0 && history.preview (false, 5).steps == 0);
    history.setClock ({});
}

// ---- keyboard and accessibility of buttons and the step grid -------------------------------------------------------
void testKeyboardAndAccessibility (const TestEnv&)
{
    int clicks = 0;
    bool lit = true;
    ug::StateButton button;
    button.accessibleToggle = true;
    button.isLit = [&] { return lit; };
    button.getText = [] { return juce::String ("SYNC"); };
    button.onClick = [&] { ++clicks; };
    button.refresh();

    CHECK (button.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (button.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (clicks == 2);
    CHECK (! button.keyPressed (juce::KeyPress ('x')));

    // Accessibility handlers are only created for components that have a native window, so use a hidden one.
    button.setSize (60, 24);
    button.addToDesktop (0);

    if (auto* handler = button.getAccessibilityHandler())
    {
        CHECK (handler->getTitle() == "SYNC");
        CHECK (handler->getCurrentState().isCheckable() && handler->getCurrentState().isChecked());
        CHECK (handler->getActions().invoke (juce::AccessibilityActionType::press));
        CHECK (clicks == 3);
        lit = false;
        button.refresh();
        CHECK (! handler->getCurrentState().isChecked());
    }
    else
    {
        CHECK (false);   // the button must provide an accessibility handler
    }
    button.removeFromDesktop();

    UltraGateAudioProcessor proc;
    std::atomic<int> shownStep { 0 };
    ug::StepGridComponent grid (proc.apvts, shownStep, proc.undoHistory);
    const auto stepOn = [&] (int n) { return getParam (proc, ug::idx::patternStep (1, n)) > 0.5f; };
    const auto tieOn  = [&] (int n) { return getParam (proc, ug::idx::patternTie (1, n)) > 0.5f; };

    CHECK (stepOn (2));                                                            // program 1 defaults
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)));           // cursor to step 2
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));           // toggle it off
    CHECK (! stepOn (2));
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::upKey)));              // tie row
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
    CHECK (tieOn (2));
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::deleteKey)));          // erase it again
    CHECK (! tieOn (2));
    CHECK (! grid.keyPressed (juce::KeyPress ('z', juce::ModifierKeys::ctrlModifier, 0)));   // left to the editor

    // every cell is exposed to screen readers: first child is "Step 1", second "Tie 1"
    auto* firstCell = grid.getChildComponent (0);
    CHECK (firstCell != nullptr && firstCell->getTitle() == "Step 1");
    CHECK (grid.getChildComponent (1) != nullptr && grid.getChildComponent (1)->getTitle() == "Tie 1");
    if (firstCell != nullptr)
    {
        grid.addToDesktop (0);

        if (auto* handler = firstCell->getAccessibilityHandler())
        {
            CHECK (handler->getCurrentState().isChecked());                        // step 1 is on
            CHECK (handler->getActions().invoke (juce::AccessibilityActionType::press));
            CHECK (! stepOn (1));
        }
        else
        {
            CHECK (false);
        }

        grid.removeFromDesktop();
    }
}

// ---- theme, settings and editor size -----------------------------------------------------------------------------------
void testThemeSettingsEditorSize (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("ultragate_settings_check_" + uniqueSuffix() + ".xml");
    ug::Settings::setFileOverride (file);
    CHECK (! ug::Settings::highContrast());
    ug::Settings::setHighContrast (true);
    ug::Settings::setFileOverride (file);                 // forget the cache: must be read back from the file
    CHECK (ug::Settings::highContrast());
    file.deleteFile();
    ug::Settings::setFileOverride (settingsFile);

    const auto standardBackground = ug::theme::background;
    ug::theme::applyPalette (true);
    CHECK (ug::theme::isHighContrast() && ug::theme::background == juce::Colour (0xff000000));
    ug::theme::applyPalette (false);
    CHECK (! ug::theme::isHighContrast() && ug::theme::background == standardBackground);

    const auto defaultSize = UltraGateAudioProcessorEditor::sanitisedSize (0, 0);
    CHECK (defaultSize.x == UltraGateAudioProcessorEditor::kDesignWidth
           && defaultSize.y == UltraGateAudioProcessorEditor::kDesignHeight);
    const auto huge = UltraGateAudioProcessorEditor::sanitisedSize (9000, 50);
    CHECK (huge.x == UltraGateAudioProcessorEditor::kDesignWidth * 2);
    CHECK (UltraGateAudioProcessorEditor::sanitisedSize (1000, 1).x == 1000);
    CHECK (UltraGateAudioProcessorEditor::sanitisedSize (100, 100).x == UltraGateAudioProcessorEditor::kDesignWidth * 3 / 4);

    // the editor size is saved with the state and restored when the editor opens again
    UltraGateAudioProcessor a;
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor (a.createEditor());
        editor->setSize (1000, 746);
    }
    CHECK (a.editorWidth.load() == 1000);

    juce::MemoryBlock state;
    a.getStateInformation (state);
    UltraGateAudioProcessor b;
    b.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
    CHECK (b.editorWidth.load() == 1000);
    std::unique_ptr<juce::AudioProcessorEditor> restored (b.createEditor());
    CHECK (restored->getWidth() == 1000);
}

} // namespace

void runEditorTests (const TestEnv& env)
{
    testTooltipPainting (env);
    testKnobInteractions (env);
    testQuickEditUndo (env);
    testKeyboardAndAccessibility (env);
    testThemeSettingsEditorSize (env);
}
} // namespace ugtest

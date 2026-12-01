// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "PluginEditor.h"

#include <vector>

#include "LevelMeter.h"
#include "MacroStrip.h"
#include "HelpPresenter.h"
#include "HelpViewer.h"
#include "EditorParts.h"
#include "HistoryMenu.h"
#include "LibraryFiles.h"
#include "MacroAssigner.h"
#include "Macros.h"
#include "MorphPage.h"
#include "MainLayout.h"
#include "MetersPage.h"
#include "ParamControls.h"
#include "ParameterSpec.h"
#include "PluginProcessor.h"
#include "PresetLibrary.h"
#include "PresetsPage.h"
#include "RandomizerPage.h"
#include "PanelForms.h"
#include "ProjectInfo.h"
#include "GenerateBank.h"
#include "SavePresetPage.h"
#include "SettingsPage.h"
#include "Settings.h"
#include "SidePanel.h"
#include "StepGridComponent.h"
#include "TimingStrip.h"
#include "TransportBar.h"

namespace
{
using ug::theme::amber;
using ug::theme::cyan;
using ug::theme::accentSoft;
using ug::theme::notice;
using ug::HistoryEntry;
using ug::HistoryPreview;
using ug::HistoryWatcher;
using ug::LegacyBadge;
using ug::MotionTimer;

// All geometry of the main page lives in MainLayout.h (bands, columns and slots in the 802 x 620 design coordinates); the
// toolbar is laid out with a FlexBox (see layoutToolbar), so adding a control to it does not mean moving the others by hand.
namespace layout = ug::layout;
namespace panels = ug::panels;
using layout::kToolbarY;
using layout::kToolbarHeight;
using layout::kToolbarWidth;
using layout::kPresetButtonWidth;
using layout::kLogoX;
using layout::kPanelTop;
using layout::kPanelBottom;
using layout::kPresetsPanelWidth;
using layout::kSettingsPanelWidth;
using layout::kRandomizerPanelWidth;
} // namespace

// ===========================================================================
// Content: every widget, laid out in 802 x 620 design coordinates
// ===========================================================================
class UltraGateAudioProcessorEditor::Content : public juce::Component,
                                               public juce::DragAndDropContainer   // the preset browser drags rows
{
public:
    Content (UltraGateAudioProcessor& p, std::function<void (bool)> requestTheme)
        : proc (p),
          apvts (p.apvts),
          setTheme (std::move (requestTheme)),
          stepGrid (p.apvts, p.currentStep, p.undoHistory, &shownSteps),
          patternPreview (p.apvts, &p.getLivePattern(), &shownSteps),
          meters (p.inputMeter, p.outputMeter)
    {
        buildHeader();

        legacyBadge = std::make_unique<LegacyBadge>();
        addChildComponent (*legacyBadge);
        legacyBadge->setVisible (proc.isActivePresetLegacy());
        buildSequencerRow();
        buildChain (0);
        buildChain (1);
        buildMacroStrip();

        // The status line lives in the footer, between the version text and the meters.
        statusLabel.setFont (UltraGateLookAndFeel::labelFont());
        statusLabel.setColour (juce::Label::textColourId, ug::theme::textPrimary);
        statusLabel.setJustificationType (juce::Justification::centredLeft);
        statusLabel.setBounds (layout::footerStatus());
        setStatus ({});
        addAndMakeVisible (statusLabel);

        addAndMakeVisible (stepGrid);
        stepGrid.setTooltip ("Click or drag to paint. Right-click erases. Shift+click fills every step of the pattern.");
        stepGrid.setBounds (layout::stepGridOrigin().x, layout::stepGridOrigin().y,
                            ug::StepGridComponent::kWidth, ug::StepGridComponent::kHeight);

        addAndMakeVisible (patternPreview);
        patternPreview.setBounds (layout::patternStripsOrigin().x, layout::patternStripsOrigin().y,
                                  ug::PatternPreviewComponent::kWidth, ug::PatternPreviewComponent::kHeight);
        patternPreview.onSelect = [this] (int n)
        {
            runUndoable ("Select pattern " + juce::String (n), [this, n] { selectPatternAction (n); });
        };

        // footer, right of the status line and clear of the window's resize corner
        addAndMakeVisible (meters);
        meters.setBounds (layout::footerMeters().x, layout::footerMeters().y,
                          ug::LevelMeterComponent::kWidth, ug::LevelMeterComponent::kHeight);
        meters.onOpenPanel = [this] { showSettingsTab (ug::SettingsPage::metersTab); };

        // the row above the footer: the Standalone transport, or the host's tempo and time signature
        transportBar = std::make_unique<ug::TransportBar> (proc, [this] (const juce::String& text) { flashStatus (text); });
        transportBar->setBounds (layout::transportBar());
        addAndMakeVisible (*transportBar);

        // the timing strip floats over the chains when it is open, so it goes in after them
        timingStrip = std::make_unique<ug::TimingStrip> (proc, [this]
        {
            return ! sidePanel.isOpen() && ! help.isOverlayVisible();
        });
        addAndMakeVisible (*timingStrip);
        shownSteps = proc.currentLayout().steps;
        stepGrid.refresh();
        patternPreview.refresh();

        addChildComponent (sidePanel);
        help.addToOwner();

        // a pattern of more than 16 steps has a second row of steps: the page is taller then
        setRows (ug::StepGridComponent::rowsFor (shownSteps.load()));
        rowsChanged = false;

        setSize (UltraGateAudioProcessorEditor::kDesignWidth, designHeight());
        help.fitToOwner();
    }

    void resized() override
    {
        help.fitToOwner();
        sidePanel.setBounds (0, kPanelTop, getWidth(), kPanelBottom + extra() - kPanelTop);
        layoutToolbar();
    }

    /** The grid has one row for a pattern of up to 16 steps and two rows above that; with two the page is taller. */
    int numRows() const noexcept { return rows; }
    int designHeight() const noexcept { return UltraGateAudioProcessorEditor::designHeightFor (rows); }

    /** True once after the number of rows changed: the window has to follow (see UltraGateAudioProcessorEditor::fitToContent). */
    bool takeRowsChanged() noexcept
    {
        const bool changed = rowsChanged;
        rowsChanged = false;
        return changed;
    }

    void refresh()
    {
        for (auto& b : buttons)
            b->refresh();

        // the pattern's length and the beats and bar it falls in, as the settings and the time signature say (the audio thread may be idle)
        {
            const auto layout = proc.currentLayout();
            const auto shown = proc.getTimingDisplay();
            shownSteps = layout.steps;
            stepGrid.setMarks (layout.stepQuarters, 4.0 / static_cast<double> (shown.denominator),
                               ug::barLengthInQuarters (shown.numerator, shown.denominator));

            const int wanted = ug::StepGridComponent::rowsFor (layout.steps);
            if (wanted != rows)
            {
                setRows (wanted);
                setSize (getWidth(), designHeight());
                rowsChanged = true;
            }
        }

        stepGrid.refresh();
        patternPreview.refresh();
        meters.refresh();
        transportBar->refresh();
        timingStrip->refresh();
        refreshMacros();

        // while the animator moves the puck the macro dials and the marks on the knobs follow at a smoother rate than this timer's
        motion.setRunning (proc.isAnimatorEnabled());

        if (legacyBadge->isVisible() != proc.isActivePresetLegacy())
            legacyBadge->setVisible (proc.isActivePresetLegacy());

        // a preset of the original format was loaded: say that it was converted, and how to keep the result
        {
            const auto legacyId = proc.isActivePresetLegacy() ? proc.getActivePreset().name + "/" + proc.getActivePreset().bank : juce::String();
            if (legacyId != lastLegacyNotice)
            {
                lastLegacyNotice = legacyId;
                if (legacyId.isNotEmpty())
                    flashStatus ("\"" + proc.getActivePreset().name + "\" is in the original format (converted when loaded). SAVE stores a copy in the new format.");
            }
        }

        if (statusTicks > 0 && --statusTicks == 0)
            setStatus ({});

        if (sidePanel.isOpen())
            if (auto* presets = dynamic_cast<ug::PresetsPage*> (sidePanel.getPage()))
                presets->refresh (false);   // the host may have changed the program

        const bool activated = proc.isActivated();
        if (activated != lastActivated)
        {
            lastActivated = activated;
            meters.setVisible (activated);        // the unlicensed notice uses the same footer space
            statusLabel.setVisible (activated);
            repaint (0, layout::kFooter.y + extra() - 4, getWidth(), 24);
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace ug::theme;
        g.fillAll (background);

        for (const auto& c : cards)
            UltraGateLookAndFeel::drawCard (g, c.bounds, c.title, c.accent);

        // toolbar bar behind the preset selector, undo / redo and settings buttons
        UltraGateLookAndFeel::drawCard (g, juce::Rectangle<float> (4.0f, static_cast<float> (kToolbarY), static_cast<float> (kToolbarWidth),
                                                                    static_cast<float> (kToolbarHeight)));

        // row captions
        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.5f, true));
        g.drawText ("PATTERN", layout::patternCaption(), juce::Justification::centredRight, false);
        g.drawText ("MODE",    layout::modeCaption(),    juce::Justification::centredRight, false);
        g.drawText ("ROUTE",   layout::routeCaption(),   juce::Justification::centredRight, false);

        // wordmark with a small gate glyph
        const float gx = static_cast<float> (kLogoX), gy = 12.0f;
        const float bars[4] = { 22.0f, 10.0f, 22.0f, 10.0f };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (i % 2 == 0 ? ug::theme::accent : ug::theme::accent.withAlpha (0.35f));
            g.fillRoundedRectangle (gx + static_cast<float> (i) * 8.0f, gy + 22.0f - bars[i], 5.0f, bars[i], 2.0f);
        }
        g.setFont (UltraGateLookAndFeel::uiFont (24.0f, true));
        g.setColour (textPrimary);
        g.drawText ("ULTRA", layout::logoWordUltra(), juce::Justification::centredRight, false);
        g.setColour (ug::theme::accent);
        g.drawText ("GATE", layout::logoWordGate(), juce::Justification::centredLeft, false);

        // footer
        g.setColour (textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (10.0f));
        juce::String footer = juce::String ("UltraGate ") + JucePlugin_VersionString;
        if (! proc.isActivated())
            footer << "   |   UNLICENSED - audio bypassed";
        g.drawText (footer, (proc.isActivated() ? layout::footerVersion() : layout::footerUnlicensedVersion()).translated (0, extra()),
                    juce::Justification::centredLeft, false);
        if (! proc.isActivated())
        {
            g.setColour (danger);
            g.drawText ("Place a valid license.key in %APPDATA%\\UltraGate", layout::footerLicenseNotice().translated (0, extra()),
                        juce::Justification::centredRight, false);
        }
    }

    /** SAVE (toolbar and Ctrl+S): updates the loaded preset, or opens SAVE AS when there is none to update. */
    void save() { forms.save(); }

    /** Escape: closes the timing panel if it is open. Returns true if it was. */
    bool closeTimingPanel() { return timingStrip != nullptr && timingStrip->closeIfOpen(); }
    /** Escape while a macro is armed: stops assigning (see stopAssigning). */
    bool cancelAssigning() { return assigner.stop(); }

private:
    struct CardInfo { juce::Rectangle<float> bounds; juce::String title; juce::Colour accent; };

    // --- parameter helpers (normalised value == raw value: every parameter is 0..1) ----------------
    juce::RangedAudioParameter* par (int i) const { return apvts.getParameter (ug::paramId (i)); }
    float val (int i) const { return par (i)->getValue(); }
    void set (int i, float v) const { ug::setParameterValue (par (i), v); }
    void toggle (int i) const { set (i, val (i) > 0.5f ? 0.0f : 1.0f); }

    ug::UndoHistory::Values captureValues() const
    {
        ug::UndoHistory::Values values {};
        for (int i = 0; i < ug::kNumParams; ++i)
            values[static_cast<size_t> (i)] = val (i);
        return values;
    }

    /** Names a button click for the undo list (see ug::describeChange); falls back to the button's description. */
    juce::String describeChange (const ug::UndoHistory::Values& before, const juce::String& fallback) const
    {
        return ug::describeChange (before, captureValues(),
                                   [this] (int index, float value) { return par (index)->getText (value, 0); },
                                   fallback);
    }

    void showHistoryMenu (bool isUndo, ug::StateButton& anchor)
    {
        const auto names = isUndo ? proc.undoHistory.getUndoNames() : proc.undoHistory.getRedoNames();
        if (names.isEmpty())
            return;

        // A box at the top says what the highlighted entry would change, before you pick it.
        juce::ReferenceCountedObjectPtr<HistoryPreview> previewBox (new HistoryPreview);
        std::vector<juce::ReferenceCountedObjectPtr<HistoryEntry>> entries;

        juce::PopupMenu menu;
        {
            juce::PopupMenu::Item item;
            item.setEnabled (false).setCustomComponent (previewBox.get());
            menu.addItem (std::move (item));
        }
        menu.addSeparator();

        for (int i = 0; i < names.size(); ++i)
        {
            juce::ReferenceCountedObjectPtr<HistoryEntry> entry (new HistoryEntry (names[i]));
            entries.push_back (entry);

            juce::PopupMenu::Item item (names[i]);
            item.setID (i + 1).setCustomComponent (entry.get());
            menu.addItem (std::move (item));
        }

        static constexpr int kClearHistory = 1000;
        menu.addSeparator();
        menu.addItem (kClearHistory, "Clear history");

        auto watcher = std::make_shared<HistoryWatcher> (std::move (entries),
            [safe = juce::Component::SafePointer<Content> (this), previewBox, isUndo] (int index)
            {
                if (safe == nullptr)
                    return;

                if (index < 0)
                {
                    previewBox->setLines ({ "Move over an entry, or use the arrow keys, to see what picking it changes." });
                    return;
                }

                const int steps = index + 1;
                const auto preview = safe->proc.undoHistory.preview (isUndo, steps);
                previewBox->setLines (ug::describePreview (preview, isUndo, steps,
                                                           [safe] (int parameter, float value) { return safe->par (parameter)->getText (value, 0); },
                                                           HistoryPreview::kLines));
            });
        watcher->start();

        // Picking the Nth entry steps back (or forward) N times, so the result equals pressing the button N times.
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor).withMinimumWidth (320),
                            [safe = juce::Component::SafePointer<Content> (this), isUndo, watcher] (int result)
                            {
                                watcher->stop();

                                if (safe == nullptr || result <= 0)
                                    return;

                                if (result == kClearHistory) safe->proc.undoHistory.clear();
                                else if (isUndo) safe->proc.undoHistory.undoSteps (result);
                                else             safe->proc.undoHistory.redoSteps (result);
                            });
    }

    void setStatus (const juce::String& text)
    {
        statusLabel.setText (text, juce::dontSendNotification);   // empty when nothing is being edited
    }

    /** Selecting a pattern also sets Pattern Mode back to Selected: what a PATTERN button and a click on a strip do. */
    void selectPatternAction (int n)
    {
        set (ug::idx::activePattern, 0.1f * static_cast<float> (n));
        set (ug::idx::patternMode, 0.0f);
    }

    /** Runs an action as one undo step named after what changed (see ug::describeChange); falls back to `fallback`. */
    void runUndoable (const juce::String& fallback, const std::function<void()>& action)
    {
        const auto before = captureValues();
        ug::ScopedUndoGroup group (proc.undoHistory, "Change setting");
        action();
        proc.undoHistory.setGroupName (describeChange (before, fallback));
    }

    /** `resetParam` is the setting the button controls, if it is one: right-click and Home then reset it to its default. */
    ug::StateButton& addButton (juce::Rectangle<int> r, juce::Colour accent, std::function<bool()> lit,
                                std::function<juce::String()> text, std::function<void()> click,
                                const juce::String& tip = {}, float fontHeight = 11.0f, bool toggle = false, int resetParam = -1)
    {
        auto b = std::make_unique<ug::StateButton>();
        b->setBounds (r);
        b->accent = accent;
        b->fontHeight = fontHeight;
        b->accessibleToggle = toggle;
        b->setDescription (tip);
        b->isLit = std::move (lit);
        b->getText = std::move (text);
        // Everything a click changes (e.g. pattern + mode) is one undo step, named after what changed.
        b->onClick = [this, action = std::move (click), tip] { runUndoable (tip, action); };

        if (resetParam >= 0)
        {
            b->onResetToDefault = [this, resetParam, tip]
            {
                runUndoable (tip, [this, resetParam] { set (resetParam, par (resetParam)->getDefaultValue()); });
            };
            b->getDefaultText = [this, resetParam] { return par (resetParam)->getText (par (resetParam)->getDefaultValue(), 0); };
        }

        b->setTooltip (tip);
        addAndMakeVisible (*b);
        b->refresh();
        buttons.push_back (std::move (b));
        return *buttons.back();
    }

    void addKnob (juce::Rectangle<int> r, int paramIndex, const juce::String& shortName,
                  const juce::String& fullName, juce::Colour accent)
    {
        auto k = std::make_unique<ug::LabeledKnob> (*par (paramIndex), shortName, fullName, accent);
        k->setBounds (r);
        k->onStatus = [this] (const juce::String& s) { setStatus (s); };
        k->onAssignClick = [this, knob = k.get()] { return assigner.click (*knob); };
        k->extendContextMenu = [this, safe = juce::Component::SafePointer<ug::LabeledKnob> (k.get())] (juce::PopupMenu& menu)
        {
            if (safe != nullptr)
                assigner.addMenuItems (menu, *safe);
        };
        k->onHelp = [this, topic = helpTopicOfParameter (paramIndex)] { openHelpTopic (topic); };
        addAndMakeVisible (*k);
        knobs.push_back (std::move (k));
    }

    // --- macros (Macros.h) ---------------------------------------------------------------------
    void buildMacroStrip()
    {
        ug::MacroStrip::Actions actions;
        actions.getLayer = [this] { return proc.getMacroLayer(); };
        actions.getAssigning = [this] { return assigner.armed(); };
        actions.toggleAssign = [this] (int macro) { assigner.toggle (macro); };
        actions.rename = [this] (int macro, const juce::String& name)
        {
            if (proc.renameMacro (macro, name))
                flashStatus ("Macro " + juce::String (macro + 1) + " is now called " + ug::macros::displayName (proc.getMacroLayer(), macro));
        };
        actions.clearMacro = [this] (int macro)
        {
            auto layer = proc.getMacroLayer();
            const auto name = ug::macros::displayName (layer, macro);

            if (ug::macros::clearMacro (layer, macro) && proc.setMacroLayer (layer, "Remove everything " + name + " drives"))
                flashStatus (name + " drives nothing now");
        };
        actions.defaultMacros = [this]
        {
            if (proc.applyDefaultMacros())
                flashStatus ("The default macros are assigned: " + ug::macros::displayName (proc.getMacroLayer(), 0) + ", " + ug::macros::displayName (proc.getMacroLayer(), 1) + ", ...");
        };
        actions.clearAll = [this] { if (proc.clearMacros()) flashStatus ("All macros are cleared"); };
        actions.showHelp = [this] { openHelpTopic ("macros"); };
        actions.hover = [this] (int macro) { hoveredMacro = macro; refreshMacros(); };
        actions.status = [this] (const juce::String& text) { setStatus (text); };
        actions.getMacroValue = [this] (int macro) { return proc.getMacroValue (macro); };
        actions.isMorphed = [this] (int macro) { return proc.isMacroMorphed (macro); };
        actions.toggleMorphPanel = [this] { showPanel (panels::morph); };
        actions.isMorphPanelOpen = [this] { return sidePanel.isOpen() && sidePanel.getTitle() == panels::morph; };

        macroStrip = std::make_unique<ug::MacroStrip> (apvts, std::move (actions));
        macroStrip->setBounds (layout::macroStrip());
        addAndMakeVisible (*macroStrip);
        motion.onTick = [this] { refreshMacros(); };
    }

    /** Brings the macro strip and the macro marks on the knobs up to date. */
    void refreshMacros()
    {
        if (macroStrip != nullptr)
            macroStrip->refresh();

        const auto layer = proc.getMacroLayer();
        const int shown = hoveredMacro >= 0 ? hoveredMacro : assigner.armed();

        for (auto& k : knobs)
        {
            ug::LabeledKnob::MacroInfo info;
            const int param = k->getParamIndex();

            if (const auto* a = layer.find (param))
            {
                info.macro = a->macro;
                info.amount = a->amount;
                info.effective = proc.getEffectiveValue (param);
                info.highlighted = shown >= 0 && a->macro == shown;
            }

            k->setMacroInfo (info);
        }
    }

    // --- header and gate rows ------------------------------------------------------------------
    void buildHeader()
    {
        // Preset selector: previous / name (opens the preset browser) / next. These clicks load a preset, which
        // records its own undo step, so they are not wrapped in an undo group.
        presetPrevButton = &addButton ({ 0, 0, 24, 24 }, ug::theme::accent,
                  [] { return false; },
                  [] { return juce::String ("<"); },
                  [] {},
                  "Previous preset in this bank", 12.0f);
        presetPrevButton->onClick = [this] { stepProgram (-1); };

        presetNameButton = &addButton ({ 0, 0, kPresetButtonWidth, 24 }, ug::theme::accent,
                  [this] { return sidePanel.isOpen() && sidePanel.getTitle() == panels::presets; },
                  [this] { return programButtonText(); },
                  [] {},
                  "Presets: click to browse. The mouse wheel or Up / Down step through the bank. A * means the settings were changed.");
        presetNameButton->onClick = [this] { showPanel (panels::presets); };
        presetNameButton->onStep = [this] (int delta) { stepProgram (delta); };

        presetNextButton = &addButton ({ 0, 0, 24, 24 }, ug::theme::accent,
                  [] { return false; },
                  [] { return juce::String (">"); },
                  [] {},
                  "Next preset in this bank", 12.0f);
        presetNextButton->onClick = [this] { stepProgram (1); };

        // SAVE updates the loaded preset; with none loaded ("Init") it opens the SAVE AS form instead.
        saveButton = &addButton ({ 0, 0, 54, 24 }, ug::theme::accent,
                  [this] { return proc.getActivePreset().isValid() && proc.isProgramModified(); },
                  [] { return juce::String ("SAVE"); },
                  [] {},
                  "Save the settings into the loaded preset (Ctrl+S). Lit when it has changed. With no preset loaded this opens SAVE AS.");
        saveButton->onClick = [this] { forms.save(); };

        // UNDO / REDO are split buttons: the arrow opens the list of recorded steps.
        undoButton = &addButton ({ 0, 0, 60, 24 }, ug::theme::accent,
                  [] { return false; },
                  [] { return juce::String ("UNDO"); },
                  [] {},
                  "Undo the last change (Ctrl+Z). The arrow lists earlier changes.");
        undoButton->onClick = [this] { proc.undoHistory.undo(); };   // not wrapped in an undo group
        undoButton->isButtonEnabled = [this] { return proc.undoHistory.canUndo(); };
        undoButton->hasDropDown = true;
        undoButton->onDropDown = [this] { showHistoryMenu (true, *undoButton); };
        undoButton->refresh();

        redoButton = &addButton ({ 0, 0, 60, 24 }, ug::theme::accent,
                  [] { return false; },
                  [] { return juce::String ("REDO"); },
                  [] {},
                  "Redo the last undone change (Ctrl+Y or Ctrl+Shift+Z). The arrow lists undone changes.");
        redoButton->onClick = [this] { proc.undoHistory.redo(); };
        redoButton->isButtonEnabled = [this] { return proc.undoHistory.canRedo(); };
        redoButton->hasDropDown = true;
        redoButton->onDropDown = [this] { showHistoryMenu (false, *redoButton); };
        redoButton->refresh();

        settingsButton = &addButton ({ 0, 0, 80, 24 }, ug::theme::accent,
                  [this] { return sidePanel.isOpen() && sidePanel.getTitle() == panels::settings; },
                  [] { return juce::String ("SETTINGS"); },
                  [] {},
                  "Theme, help and about");
        settingsButton->onClick = [this] { showPanel (panels::settings); };

        // RND is a split button like UNDO and REDO: the button randomizes with the options of the RANDOMIZER panel, the arrow opens the panel.
        // The result is its own undo step, so the click is not wrapped.
        randomizeToolbarButton = &addButton ({ 0, 0, 44, 24 }, ug::theme::accent,
                  [this] { return sidePanel.isOpen() && sidePanel.getTitle() == panels::randomizer; },
                  [] { return juce::String (ug::Settings::generator().mutate ? "MUT" : "RND"); },
                  [] {},
                  "Randomize or mutate (the mode chosen in the RANDOMIZER panel): new values, or modules taken from other presets, for the modules that are not locked, as one undo step. The arrow opens the panel.", 10.0f);
        randomizeToolbarButton->onClick = [this] { runGenerator (ug::Settings::randomizer()); };
        randomizeToolbarButton->hasDropDown = true;
        randomizeToolbarButton->onDropDown = [this] { showPanel (panels::randomizer); };
        randomizeToolbarButton->refresh();

        layoutToolbar();
    }

    /** What RND / MUT and the RANDOMIZER panel do: randomize or mutate (by the saved mode) with these options, say what happened in the status line, and
        return the seed that was used and the message. */
    ug::RandomizerPage::RunResult runGenerator (ug::RandomizerOptions options)
    {
        ug::RandomizerPage::RunResult result;
        juce::String shortStatus;   // the status line is short; the panel shows the whole message
        const auto generator = ug::Settings::generator();

        if (! generator.mutate)
        {
            result.seed = proc.randomize (options);
            result.message = "Randomized " + ug::describeModules (options.modules & ug::kAllRandomModules) + ", seed " + juce::String (static_cast<juce::int64> (result.seed)) + ".";
            shortStatus = "Randomized, seed " + juce::String (static_cast<juce::int64> (result.seed));
        }
        else
        {
            ug::MutateSettings settings;
            settings.method = generator.method;
            settings.scope = generator.scope;
            const auto outcome = proc.mutate (options, settings);
            result.seed = outcome.seed;

            using Status = UltraGateAudioProcessor::MutateOutcome::Status;
            const auto seedText = juce::String (static_cast<juce::int64> (outcome.seed));

            if (outcome.status == Status::done)
            {
                result.message = "Mutated " + ug::describeModules (outcome.modules) + " from " + juce::String (outcome.sources) + (outcome.sources == 1 ? " preset" : " presets")
                               + (outcome.partner.isNotEmpty() ? " (crossover with " + outcome.partner + ")" : juce::String()) + ", seed " + seedText + ".";
                shortStatus = "Mutated from " + juce::String (outcome.sources) + (outcome.sources == 1 ? " preset" : " presets") + ", seed " + seedText;
            }
            else if (outcome.status == Status::noSources)
            {
                result.message = "Mutate has no other presets to take from"
                               + juce::String (generator.scope == ug::MutateScope::bank ? " in this bank (try SOURCE: LIBRARY)" : "")
                               + (options.styles != 0u ? juce::String (" in the chosen styles") : juce::String()) + ". Make or import some banks first.";
                shortStatus = "Mutate: no other presets to take from";
            }
            else
            {
                result.message = "Mutate found nothing different to take for these modules (" + juce::String (outcome.sources) + " presets looked at). Try more modules or another seed.";
                shortStatus = "Mutate: nothing different to take";
            }
        }

        lastRandomSeed = result.seed;
        lastResultMessage = result.message;
        flashStatus (shortStatus);
        return result;
    }

    /** Places the toolbar buttons in a row with a FlexBox: adding a control here does not mean moving the others. */
    void layoutToolbar()
    {
        if (presetPrevButton == nullptr)
            return;

        juce::FlexBox bar;
        bar.flexDirection = juce::FlexBox::Direction::row;
        bar.alignItems = juce::FlexBox::AlignItems::center;
        bar.justifyContent = juce::FlexBox::JustifyContent::flexStart;

        const auto item = [] (juce::Component& c, float width)
        {
            return juce::FlexItem (c).withWidth (width).withHeight (24.0f).withMargin (juce::FlexItem::Margin (0.0f, 3.0f, 0.0f, 0.0f));
        };
        const auto gap = [] (float width) { return juce::FlexItem().withWidth (width).withHeight (1.0f); };

        bar.items.add (item (*presetPrevButton, 24.0f));
        bar.items.add (item (*presetNameButton, static_cast<float> (kPresetButtonWidth)));
        bar.items.add (item (*presetNextButton, 24.0f));
        bar.items.add (gap (11.0f));
        bar.items.add (item (*saveButton, 54.0f));
        bar.items.add (gap (11.0f));
        bar.items.add (item (*undoButton, 60.0f));
        bar.items.add (item (*redoButton, 60.0f));
        bar.items.add (gap (8.0f));
        bar.items.add (item (*randomizeToolbarButton, 44.0f));
        bar.items.add (gap (8.0f));
        bar.items.add (item (*settingsButton, 80.0f));

        bar.performLayout (juce::Rectangle<float> (10.0f, static_cast<float> (kToolbarY),
                                                   static_cast<float> (kToolbarWidth) - 12.0f, static_cast<float> (kToolbarHeight)));

        if (legacyBadge != nullptr)
            legacyBadge->setBounds (presetNameButton->getRight() - 56, presetNameButton->getY() + 5, 50, 14);
    }

    // --- presets and side panels ---------------------------------------------------------------
    juce::String programButtonText() const
    {
        const auto active = proc.getActivePreset();
        juce::String suffix = proc.isProgramModified() ? " *" : "";
        auto name = proc.getActivePresetName();

        if (! active.isValid() || active.bank.isEmpty())
            return name + suffix;

        // "Bank / Preset *": the bank is shortened first when it does not fit, so the preset and the * stay readable
        const auto font = UltraGateLookAndFeel::bodyFont();
        const float room = static_cast<float> (kPresetButtonWidth) - 28.0f - (proc.isActivePresetLegacy() ? 52.0f : 0.0f);   // the LEGACY badge sits at the right
        auto bank = active.bank;
        const auto textFor = [&] (const juce::String& b) { return b + " / " + name + suffix; };

        while (bank.length() > 1 && juce::GlyphArrangement::getStringWidth (font, textFor (bank)) > room)
            bank = bank.dropLastCharacters (bank.endsWith (juce::String (juce::CharPointer_UTF8 ("\xE2\x80\xA6"))) ? 2 : 1)
                       + juce::String (juce::CharPointer_UTF8 ("\xE2\x80\xA6"));

        return textFor (bank);
    }

    /** Steps through the presets of the program bank, wrapping around. */
    void stepProgram (int delta)
    {
        if (proc.stepProgram (delta))
            setStatus ({});
    }

    /** Shows a message in the footer for a couple of seconds. */
    void flashStatus (const juce::String& text)
    {
        setStatus (text);
        statusTicks = 25;
    }

    // --- the preset library's files: see LibraryFiles.h; this tells the browser or the footer what happened ----------------------------
    /** Tells the browser (when it is open) or the footer what a file operation did. */
    void reportLibraryChange (const juce::String& text, bool isError, const juce::String& selectBank = {})
    {
        if (sidePanel.isOpen())
            if (auto* page = dynamic_cast<ug::PresetsPage*> (sidePanel.getPage()))
            {
                page->libraryChanged (text, isError, selectBank);
                return;
            }

        flashStatus (text);
    }

    /** Opens SETTINGS on one of its tabs (it switches tab when SETTINGS is already open). */
    void showSettingsTab (int tab)
    {
        settingsTab = tab;

        if (sidePanel.isOpen() && sidePanel.getTitle() == panels::settings)
        {
            if (auto* page = dynamic_cast<ug::SettingsPage*> (sidePanel.getPage()))
                page->showTab (tab);
            return;
        }

        showPanel (panels::settings);
    }

    /** The puck of the MORPH pad is being dragged (or a key moved it): both coordinates are one change gesture and the whole drag is one undo step. The first drag switches the morph on. */
    void puckGesture (bool begin)
    {
        auto* x = par (ug::idx::puckX);
        auto* y = par (ug::idx::puckY);

        if (begin)
        {
            if (! proc.getMacroLayer().morph.enabled)
                proc.setMorphEnabled (true);   // its own step, before the drag

            proc.undoHistory.beginGroup ("Move the morph puck");
            x->beginChangeGesture();
            y->beginChangeGesture();
        }
        else
        {
            x->endChangeGesture();
            y->endChangeGesture();
            proc.undoHistory.endGroup();
        }
    }

    void showPanel (const juce::String& which)
    {
        if (sidePanel.isOpen() && sidePanel.getTitle() == which)
        {
            sidePanel.hide();
            return;
        }

        if (which == panels::presets)
            showPresetsPanel (which);
        else if (which == panels::randomizer)
            showRandomizerPanel (which);
        else if (which == panels::morph)
            showMorphPanel (which);
        else
            showSettingsPanel (which);
    }

    void showPresetsPanel (const juce::String& which)
    {
        // give an id to presets that lack one and a new one to copies (favourites are kept by id), then re-read
        if (ug::PresetLibrary::repairIds() > 0)
            proc.refreshLibrary();
        else
            proc.refreshPrograms();   // pick up presets added or changed outside the plugin

        ug::PresetsPage::Actions actions;
        actions.current = [this] { return proc.getActivePreset(); };
        actions.load    = [this] (const ug::PresetRef& ref) { const bool ok = proc.loadPreset (ref); setStatus ({}); return ok; };
        actions.save    = [this] (const ug::PresetRef& ref) { return proc.savePreset (ref); };
        actions.remove  = [this] (const ug::PresetRef& ref) { return proc.deletePreset (ref); };
        actions.rename  = [this] (const ug::PresetRef& ref, const juce::String& name) { return proc.renamePreset (ref, name); };
        actions.saveAs  = [this] (const ug::PresetRef& suggestion) { forms.showFormLater (ug::SavePresetPage::Mode::saveAs, suggestion); };
        actions.editInfo = [this] (const ug::PresetRef& ref) { forms.showFormLater (ug::SavePresetPage::Mode::editInfo, ref); };
        actions.init    = [this] { proc.initPreset(); setStatus ({}); };
        actions.newBank = [this] { forms.showBankPromptLater ({}); };
        actions.renameBank = [this] (const juce::String& bank) { forms.showBankPromptLater (bank); };
        actions.deleteBank = [this] (const juce::String& bank) { return proc.deleteBank (bank); };
        actions.movePreset = [this] (const ug::PresetRef& ref, const juce::String& bank) { return proc.movePreset (ref, bank); };
        actions.movePresetInOrder = [this] (const ug::PresetRef& ref, int delta) { return proc.movePresetInOrder (ref, delta); };
        actions.moveBankInOrder = [] (const juce::String& bank, int delta) { return ug::PresetLibrary::moveBankInOrder (bank, delta); };
        actions.editBankInfo = [this] (const juce::String& bank) { forms.showBankInfoLater (bank); };
        actions.importPresets = [this] (const juce::String& bank) { libraryFiles.importPresets (bank); };
        actions.exportBank = [this] (const juce::String& bank) { libraryFiles.exportBank (bank); };
        actions.exportPreset = [this] (const ug::PresetRef& ref) { libraryFiles.exportPreset (ref); };
        actions.restoreBuiltIn = [this] (bool overwrite) { libraryFiles.restoreBuiltIn (overwrite); };
        actions.openFolder = []
        {
            const auto folder = ug::PresetLibrary::ensureFolder();
            return folder != juce::File() && folder.startAsProcess();
        };
        actions.rescanFolder = [this] { proc.refreshLibrary(); };
        actions.saveAsNewFormat = [this] (const ug::PresetRef& ref)
        {
            const auto saved = proc.saveAsNewFormat (ref);
            reportLibraryChange (saved.has_value() ? "Saved \"" + saved->name + "\" in the new format. The original is unchanged."
                                                   : "Could not save " + ref.name + " in the new format.",
                                 ! saved.has_value(), saved.has_value() ? saved->bank : juce::String());
        };
        actions.saveBankAsNewFormat = [this] (const juce::String& bank)
        {
            const auto created = proc.saveBankAsNewFormat (bank);
            reportLibraryChange (created.isNotEmpty() ? "Saved the presets of " + bank + " in the new format in the bank \"" + created + "\". The original bank is unchanged."
                                                      : "Could not save " + bank + " in the new format.",
                                 created.isEmpty(), created);
        };
        actions.initialBank = forms.takePendingBank();

        auto page = std::make_unique<ug::PresetsPage> (std::move (actions));
        page->onEscape = [this] { sidePanel.hide(); };
        sidePanel.show (std::move (page), which, kPresetsPanelWidth);
    }

    void showRandomizerPanel (const juce::String& which)
    {
        ug::RandomizerPage::Actions actions;
        actions.getOptions = [] { return ug::Settings::randomizer(); };
        actions.setOptions = [] (const ug::RandomizerOptions& changed) { ug::Settings::setRandomizer (changed); };
        actions.getGenerator = [] { return ug::Settings::generator(); };
        actions.setGenerator = [this] (const ug::Settings::Generator& changed)
        {
            ug::Settings::setGenerator (changed);
            if (randomizeToolbarButton != nullptr)
                randomizeToolbarButton->refresh();   // RND or MUT
        };
        actions.run = [this] (const ug::RandomizerOptions& chosen) { return runGenerator (chosen); };
        actions.lastSeed = [this] { return lastRandomSeed; };
        actions.lastMessage = [this] { return lastResultMessage; };
        actions.currentValues = [this] { return proc.currentValues(); };
        actions.context = [this] { return proc.randomizerContext(); };
        actions.learnedSummary = [] { return ug::describeLearned (ug::learnProfilesFromLibrary()); };
        actions.generateBank = [this] { forms.showGenerateBankLater(); };
        sidePanel.show (std::make_unique<ug::RandomizerPage> (std::move (actions)), which, kRandomizerPanelWidth);
    }

    void showMorphPanel (const juce::String& which)
    {
        ug::MorphPage::Actions actions;
        actions.getLayer = [this] { return proc.getMacroLayer(); };
        actions.getPuckX = [this] { return par (ug::idx::puckX)->getValue(); };
        actions.getPuckY = [this] { return par (ug::idx::puckY)->getValue(); };
        actions.setPuck = [this] (float x, float y)
        {
            par (ug::idx::puckX)->setValueNotifyingHost (x);
            par (ug::idx::puckY)->setValueNotifyingHost (y);
        };
        actions.puckGesture = [this] (bool begin) { puckGesture (begin); };
        actions.getMacroValue = [this] (int macro) { return proc.getMacroValue (macro); };
        actions.isMorphed = [this] (int macro) { return proc.isMacroMorphed (macro); };
        actions.setEnabled = [this] (bool on) { proc.setMorphEnabled (on); };
        actions.setSwitch = [this] (int macro, bool on) { proc.setMorphSwitch (macro, on); };
        actions.setAllSwitches = [this] (bool on) { proc.setAllMorphSwitches (on); };
        actions.randomise = [this] (int corner)
        {
            if (proc.randomizeSnapshot (corner))
                flashStatus ("Random macro values stored in snapshot " + juce::String (corner + 1));
        };
        actions.capture = [this] (int corner)
        {
            if (proc.captureSnapshot (corner))
                flashStatus ("The macros as they are now are stored in snapshot " + juce::String (corner + 1));
        };
        actions.clearSnapshots = [this] { if (proc.clearSnapshots()) flashStatus ("The four snapshots are back to 0"); };
        actions.status = [this] (const juce::String& text) { flashStatus (text); };
        actions.isAnimatorOn = [this] { return proc.isAnimatorEnabled(); };
        actions.setAnimatorOn = [this] (bool on)
        {
            if (proc.setAnimatorEnabled (on))
                flashStatus (on ? "The animator moves the puck" : "The animator is off: the puck stays where you put it");
        };
        actions.getLivePuck = [this] { return proc.getLivePuck(); };
        actions.getPhase = [this] { return proc.getAnimatorPhase(); };
        actions.setAnimator = [this] (const ug::AnimatorSettings& settings, const juce::String& undoName) { proc.setAnimatorSettings (settings, undoName); };
        actions.previewAnimator = [this] (const ug::AnimatorSettings& settings)
        {
            auto layer = proc.getMacroLayer();
            layer.animator = settings;
            proc.previewMacroLayer (layer);
        };
        actions.isEditingShape = [this] { return shapeEditing; };
        actions.setEditingShape = [this] (bool on) { shapeEditing = on; };
        sidePanel.show (std::make_unique<ug::MorphPage> (apvts, std::move (actions)), which, kRandomizerPanelWidth);
    }

    void showSettingsPanel (const juce::String& which)
    {
        ug::SettingsPage::Actions actions;
        actions.createMetersView = [this]
        {
            return std::make_unique<ug::MetersPage> (meters, [] (const ug::MeterSettings& changed) { ug::Settings::setMeters (changed); });
        };
        actions.isStandalone = [this] { return proc.usesInternalClock(); };
        actions.getTempo = [this] { return proc.getTransportClock().getTempo(); };
        actions.setTempo = [this] (double bpm, bool save) { proc.setClockTempo (bpm, save); };
        actions.getNumerator = [this] { return proc.getTransportClock().getNumerator(); };
        actions.getDenominator = [this] { return proc.getTransportClock().getDenominator(); };
        actions.setSignature = [this] (int numerator, int denominator) { proc.setClockSignature (numerator, denominator); };
        actions.getTapTaps = [] { return ug::Settings::tapTaps(); };
        actions.setTapTaps = [] (int taps) { ug::Settings::setTapTaps (taps); };
        actions.tabChanged = [this] (int tab) { settingsTab = tab; };
        actions.isSmoothing = [this] { return proc.getSmoothProgramChanges(); };
        actions.isRestart = [this] { return proc.getRestartOnProgramChange(); };
        actions.isKeepPatterns = [this] { return proc.getKeepPatternsOnLoad(); };
        actions.toggleKeepPatterns = [this] { proc.setKeepPatternsOnLoad (! proc.getKeepPatternsOnLoad()); };
        actions.isBeatDividers = [] { return ug::Settings::beatDividers(); };
        actions.isOversampleDrive = [this] { return proc.getDriveOversampling(); };
        actions.toggleOversampleDrive = [this] { proc.setDriveOversampling (! proc.getDriveOversampling()); };
        actions.isSoftClip = [this] { return proc.getSoftClip(); };
        actions.toggleSoftClip = [this] { proc.setSoftClip (! proc.getSoftClip()); };
        actions.toggleBeatDividers = [this]
        {
            ug::Settings::setBeatDividers (! ug::Settings::beatDividers());
            stepGrid.repaint();
        };
        actions.toggleSmoothing = [this] { proc.setSmoothProgramChanges (! proc.getSmoothProgramChanges()); };
        actions.toggleRestart = [this] { proc.setRestartOnProgramChange (! proc.getRestartOnProgramChange()); };
        actions.getGlideMs = [this] { return proc.getGlideTimeMs(); };
        actions.setGlideMs = [this] (int milliseconds, bool save) { proc.setGlideTimeMs (milliseconds, save); };
        actions.toggleHighContrast = [this]
        {
            sidePanel.hide();
            if (setTheme)
                setTheme (! ug::theme::isHighContrast());   // the editor rebuilds the widgets afterwards
        };
        actions.showHelp = [this] { openHelp (ug::help::Kind::guide); };
        actions.showTutorial = [this] { openHelp (ug::help::Kind::tutorial); };
        actions.saveReport = [this] { libraryFiles.saveDebugReport(); };
        actions.openProjectPage = [] { juce::URL (ug::project::kRepositoryUrl).launchInDefaultBrowser(); };

        sidePanel.show (std::make_unique<ug::SettingsPage> (std::move (actions), settingsTab), which, kSettingsPanelWidth);
    }

    void buildSequencerRow()
    {
        using namespace ug;

        // Pattern buttons: click selects the pattern AND forces Pattern Mode to "Selected".
        for (int n = 1; n <= kNumPatterns; ++n)
        {
            addButton (layout::patternButton (n), ug::theme::accent,
                      [this, n] { return decodePatternNumber (val (idx::activePattern)) == n; },
                      [n] { return juce::String (n); },
                      [this, n] { selectPatternAction (n); },
                      "Select pattern " + juce::String (n), 11.0f, true);
        }

        addButton (layout::modeButton(), ug::theme::accent,
                  [this] { return decodePatternMode (val (idx::patternMode)) != PatternMode::selected; },
                  [this] { return formatParameterValue (idx::patternMode, val (idx::patternMode)); },
                  [this] { set (idx::patternMode, nextPatternModeCode (val (idx::patternMode))); },
                  "Pattern mode: click to cycle Selected / 1>2 / 3>4 / 1>4", 11.0f, false, idx::patternMode);

        addButton (layout::routeButton(), ug::theme::accent,
                  [this] { return decodeRouting (val (idx::routing)) != RoutingMode::normal; },
                  [this] { return formatParameterValue (idx::routing, val (idx::routing)); },
                  [this] { set (idx::routing, nextRoutingCode (val (idx::routing))); },
                  "Gate routing: click to cycle Normal / Passthru / Bypass", 11.0f, false, idx::routing);

        // Lit = automatic pattern switching enabled (parameter 49 is "disable auto switching").
        addButton (layout::autoButton(), ug::theme::accent,
                  [this] { return val (idx::disableAutoSwitch) < 0.5f; },
                  [] { return juce::String ("AUTO"); },
                  [this] { toggle (idx::disableAutoSwitch); },
                  "Automatic switching of sequenced patterns", 11.0f, true, idx::disableAutoSwitch);

        addButton (layout::midiButton(), ug::theme::accent,
                  [this] { return val (idx::midiSwitching) > 0.5f; },
                  [] { return juce::String ("MIDI SW"); },
                  [this] { toggle (idx::midiSwitching); },
                  "MIDI notes C, C#, D, D# select patterns 1-4", 11.0f, true, idx::midiSwitching);

        // Gate knobs (2 x 2)
        const auto rectF = [] (const layout::Rect& r) { return r.toFloat(); };
        gateCardsFirst = cards.size();
        cards.push_back ({ rectF (layout::gateKnobCard()), {}, cyan });
        cards.push_back ({ rectF (layout::stepCard()), {}, ug::theme::accent });
        gateKnobsFirst = knobs.size();
        addKnob (layout::gateKnob (0, 0), idx::attack,   "ATTACK",  "Gate Attack",  cyan);
        addKnob (layout::gateKnob (1, 0), idx::decay,    "DECAY",   "Gate Decay",   cyan);
        addKnob (layout::gateKnob (0, 1), idx::shuffle,  "SHUFFLE", "Gate Shuffle", cyan);
        addKnob (layout::gateKnob (1, 1), idx::gateGain, "GAIN",    "Gate Gain",    cyan);
    }

    /** Sets the number of rows of the step grid (1 or 2) and moves what depends on it: the gate band grows, everything under it moves down. */
    void setRows (int newRows)
    {
        newRows = newRows > 1 ? 2 : 1;
        if (newRows == rows)
            return;

        const int before = extra();
        const int lowerTop = layout::kGateBand.y + layout::kGateBand.height + before;   // the chains start under the gate band
        rows = newRows;
        const int delta = extra() - before;

        // all that is under the gate band (the chains, the transport row, the footer) moves; the rest is placed from the layout
        for (auto* child : getChildren())
            if (child->getY() >= lowerTop && child != timingStrip.get())
                child->setTopLeftPosition (child->getX(), child->getY() + delta);

        for (auto& card : cards)
            if (card.bounds.getY() >= static_cast<float> (lowerTop))
                card.bounds.translate (0.0f, static_cast<float> (delta));

        cards[gateCardsFirst].bounds = layout::gateKnobCard (extra()).toFloat();
        cards[gateCardsFirst + 1].bounds = layout::stepCard (extra()).toFloat();

        for (int i = 0; i < 4; ++i)
            knobs[gateKnobsFirst + static_cast<size_t> (i)]->setTopLeftPosition (layout::gateKnob (i % 2, i / 2, extra()).getPosition());

        patternPreview.setTopLeftPosition (layout::patternStripsOrigin (extra()));

        if (timingStrip != nullptr)
            timingStrip->setExtra (extra());

        sidePanel.setBounds (0, kPanelTop, getWidth(), kPanelBottom + extra() - kPanelTop);
        rowsChanged = true;
        repaint();
    }

    int extra() const noexcept { return rows > 1 ? layout::kSecondRowExtra : 0; }

public:
    // --- the help (HelpPresenter.h) ------------------------------------------------------------------------------------------
    /** Escape: closes the help if it is over the plug-in (one in its own window is closed from there). Returns true if it was. */
    bool closeHelpIfOpen() { return help.closeIfOpen(); }

    /** SETTINGS > HELP: the guide from its first page, or the tutorial. */
    void openHelp (ug::help::Kind kind)
    {
        sidePanel.hide();
        help.show (kind, 0, true);
    }

    /** The guide at the page for a topic (a page id, see HelpGuide.cpp); the panel that is open stays open under it. */
    void openHelpTopic (const juce::String& topic)
    {
        help.show (ug::help::Kind::guide, topic.isEmpty() ? 0 : juce::jmax (0, ug::help::findPage (ug::help::Kind::guide, topic)), true);
    }

    /** What the point is: the help page that explains it (a toolbar button by its name, the rest by where it is on the page). Empty when there is none. */
    juce::String helpTopicAt (juce::Component* under, juce::Point<int> p) const
    {
        using namespace ug;

        for (auto* c = under; c != nullptr && c != this; c = c->getParentComponent())
        {
            if (const auto tagged = c->getProperties()["helpTopic"].toString(); tagged.isNotEmpty())
                return tagged;

            if (auto* button = dynamic_cast<StateButton*> (c); button != nullptr && p.y < layout::kPanelTop)
            {
                const auto text = button->getText ? button->getText() : juce::String();

                if (text == "UNDO" || text == "REDO") return "undo";
                if (text == "RND" || text == "MUT")   return "randomize";
                if (text == "SETTINGS")               return "settings";
                return "presets";
            }
        }

        if (p.y < layout::kPanelTop)
            return "presets";

        const int ex = extra();
        const auto shifted = [ex] (juce::Rectangle<int> r) { return r.translated (0, ex); };

        if (layout::routeButton().contains (p))                                  return "route";
        if (p.y >= layout::kControlsBand.y && p.y < layout::kGateBand.y)         return "patterns";
        if (layout::gateKnobCard (ex).contains (p))                              return "gate-shape";
        if (timingStrip != nullptr && timingStrip->getBounds().contains (p))     return "timing";
        if (patternPreview.getBounds().contains (p))                             return "patterns";
        if (layout::stepCard (ex).contains (p))                                  return "steps";

        static const char* const fxTopics[layout::kFxColumnCount] = { "delay", "filter-mod", "filter-mod", "eq-output", "eq-output" };

        for (int chain = 0; chain < 2; ++chain)
            for (int c = 0; c < layout::kFxColumnCount; ++c)
                if (shifted (layout::fxCard (chain, c)).contains (p))
                    return fxTopics[c];

        if (macroStrip != nullptr && macroStrip->getBounds().contains (p))       return "macros";
        if (transportBar != nullptr && transportBar->getBounds().contains (p))   return "transport";
        if (meters.getBounds().contains (p))                                     return "meters";
        return {};
    }

    /** F1: the guide at the page for what is under the mouse (the first page when it is over nothing that has one). A help in its own window turns to that page
        without taking the focus from where the user is working. */
    void showHelpForMouse()
    {
        if (help.isOverlayVisible())
            return;

        const auto screen = juce::Desktop::getMousePosition();
        auto* under = juce::Desktop::getInstance().getMainMouseSource().getComponentUnderMouse();
        const bool inside = under != nullptr && (under == this || isParentOf (under));
        const auto topic = inside ? helpTopicAt (under, getLocalPoint (nullptr, screen)) : juce::String();

        if (help.isWindowOpen())
        {
            if (topic.isNotEmpty())
                help.show (ug::help::Kind::guide, juce::jmax (0, ug::help::findPage (ug::help::Kind::guide, topic)), false);
            return;
        }

        openHelpTopic (topic);
    }

    /** The right-click menus' "Help on this": the page for a knob (what it is, by its parameter). */
    static juce::String helpTopicOfParameter (int index)
    {
        using namespace ug;

        if (index >= idx::attack && index <= idx::gateGain)
            return "gate-shape";

        for (int c = 0; c < 2; ++c)
        {
            const int offset = index - idx::chain (c, 0);

            if (offset >= 0 && offset < 22)
                return offset <= 4 ? "delay" : (offset <= 12 ? "filter-mod" : "eq-output");
        }

        return "controls";
    }

private:
    // --- one effect chain (a band of five cards) ---------------------------------------------
    void addFxHeader (int chain, int fx, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
    {
        using namespace ug;
        const int p = idx::fxOn (chain, fx);
        addButton (r, accent,
                  [this, p] { return val (p) > 0.5f; },
                  [title] { return title; },
                  [this, p] { toggle (p); },
                  "Switch " + title + " on / off", 11.5f, true, p);
    }

    void buildChain (int chain)
    {
        using namespace ug;

        const juce::Colour accent = chain == 0 ? cyan : amber;
        const juce::String tag = "Ch" + juce::String (chain + 1) + " ";
        auto I = [chain] (int offset) { return idx::chain (chain, offset); };
        const auto at = [chain] (int column, const layout::Rect& slot) { return layout::inCard (chain, column, slot); };

        for (int c = 0; c < layout::kFxColumnCount; ++c)
            cards.push_back ({ layout::fxCard (chain, c).toFloat(),
                               c == layout::channelColumn ? "CHANNEL " + juce::String (chain + 1) : juce::String(), accent });

        // ---- Delay ------------------------------------------------------------------------
        {
            using namespace layout::slot;
            addFxHeader (chain, idx::fxDelay, at (layout::delayColumn, header()), "DELAY", accent);
            addKnob (at (layout::delayColumn, knobOfThree (0)), I (idx::delayTime),     "TIME",  tag + "Delay Time",     accent);
            addKnob (at (layout::delayColumn, knobOfThree (1)), I (idx::delayFeedback), "FDBK",  tag + "Delay Feedback", accent);
            addKnob (at (layout::delayColumn, knobOfThree (2)), I (idx::delayVolume),   "LEVEL", tag + "Delay Level",    accent);

            const int mode = I (idx::delayMode), time = I (idx::delayTime), factor = I (idx::syncFactor);

            // SYNC toggle: free -> synced also resets the time to its mid code
            addButton (at (layout::delayColumn, syncButton()), accent,
                      [this, mode] { return val (mode) < 0.5f; },
                      [this, mode] { return juce::String (val (mode) < 0.5f ? "SYNC" : "FREE"); },
                      [this, mode, time] { if (val (mode) < 0.5f) set (mode, 1.0f); else { set (mode, 0.0f); set (time, 0.5f); } },
                      "Tempo sync / free-running delay time", 11.0f, true, mode);

            // Time cycler: 1/4 -> 1/2 -> 3/4 -> 1 beat when synced; seconds readout when free
            auto& timeButtonWidget = addButton (at (layout::delayColumn, timeButton()), accent,
                      [this, mode] { return val (mode) < 0.5f; },
                      [this, mode, time] { return val (mode) < 0.5f ? beatLabel (val (time)) : juce::String (val (time), 2) + " s"; },
                      [this, time] { set (time, nextCycleCode (val (time))); },
                      "Synced delay time: click to cycle 1/4, 1/2, 3/4, 1 beat", 11.0f, false, time);
            timeButtonWidget.isButtonEnabled = [this, mode] { return val (mode) < 0.5f; };
            timeButtonWidget.refresh();

            addButton (at (layout::delayColumn, doubleButton()), accent,
                      [this, factor] { return decodeMultiplierBits (val (factor)).doubled; },
                      [] { return juce::String ("x2"); },
                      [this, factor] { const auto b = decodeMultiplierBits (val (factor)); set (factor, encodeMultiplierBits (b.dotted, ! b.doubled)); },
                      "Double the delay length", 11.0f, true, factor);

            addButton (at (layout::delayColumn, dotButton()), accent,
                      [this, factor] { return decodeMultiplierBits (val (factor)).dotted; },
                      [] { return juce::String ("DOT"); },
                      [this, factor] { const auto b = decodeMultiplierBits (val (factor)); set (factor, encodeMultiplierBits (! b.dotted, b.doubled)); },
                      "Dotted delay length (x1.5)", 11.0f, true, factor);
        }

        // ---- Filter -----------------------------------------------------------------------
        {
            using namespace layout::slot;
            addFxHeader (chain, idx::fxFilter, at (layout::filterColumn, header()), "FILTER", accent);
            addKnob (at (layout::filterColumn, knobOfThree (0)), I (idx::filterCutoff), "CUTOFF", tag + "Filter Cutoff",    accent);
            addKnob (at (layout::filterColumn, knobOfThree (1)), I (idx::filterReso),   "RESO",   tag + "Filter Resonance", accent);
            addKnob (at (layout::filterColumn, knobOfThree (2)), I (idx::filterLfo),    "LFO",    tag + "Filter LFO Depth", accent);

            const int type = I (idx::filterType);
            static const char* const names[3] = { "LOW-PASS", "HIGH-PASS", "BAND-PASS" };
            for (int k = 0; k < 3; ++k)
                addButton (at (layout::filterColumn, typeButton (k)), accent,
                          [this, type, k] { return static_cast<int> (decodeFilterMode (val (type))) == k; },
                          [k] { return juce::String (names[k]); },
                          [this, type, k] { set (type, 0.25f * static_cast<float> (k + 1)); },
                          "Filter type", 10.0f, true, type);
        }

        // ---- Modulation -------------------------------------------------------------------
        {
            using namespace layout::slot;
            addFxHeader (chain, idx::fxMod, at (layout::modColumn, header()), "MOD", accent);
            addKnob (at (layout::modColumn, knobOfThree (0)), I (idx::modRate),  "RATE",  tag + "Mod Rate",  accent);
            addKnob (at (layout::modColumn, knobOfThree (1)), I (idx::modDepth), "DEPTH", tag + "Mod Depth", accent);
            addKnob (at (layout::modColumn, knobOfThree (2)), I (idx::modWidth), "WIDTH", tag + "Mod Width", accent);

            const int type = I (idx::modType);
            static const char* const names[3] = { "CHORUS", "FLANGER", "PHASER" };
            for (int k = 0; k < 3; ++k)
                addButton (at (layout::modColumn, typeButton (k)), accent,
                          [this, type, k] { return static_cast<int> (decodeModType (val (type))) == k; },
                          [k] { return juce::String (names[k]); },
                          [this, type, k] { set (type, 0.25f * static_cast<float> (k + 1)); },
                          "Modulation type", 10.0f, true, type);
        }

        // ---- EQ + drive -------------------------------------------------------------------
        {
            using namespace layout::slot;
            addFxHeader (chain, idx::fxEq, at (layout::eqColumn, header()), "EQ", accent);
            addKnob (at (layout::eqColumn, eqKnob (0, 0)), I (idx::eqBass),   "BASS",   tag + "EQ Bass",   accent);
            addKnob (at (layout::eqColumn, eqKnob (1, 0)), I (idx::eqMid),    "MID",    tag + "EQ Mid",    accent);
            addKnob (at (layout::eqColumn, eqKnob (0, 1)), I (idx::eqTreble), "TREBLE", tag + "EQ Treble", accent);
            addKnob (at (layout::eqColumn, eqKnob (1, 1)), I (idx::eqDrive),  "DRIVE",  tag + "EQ Drive",  accent);
        }

        // ---- Channel: gain, pan, LFO ---------------------------------------------------------
        {
            using namespace layout::slot;
            addKnob (at (layout::channelColumn, channelKnob (0, 0)), I (idx::chanGain),   "GAIN",    tag + "Channel Gain",  accent);
            addKnob (at (layout::channelColumn, channelKnob (1, 0)), I (idx::chanPan),    "PAN",     tag + "Channel Pan",   accent);
            addKnob (at (layout::channelColumn, channelKnob (0, 1)), I (idx::chanLfoPan), "LFO>PAN", tag + "LFO to Pan",    accent);
            addKnob (at (layout::channelColumn, channelKnob (1, 1)), I (idx::chanLfoRate),"LFO RATE", tag + "LFO Rate",     accent);

            const int mode = I (idx::chanLfoMode), rate = I (idx::chanLfoRate);

            addButton (at (layout::channelColumn, lfoSyncButton()), accent,
                      [this, mode] { return val (mode) < 0.5f; },
                      [this, mode] { return juce::String (val (mode) < 0.5f ? "SYNC" : "FREE"); },
                      [this, mode, rate] { if (val (mode) < 0.5f) set (mode, 1.0f); else { set (mode, 0.0f); set (rate, 0.5f); } },
                      "Channel LFO: bar-synced / free-running", 11.0f, true, mode);

            auto& rateButton = addButton (at (layout::channelColumn, lfoLengthButton()), accent,
                      [this, mode] { return val (mode) < 0.5f; },
                      [this, mode, rate] { return val (mode) < 0.5f ? barsLabel (val (rate)) : juce::String (juce::roundToInt (val (rate) * 100.0f)) + " %"; },
                      [this, rate] { set (rate, nextCycleCode (val (rate))); },
                      "Synced LFO length: click to cycle 1, 2, 4, 8 bars", 11.0f, false, rate);
            rateButton.isButtonEnabled = [this, mode] { return val (mode) < 0.5f; };
            rateButton.refresh();
        }
    }

    UltraGateAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    std::function<void (bool)> setTheme;

    std::vector<CardInfo> cards;
    std::vector<std::unique_ptr<ug::LabeledKnob>> knobs;
    std::unique_ptr<ug::MacroStrip> macroStrip;
    MotionTimer motion;        // after the strip and the knobs, so it stops first
    bool shapeEditing = false; // EDIT SHAPE in the MORPH panel: kept while the panel is closed and opened again
    int hoveredMacro = -1;     // the macro the pointer is over: the controls it drives are highlighted
    std::vector<std::unique_ptr<ug::StateButton>> buttons;
    std::atomic<int> shownSteps { ug::kNumSteps };   // how many steps the pattern has, as the editor sees it (the grid and the strips read it)
    int rows = 1;                                    // rows of the step grid: 1 up to 16 steps, 2 above (the page is taller then)
    bool rowsChanged = false;
    size_t gateCardsFirst = 0, gateKnobsFirst = 0;   // where the gate band's two cards and four knobs are in `cards` and `knobs`
    ug::StepGridComponent stepGrid;
    ug::PatternPreviewComponent patternPreview;
    ug::LevelMeterComponent meters;
    ug::SlidePanel sidePanel;
    ug::StateButton* presetPrevButton = nullptr;
    ug::StateButton* presetNameButton = nullptr;
    ug::StateButton* presetNextButton = nullptr;
    ug::StateButton* saveButton = nullptr;
    ug::StateButton* undoButton = nullptr;
    ug::StateButton* redoButton = nullptr;
    ug::StateButton* settingsButton = nullptr;
    ug::StateButton* randomizeToolbarButton = nullptr;
    uint64_t lastRandomSeed = 0;   // the seed of the last randomize or mutate (the RANDOMIZER panel shows it)
    juce::String lastResultMessage;   // and what it said
    ug::LibraryFiles libraryFiles { proc,
                                   [this] (const juce::String& text, bool isError, const juce::String& selectBank) { reportLibraryChange (text, isError, selectBank); },
                                   [this] (const juce::String& text) { flashStatus (text); } };
    ug::PanelForms forms { proc, sidePanel, { [this] (const juce::String& text) { flashStatus (text); },
                                              [this] (const juce::String& title) { showPanel (title); } } };
    ug::MacroAssigner assigner { proc, *this, { [this] (const juce::String& text) { flashStatus (text); },
                                                [this] (const juce::String& text) { setStatus (text); statusTicks = 0; },   // stays while a macro is armed
                                                [this] { setStatus ({}); },
                                                [this] { refreshMacros(); } } };
    int statusTicks = 0;   // refresh ticks left before a flashed footer message is cleared
    juce::Label statusLabel;
    std::unique_ptr<ug::TransportBar> transportBar;
    std::unique_ptr<ug::TimingStrip> timingStrip;
    std::unique_ptr<LegacyBadge> legacyBadge;
    juce::String lastLegacyNotice;   // the legacy preset the footer last said something about
    ug::HelpPresenter help { *this };
    int settingsTab = 0;   // the tab SETTINGS opens on: the one it was left on
    bool lastActivated = true;
};

// ===========================================================================
// Editor
// ===========================================================================
UltraGateAudioProcessorEditor::UltraGateAudioProcessorEditor (UltraGateAudioProcessor& p)
    : AudioProcessorEditor (&p), ugProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    ug::theme::applyPalette (ug::Settings::highContrast());
    lookAndFeel.applyColours();
    buildContent();

    setConstrainer (&constrainer);
    setResizable (true, true);
    setWantsKeyboardFocus (true);   // receives Ctrl+Z / Ctrl+Y when the editor (or a child without its own key handling) is clicked

    const int rows = content->numRows();
    constrainer.setFixedAspectRatio (static_cast<double> (kDesignWidth) / designHeightFor (rows));
    constrainer.setSizeLimits (kDesignWidth * 3 / 4, designHeightFor (rows) * 3 / 4, kDesignWidth * 2, designHeightFor (rows) * 2);

    const auto size = sanitisedSize (ugProcessor.editorWidth.load(), ugProcessor.editorHeight.load(), rows);
    setSize (size.x, size.y);

    startTimer (100);   // 100 ms refresh of step highlight and state indicators
}

UltraGateAudioProcessorEditor::~UltraGateAudioProcessorEditor()
{
    stopTimer();

    if (styledWindow != nullptr)
        styledWindow->setLookAndFeel (nullptr);

    setLookAndFeel (nullptr);
}

void UltraGateAudioProcessorEditor::parentHierarchyChanged()
{
    // Only the Standalone has a window of its own, whose title bar buttons are hard to see in the stock look; a host's window is left alone.
    // The window is still being sized around the editor now, and a change of look re-creates its native window, so it waits until that is done
    // and keeps the size the window has.
    if (styledWindow == nullptr && ugProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone && ! stylePending)
    {
        stylePending = true;
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<UltraGateAudioProcessorEditor> (this)]
        {
            if (safe == nullptr)
                return;

            safe->stylePending = false;

            if (auto* window = safe->findParentComponentOfClass<juce::DocumentWindow>())
            {
                const auto bounds = window->getBounds();
                safe->styledWindow = window;
                window->setLookAndFeel (&safe->lookAndFeel);

                if (window->getBounds() != bounds)
                    window->setBounds (bounds);
            }
        });
    }
}

juce::Point<int> UltraGateAudioProcessorEditor::sanitisedSize (int width, int height, int rows)
{
    if (width <= 0 || height <= 0)
        return { kDesignWidth, designHeightFor (rows) };

    const int w = juce::jlimit (kDesignWidth * 3 / 4, kDesignWidth * 2, width);
    return { w, juce::roundToInt (static_cast<double> (w) * designHeightFor (rows) / kDesignWidth) };
}

void UltraGateAudioProcessorEditor::buildContent()
{
    content = std::make_unique<Content> (ugProcessor,
        [safe = juce::Component::SafePointer<UltraGateAudioProcessorEditor> (this)] (bool highContrast)
        {
            // The click that asked for this is still being handled by a widget we are about to replace.
            juce::MessageManager::callAsync ([safe, highContrast]
            {
                if (safe != nullptr)
                    safe->applyTheme (highContrast);
            });
        });

    addAndMakeVisible (*content);
}

void UltraGateAudioProcessorEditor::applyTheme (bool highContrast)
{
    ug::Settings::setHighContrast (highContrast);
    ug::theme::applyPalette (highContrast);
    lookAndFeel.applyColours();

    if (styledWindow != nullptr)
        styledWindow->repaint();

    buildContent();
    fitToContent();
    resized();
    repaint();
}

void UltraGateAudioProcessorEditor::fitToContent()
{
    const int height = content->designHeight();
    constrainer.setFixedAspectRatio (static_cast<double> (kDesignWidth) / height);
    constrainer.setSizeLimits (kDesignWidth * 3 / 4, height * 3 / 4, kDesignWidth * 2, height * 2);

    // the same width, the height of the design at that scale
    const int width = juce::jmax (1, getWidth());
    setSize (width, juce::roundToInt (static_cast<double> (width) * height / kDesignWidth));
}

void UltraGateAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (ug::theme::background);
}

void UltraGateAudioProcessorEditor::resized()
{
    content->setBounds (0, 0, kDesignWidth, content->designHeight());
    content->setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / static_cast<float> (kDesignWidth)));

    if (getWidth() > 0 && getHeight() > 0)
    {
        ugProcessor.editorWidth.store (getWidth());
        ugProcessor.editorHeight.store (getHeight());
    }
}

bool UltraGateAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (key == juce::KeyPress::escapeKey)
        return content->closeHelpIfOpen() || content->cancelAssigning() || content->closeTimingPanel();

    if (key == juce::KeyPress::F1Key)
    {
        content->showHelpForMouse();
        return true;
    }

    if (! mods.isCommandDown())
        return false;

    const int code = key.getKeyCode();

    if (code == 'Z' || code == 'z')
    {
        if (mods.isShiftDown()) ugProcessor.undoHistory.redo(); else ugProcessor.undoHistory.undo();
        return true;
    }

    if (code == 'Y' || code == 'y')
    {
        ugProcessor.undoHistory.redo();
        return true;
    }

    if (code == 'S' || code == 's')
    {
        content->save();
        return true;
    }

    return false;
}

void UltraGateAudioProcessorEditor::timerCallback()
{
    content->refresh();

    if (content->takeRowsChanged())
        fitToContent();
}

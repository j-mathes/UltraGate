// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "RandomizerPage.h"

#include <algorithm>

#include "ModuleSummary.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kRowHeight = 24, kGap = 4;

    constexpr int kGateModules[5] = { rmGate, rmPatternMode, rmRouting, rmTiming, rmLevels };

    const char* const kGateNames[5] = { "Envelope", "Mode", "Routing", "Timing", "Levels" };
    const char* const kGateTips[5] = {
        "The gate's attack, decay and shuffle",
        "The pattern mode (Selected, 1>2, 3>4, 1>4). MIDI switching is never changed",
        "Normal or Passthru (locked by default)",
        "The step size and feel (locked by default)",
        "The gate gain and the two channel gains (locked by default)" };

    const char* const kPartNames[rcCount] = { "Delay", "Filter", "Mod", "EQ", "LFO" };
    const char* const kPartTips[rcCount] = {
        "Delay time, feedback and level (with CHANGE TYPES also the sync mode, the multiplier and on / off)",
        "Filter cutoff, resonance and LFO depth (with CHANGE TYPES also the type and on / off)",
        "Mod rate, depth and width (with CHANGE TYPES also the type and on / off)",
        "EQ bass, mid, treble and drive (with CHANGE TYPES also on / off)",
        "Pan, LFO to pan and the LFO rate (with CHANGE TYPES also the LFO sync mode)" };

    const char* const kStyleNames[kNumStyles] = { "GATES", "DELAY", "FILTER", "MODULATION", "CHAINS", "DRUMS", "BASS", "SYNTHS",
                                                  "GUITARS", "KEYS", "VOCALS", "FX", "RANDOM", "OTHER" };

    const char* const kCombineNames[3] = { "MIX", "PICK ONE", "WIDEN" };
    const char* const kCombineTips[3] = {
        "MIX: every setting takes its range from one of the chosen styles, so a result has traits of each",
        "PICK ONE: each result follows one whole style, chosen by its seed",
        "WIDEN: each range spans all the chosen styles" };

    constexpr double kSliderMax = 100.0;

    juce::String percentText (double value) { return juce::String (juce::roundToInt (value)) + " %"; }

    juce::String moduleName (int module)
    {
        if (module == rmPattern)
            return "Pattern";

        for (int i = 0; i < 5; ++i)
            if (kGateModules[i] == module)
                return kGateNames[i];

        const int c = (module - rmFirstChannel) / rcCount, part = (module - rmFirstChannel) % rcCount;
        return "Channel " + juce::String (c + 1) + " " + kPartNames[part];
    }

    juce::String moduleTip (int module)
    {
        for (int i = 0; i < 5; ++i)
            if (kGateModules[i] == module)
                return kGateTips[i];

        return kPartTips[(module - rmFirstChannel) % rcCount];
    }
}

juce::Label& RandomizerPage::makeLabel (const juce::String& text, juce::Colour colour, float fontHeight, bool bold)
{
    auto& label = *labels.add (new juce::Label);
    label.setFont (UltraGateLookAndFeel::uiFont (fontHeight, bold));
    label.setColour (juce::Label::textColourId, colour);
    label.setBorderSize ({});
    label.setJustificationType (juce::Justification::centredLeft);
    label.setText (text, juce::dontSendNotification);
    addAndMakeVisible (label);
    return label;
}

StateButton& RandomizerPage::makeButton (const juce::String& text, const juce::String& tip, std::function<bool()> lit, std::function<void()> click,
                                         juce::Colour accent, float fontHeight)
{
    auto& b = *buttons.add (new StateButton);
    b.accent = accent;
    b.fontHeight = fontHeight;
    b.accessibleToggle = true;
    b.getText = [text] { return text; };
    b.isLit = std::move (lit);
    b.onClick = std::move (click);
    b.setTooltip (tip);
    b.setDescription (tip);
    b.refresh();
    addAndMakeVisible (b);
    return b;
}

void RandomizerPage::setUpSlider (NudgeSlider& slider, double minimum, double maximum, const juce::String& title, const juce::String& tip)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setRange (minimum, maximum, 1.0);
    slider.setWantsKeyboardFocus (true);
    slider.setColour (juce::Slider::trackColourId, theme::accent);
    slider.setColour (juce::Slider::backgroundColourId, theme::cellOff);
    slider.step = 5.0;
    slider.fineStep = 1.0;
    slider.pageStep = 20.0;
    slider.setTitle (title);
    slider.setDescription (tip);
    slider.setTooltip (tip);
    addAndMakeVisible (slider);
}

RandomizerPage::RandomizerPage (Actions actions) : callbacks (std::move (actions))
{
    setTitle ("Randomizer");
    options = callbacks.getOptions ? callbacks.getOptions() : RandomizerOptions();
    generator = callbacks.getGenerator ? callbacks.getGenerator() : Settings::Generator();

    // --- the mode, the amount, ALL and the seed ---------------------------------------------------------------------------------------
    randomizeMode = &makeButton ("RANDOMIZE", "RANDOMIZE: make new values for the modules (keeping their types unless CHANGE TYPES is on)",
                                 [this] { return ! generator.mutate; }, [this] { setMutateMode (false); }, theme::accent, 11.0f);
    mutateMode = &makeButton ("MUTATE", "MUTATE: take whole modules and patterns from other presets of your library (see the OPTIONS tab for where from)",
                              [this] { return generator.mutate; }, [this] { setMutateMode (true); }, theme::accent, 11.0f);

    amountLabel = &makeLabel ({}, theme::textSecondary, 11.0f, true);
    setUpSlider (amountSlider, 0.0, kSliderMax, "Amount", "RANDOMIZE: how far the values move towards fresh ones. MUTATE: how likely each module is to be replaced and how much of a pattern changes");
    amountSlider.setDoubleClickReturnValue (true, 100.0);
    amountSlider.onValueChange = [this]
    {
        if (! syncing) { options.amount = static_cast<float> (amountSlider.getValue() / kSliderMax); commit(); }
    };

    allButton = &makeButton ("RANDOMIZE ALL", "Change every module that is not locked (one undo step). The RND / MUT button in the toolbar does the same",
                             [] { return true; }, [this] { runAll(); }, theme::accent, 12.0f);
    allButton->accessibleToggle = false;

    seedLabel = &makeLabel ("SEED", theme::textSecondary, 10.5f, true);
    seedBox.setMultiLine (false);
    seedBox.setReturnKeyStartsNewLine (false);
    seedBox.setInputRestrictions (18, "0123456789");
    seedBox.setTextToShowWhenEmpty ("new each time", theme::textDim);
    seedBox.setFont (UltraGateLookAndFeel::bodyFont());
    seedBox.setTitle ("Seed");
    seedBox.setDescription ("The seed to use. Empty: a new seed every time");
    seedBox.setTooltip ("Empty: a new seed every time. A number: the same result every time on the same sound and options");
    seedBox.onReturnKey = [this] { runAll(); };
    addAndMakeVisible (seedBox);

    useSeedButton = &makeButton ("USE LAST", "Put the seed of the last result in the box, to make that result again",
                                 [] { return false; }, [this]
                                 {
                                     if (shownSeed != 0)
                                         seedBox.setText (juce::String (static_cast<juce::int64> (shownSeed)), juce::dontSendNotification);
                                 }, theme::accent);
    useSeedButton->accessibleToggle = false;
    useSeedButton->isButtonEnabled = [this] { return shownSeed != 0; };

    // --- the tabs ---------------------------------------------------------------------------------------------------------------------
    modulesTabButton = &makeButton ("MODULES", "The modules: a circle changes one module, an icon a group, a lock keeps a module out of ALL",
                                    [this] { return tab == modulesTab; }, [this] { showTab (modulesTab); }, theme::accent, 11.0f);
    optionsTabButton = &makeButton ("OPTIONS", "The style, the pattern options, and for MUTATE where the presets to take from come from",
                                    [this] { return tab == optionsTab; }, [this] { showTab (optionsTab); }, theme::accent, 11.0f);

    // --- MODULES ----------------------------------------------------------------------------------------------------------------------
    buildTree();

    resultHeading = &makeLabel ("LAST RESULT", theme::textSecondary, 10.5f, true);
    resultLabel.setFont (UltraGateLookAndFeel::uiFont (11.0f, false));
    resultLabel.setColour (juce::Label::textColourId, theme::textSecondary);
    resultLabel.setBorderSize ({});
    resultLabel.setJustificationType (juce::Justification::topLeft);
    resultLabel.setTitle ("Last result");
    addAndMakeVisible (resultLabel);

    // --- OPTIONS ----------------------------------------------------------------------------------------------------------------------
    styleLabel = &makeLabel ("STYLE   (any number; none: the usual ranges). MUTATE takes from presets of these categories", theme::textSecondary, 10.5f, true);
    for (int s = 0; s < kNumStyles; ++s)
        styleButtons[static_cast<size_t> (s)] = &makeButton (kStyleNames[s], juce::String ("Use ") + kStyleNames[s] + " as a reference. Any number can be chosen; none: the usual ranges. MUTATE only takes from presets of these categories",
                                                             [this, s] { return ((options.styles >> s) & 1u) != 0u; }, [this, s] { toggleStyle (s); }, theme::accent, 9.5f);

    typesButton = &makeButton ("CHANGE TYPES", "RANDOMIZE: also change the types: filter and mod type, delay sync and multiplier, LFO sync, and the effect on / off switches. Off: the types stay",
                               [this] { return options.changeTypes; }, [this] { options.changeTypes = ! options.changeTypes; commit(); }, theme::accent);
    reachButton = &makeButton ("REACH: TYPICAL", "RANDOMIZE: TYPICAL stays near the ranges of the reference programs. WIDE explores further (the safety limits always hold)",
                               [this] { return options.reach == Reach::wide; }, [this] { options.reach = options.reach == Reach::wide ? Reach::typical : Reach::wide; commit(); },
                               theme::accent);
    reachButton->getText = [this] { return juce::String (options.reach == Reach::wide ? "REACH: WIDE" : "REACH: TYPICAL"); };
    euclidButton = &makeButton ("EUCLIDEAN", "RANDOMIZE: spread the steps evenly (with a random start) instead of by chance",
                                [this] { return options.euclidean; }, [this] { options.euclidean = ! options.euclidean; commit(); }, theme::accent);
    combineButton = &makeButton ("COMBINE", "RANDOMIZE: how several chosen styles are combined",
                                 [] { return false; }, [this]
                                 {
                                     options.combine = static_cast<Combine> ((static_cast<int> (options.combine) + 1) % 3);
                                     commit();
                                 }, theme::accent);
    combineButton->accessibleToggle = false;
    combineButton->getText = [this] { return juce::String ("COMBINE: ") + kCombineNames[static_cast<int> (options.combine)]; };

    learnButton = &makeButton ("LEARN FROM MY LIBRARY", "RANDOMIZE: a chosen style uses ranges learned from your own presets of that category (at least 8 of them) instead of the built-in ones. It needs a STYLE",
                               [this] { return options.learn; }, [this] { options.learn = ! options.learn; commit(); updateLearnNote (true); }, theme::accent);
    learnNote = &makeLabel ({}, theme::textDim, 10.5f, false);
    learnNote->setJustificationType (juce::Justification::topLeft);

    densityLabel = &makeLabel ({}, theme::textSecondary, 11.0f, true);
    densityAuto = &makeButton ("AUTO", "AUTO: the density comes from the style. Move the slider to choose one",
                               [this] { return options.density < 0.0f; }, [this] { options.density = options.density < 0.0f ? 0.5f : -1.0f; commit(); }, theme::accent);
    setUpSlider (densitySlider, 0.0, kSliderMax, "Density", "RANDOMIZE: the chance that a step is on");
    densitySlider.onValueChange = [this]
    {
        if (! syncing) { options.density = static_cast<float> (densitySlider.getValue() / kSliderMax); commit(); }
    };

    accentLabel = &makeLabel ({}, theme::textSecondary, 11.0f, true);
    setUpSlider (accentSlider, 0.0, kSliderMax, "Accent", "RANDOMIZE: how much likelier the steps on a beat of the time signature are");
    accentSlider.setDoubleClickReturnValue (true, 50.0);
    accentSlider.onValueChange = [this]
    {
        if (! syncing) { options.accent = static_cast<float> (accentSlider.getValue() / kSliderMax); commit(); }
    };

    tiesLabel = &makeLabel ({}, theme::textSecondary, 11.0f, true);
    tiesAuto = &makeButton ("AUTO", "AUTO: the chance of a tie comes from the style. Move the slider to choose one",
                            [this] { return options.ties < 0.0f; }, [this] { options.ties = options.ties < 0.0f ? 0.1f : -1.0f; commit(); }, theme::accent);
    setUpSlider (tiesSlider, 0.0, kSliderMax, "Ties", "RANDOMIZE: the chance that a step is tied");
    tiesSlider.onValueChange = [this]
    {
        if (! syncing) { options.ties = static_cast<float> (tiesSlider.getValue() / kSliderMax); commit(); }
    };

    followButton = &makeButton ("FOLLOW SELECTED", "On: ALL, RND and GENERATE BANK change the pattern that is selected (the one the grid shows). Off: the patterns that are not locked in the tree",
                                [this] { return options.selectedPatternOnly; },
                                [this]
                                {
                                    options.selectedPatternOnly = ! options.selectedPatternOnly;
                                    if (! options.selectedPatternOnly && (options.patterns & 15u) == 0u)
                                        options.patterns = 1u << (selectedPattern() - 1);   // what was changing keeps changing
                                    commit();
                                }, theme::accent);

    sourceButton = &makeButton ("SOURCE: LIBRARY", "MUTATE: where the presets to take from come from: the whole library, or only the bank of the loaded preset",
                                [] { return false; }, [this]
                                {
                                    generator.scope = generator.scope == MutateScope::library ? MutateScope::bank : MutateScope::library;
                                    commitGenerator();
                                }, theme::accent);
    sourceButton->accessibleToggle = false;
    sourceButton->getText = [this] { return juce::String (generator.scope == MutateScope::library ? "SOURCE: LIBRARY" : "SOURCE: THIS BANK"); };

    methodButton = &makeButton ("METHOD: SWAP", "MUTATE: SWAP takes each module from a preset of its own; CROSSOVER takes the modules from one partner preset",
                                [] { return false; }, [this]
                                {
                                    generator.method = generator.method == MutateMethod::swap ? MutateMethod::crossover : MutateMethod::swap;
                                    commitGenerator();
                                }, theme::accent);
    methodButton->accessibleToggle = false;
    methodButton->getText = [this] { return juce::String (generator.method == MutateMethod::swap ? "METHOD: SWAP" : "METHOD: CROSSOVER"); };

    sourceNote = &makeLabel ("MUTATE needs other presets to take from: make or import some banks, or choose another source or style.", theme::textDim, 10.5f, false);
    sourceNote->setJustificationType (juce::Justification::topLeft);

    // what applies to which mode: RANDOMIZE has the types, the reach and the pattern options; MUTATE the source and the method
    for (auto* b : { typesButton, reachButton, euclidButton, densityAuto, tiesAuto, learnButton })
        b->isButtonEnabled = [this] { return ! generator.mutate; };
    sourceButton->isButtonEnabled = [this] { return generator.mutate; };
    methodButton->isButtonEnabled = [this] { return generator.mutate; };

    generateButton = &makeButton ("GENERATE BANK...", "Make a bank of variations of the current sound with these options, as presets named prefix-01, prefix-02, ...",
                                  [] { return false; }, [this] { if (callbacks.generateBank) callbacks.generateBank(); }, theme::accent, 11.0f);
    generateButton->accessibleToggle = false;
    generateButton->isButtonEnabled = [this] { return callbacks.generateBank != nullptr; };

    // what each tab shows
    for (auto* c : std::initializer_list<juce::Component*> { groups[gateGroup].get(), groups[patternGroup].get(), groups[channel1Group].get(), groups[channel2Group].get(), resultHeading, &resultLabel })
        modulesParts.push_back (c);

    for (auto* c : std::initializer_list<juce::Component*> { styleLabel, learnButton, learnNote, typesButton, reachButton, euclidButton, combineButton, densityLabel, densityAuto, &densitySlider,
                                                              accentLabel, &accentSlider, tiesLabel, tiesAuto, &tiesSlider, followButton, sourceButton, methodButton, sourceNote })
        optionsParts.push_back (c);
    for (auto* b : styleButtons)
        optionsParts.push_back (b);

    refreshControls();
    showTab (modulesTab);
    startTimerHz (10);
}

RandomizerPage::~RandomizerPage() = default;

void RandomizerPage::buildTree()
{
    const std::vector<juce::String> five { "1", "2", "3", "4", "5" }, four { "1", "2", "3", "4" };

    groups[gateGroup] = std::make_unique<ModuleGroup> ("GATE", GroupButton::Glyph::gate, theme::cyan, five, 52);
    groups[patternGroup] = std::make_unique<ModuleGroup> ("PATTERN", GroupButton::Glyph::pattern, theme::accent, four, 0);
    groups[channel1Group] = std::make_unique<ModuleGroup> ("CHANNEL 1", GroupButton::Glyph::channel, theme::cyan, five, 38);
    groups[channel2Group] = std::make_unique<ModuleGroup> ("CHANNEL 2", GroupButton::Glyph::channel, theme::amber, five, 38);

    const char* const groupNames[4] = { "Gate", "Pattern", "Channel 1", "Channel 2" };
    const char* const groupTips[4] = { "the gate's modules", "the patterns", "the modules of channel 1", "the modules of channel 2" };

    for (int g = 0; g < 4; ++g)
    {
        auto& group = *groups[g];
        addAndMakeVisible (group);

        group.getIcon().setTitle (juce::String ("Trigger ") + groupNames[g]);
        group.getIcon().setDescription (juce::String ("Change ") + groupTips[g] + " that are not locked (all of them when the whole group is locked)");
        group.getIcon().setTooltip (group.getIcon().getDescription());
        group.getIcon().onClick = [this, g] { triggerGroup (g); };

        group.getLock().setTitle (juce::String ("Lock ") + groupNames[g]);
        group.getLock().setDescription (juce::String ("Lock or unlock all of ") + groupTips[g] + ": locked modules stay out of ALL, RND / MUT and GENERATE BANK");
        group.getLock().setTooltip (group.getLock().getDescription());
        group.getLock().onClick = [this, g] { toggleGroupLock (g); };
    }

    // the gate's five modules, the four patterns and the two channels' five modules
    for (int i = 0; i < 5; ++i)
    {
        const int module = kGateModules[i];
        groups[gateGroup]->getSlot (i).setNames ("Trigger " + moduleName (module), "Lock " + moduleName (module),
                                                 "Change just " + moduleName (module) + " (even when it is locked). " + moduleTip (module),
                                                 "Lock " + moduleName (module) + ": it stays out of ALL, RND / MUT and GENERATE BANK");
        groups[gateGroup]->getSlot (i).getTrigger().onClick = [this, module] { triggerModule (module); };
        groups[gateGroup]->getSlot (i).getLock().onClick = [this, module] { toggleModuleLock (module); };
    }

    for (int p = 1; p <= kNumPatterns; ++p)
    {
        auto& slot = groups[patternGroup]->getSlot (p - 1);
        slot.setNames ("Trigger pattern " + juce::String (p), "Lock pattern " + juce::String (p),
                       "Change just the steps and ties of pattern " + juce::String (p) + " (even when it is locked)",
                       "Lock pattern " + juce::String (p) + ": it stays out of ALL, RND / MUT and GENERATE BANK (FOLLOW SELECTED in OPTIONS must be off)");
        slot.getTrigger().onClick = [this, p] { triggerPattern (p); };
        slot.getLock().onClick = [this, p] { togglePatternLock (p); };
    }

    for (int c = 0; c < 2; ++c)
        for (int part = 0; part < rcCount; ++part)
        {
            const int module = randomModule (c, part);
            auto& slot = groups[channel1Group + c]->getSlot (part);
            slot.setNames ("Trigger " + moduleName (module), "Lock " + moduleName (module),
                           "Change just " + moduleName (module) + " (even when it is locked). " + moduleTip (module),
                           "Lock " + moduleName (module) + ": it stays out of ALL, RND / MUT and GENERATE BANK");
            slot.getTrigger().onClick = [this, module] { triggerModule (module); };
            slot.getLock().onClick = [this, module] { toggleModuleLock (module); };
        }
}

uint32_t RandomizerPage::groupMask (int group) const noexcept
{
    uint32_t mask = 0;

    switch (group)
    {
        case gateGroup:     for (const int m : kGateModules) mask |= moduleBit (m); break;
        case patternGroup:  mask = moduleBit (rmPattern); break;
        default:            for (int part = 0; part < rcCount; ++part) mask |= moduleBit (randomModule (group - channel1Group, part)); break;
    }

    return mask;
}

int RandomizerPage::styleCount() const noexcept
{
    int count = 0;
    for (int s = 0; s < kNumStyles; ++s)
        count += ((options.styles >> s) & 1u) != 0u ? 1 : 0;
    return count;
}

int RandomizerPage::selectedPattern() const
{
    return callbacks.context ? std::max (1, std::min (kNumPatterns, callbacks.context().selectedPattern)) : 1;
}

ModuleSlot* RandomizerPage::slotForModule (int module)
{
    for (int i = 0; i < 5; ++i)
        if (kGateModules[i] == module)
            return &groups[gateGroup]->getSlot (i);

    if (module >= rmFirstChannel && module < kNumRandomModules)
        return &groups[channel1Group + (module - rmFirstChannel) / rcCount]->getSlot ((module - rmFirstChannel) % rcCount);

    return nullptr;
}

ModuleSlot* RandomizerPage::slotForPattern (int pattern)
{
    return pattern >= 1 && pattern <= kNumPatterns ? &groups[patternGroup]->getSlot (pattern - 1) : nullptr;
}

ModuleGroup* RandomizerPage::groupAt (int group)
{
    return group >= 0 && group < 4 ? groups[group].get() : nullptr;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
void RandomizerPage::setMutateMode (bool mutate)
{
    generator.mutate = mutate;
    commitGenerator();
}

void RandomizerPage::toggleModuleLock (int module)
{
    options.modules ^= moduleBit (module);
    commit();
}

void RandomizerPage::togglePatternLock (int pattern)
{
    if (options.selectedPatternOnly)
        return;   // the lock is off while FOLLOW SELECTED is on

    options.patterns ^= 1u << (pattern - 1);
    commit();
}

void RandomizerPage::toggleGroupLock (int group)
{
    const auto mask = groupMask (group);

    if ((options.modules & mask) != 0u)
        options.modules &= ~mask;     // something could change: lock it all
    else
        options.modules |= mask;

    commit();
}

void RandomizerPage::toggleStyle (int style)
{
    options.styles ^= 1u << style;
    commit();
}

RandomizerPage::RunResult RandomizerPage::runWith (RandomizerOptions o)
{
    o.seed = seedBox.getText().isNotEmpty() ? static_cast<uint64_t> (seedBox.getText().getLargeIntValue()) : 0u;

    RunResult result;
    if (callbacks.run)
        result = callbacks.run (o);

    if (result.seed != 0)
        shownSeed = result.seed;

    refreshControls();
    return result;
}

void RandomizerPage::runAll()
{
    runWith (options);
}

void RandomizerPage::triggerModule (int module)
{
    auto o = options;
    o.modules = moduleBit (module);
    runWith (o);
}

void RandomizerPage::triggerPattern (int pattern)
{
    auto o = options;
    o.modules = moduleBit (rmPattern);
    o.selectedPatternOnly = false;
    o.patterns = 1u << (pattern - 1);
    runWith (o);
}

void RandomizerPage::triggerGroup (int group)
{
    auto o = options;
    const auto mask = groupMask (group);

    if (group == patternGroup)
    {
        const bool locked = (options.modules & mask) == 0u;
        auto patterns = options.selectedPatternOnly ? 1u << (selectedPattern() - 1) : options.patterns & 15u;
        if (locked || patterns == 0u)
            patterns = 15u;   // the whole group is locked: it was asked for, so all four

        o.modules = mask;
        o.selectedPatternOnly = false;
        o.patterns = patterns;
    }
    else
    {
        o.modules = (options.modules & mask) != 0u ? (options.modules & mask) : mask;
    }

    runWith (o);
}

void RandomizerPage::commit()
{
    if (callbacks.setOptions)
        callbacks.setOptions (options);

    updateLearnNote();
    refreshControls();
}

void RandomizerPage::commitGenerator()
{
    if (callbacks.setGenerator)
        callbacks.setGenerator (generator);

    updateLearnNote();
    refreshControls();
}

void RandomizerPage::showTab (int newTab)
{
    tab = newTab == optionsTab ? optionsTab : modulesTab;

    for (auto* c : modulesParts)
        c->setVisible (tab == modulesTab);

    for (auto* c : optionsParts)
        c->setVisible (tab == optionsTab);

    if (tab == optionsTab)
        updateLearnNote (true);

    refreshControls();
    resized();
    repaint();
}

void RandomizerPage::updateLearnNote (bool reread)
{
    if (reread && callbacks.learnedSummary)
        learnedText = callbacks.learnedSummary();

    juce::String text;

    if (generator.mutate)
        text = "MUTATE takes from your presets already (see SOURCE).";
    else if (! options.learn)
        text = "Off: each style uses its built-in ranges.";
    else if (options.styles == 0u)
        text = "Choose a STYLE: the ranges are learned for the styles you choose.";
    else
        text = learnedText;

    learnNote->setText (text, juce::dontSendNotification);
}

void RandomizerPage::refreshSlots()
{
    RandomizerValues values {};
    if (callbacks.currentValues)
        values = callbacks.currentValues();
    else
        for (int i = 0; i < kNumParams; ++i)
            values[static_cast<size_t> (i)] = defaultValue (i);

    shownValues = values;
    haveValues = true;

    const auto context = callbacks.context ? callbacks.context() : RandomizerContext();

    for (const int m : kGateModules)
    {
        auto* slot = slotForModule (m);
        slot->setSummary (describeModule (values, m));
        slot->setLocked ((options.modules & moduleBit (m)) == 0u);
    }

    for (int m = rmFirstChannel; m < kNumRandomModules; ++m)
    {
        auto* slot = slotForModule (m);
        slot->setSummary (describeModule (values, m));
        slot->setLocked ((options.modules & moduleBit (m)) == 0u);
    }

    const int selected = std::max (1, std::min (kNumPatterns, context.selectedPattern));
    shownSelected = selected;
    const bool patternsLocked = (options.modules & moduleBit (rmPattern)) == 0u;

    for (int p = 1; p <= kNumPatterns; ++p)
    {
        auto* slot = slotForPattern (p);
        auto summary = describePattern (values, context, p);
        slot->setSummary (summary);

        if (options.selectedPatternOnly)
        {
            slot->setLocked (patternsLocked || p != selected);
            slot->setLockEnabled (false);
        }
        else
        {
            slot->setLocked (patternsLocked || ((options.patterns >> (p - 1)) & 1u) == 0u);
            slot->setLockEnabled (true);
        }
    }

    for (int g = 0; g < 4; ++g)
    {
        const auto mask = groupMask (g);
        const auto included = options.modules & mask;
        groups[g]->getLock().setState (included == 0u ? LockButton::State::locked : (included == mask ? LockButton::State::unlocked : LockButton::State::mixed));
    }
}

void RandomizerPage::refreshControls()
{
    if (callbacks.lastSeed && callbacks.lastSeed() != 0)
        shownSeed = callbacks.lastSeed();

    resultLabel.setText (callbacks.lastMessage && callbacks.lastMessage().isNotEmpty() ? callbacks.lastMessage()
                                                                                        : juce::String ("Nothing yet: use the big button, or click a circle or an icon."),
                         juce::dontSendNotification);

    for (auto* b : buttons)
        b->refresh();

    const bool mutate = generator.mutate;
    allButton->getText = [mutate] { return juce::String (mutate ? "MUTATE ALL" : "RANDOMIZE ALL"); };
    allButton->refresh();

    syncing = true;
    amountSlider.setValue (options.amount * kSliderMax, juce::dontSendNotification);
    densitySlider.setValue (options.density < 0.0f ? 50.0 : options.density * kSliderMax, juce::dontSendNotification);
    accentSlider.setValue (options.accent * kSliderMax, juce::dontSendNotification);
    tiesSlider.setValue (options.ties < 0.0f ? 10.0 : options.ties * kSliderMax, juce::dontSendNotification);
    syncing = false;

    amountLabel->setText ((mutate ? "DIVERGENCE   " : "AMOUNT   ") + percentText (options.amount * kSliderMax), juce::dontSendNotification);
    densityLabel->setText ("DENSITY   " + (options.density < 0.0f ? juce::String ("auto") : percentText (options.density * kSliderMax)), juce::dontSendNotification);
    accentLabel->setText ("ACCENT   " + percentText (options.accent * kSliderMax), juce::dontSendNotification);
    tiesLabel->setText ("TIES   " + (options.ties < 0.0f ? juce::String ("auto") : percentText (options.ties * kSliderMax)), juce::dontSendNotification);
    combineButton->setTooltip (kCombineTips[static_cast<int> (options.combine)]);

    // what applies to which mode: RANDOMIZE has the types, the reach and the pattern options; MUTATE the source and the method
    for (auto* s : { &densitySlider, &accentSlider, &tiesSlider })
    {
        s->setEnabled (! mutate);
        s->setAlpha (mutate ? 0.35f : 1.0f);
    }

    for (auto* l : { densityLabel, accentLabel, tiesLabel })
        l->setColour (juce::Label::textColourId, mutate ? theme::textDim : theme::textSecondary);

    combineButton->isButtonEnabled = [this] { return ! generator.mutate && styleCount() >= 2; };
    combineButton->refresh();
    sourceNote->setVisible (tab == optionsTab && mutate);

    refreshSlots();
    repaint();
}

void RandomizerPage::timerCallback()
{
    // the toolbar's RND / MUT button, an undo, a preset load or a knob may have changed what is shown
    bool changed = false;

    if (callbacks.lastSeed && callbacks.lastSeed() != 0 && callbacks.lastSeed() != shownSeed)
        changed = true;

    if (callbacks.currentValues && (! haveValues || callbacks.currentValues() != shownValues))
        changed = true;

    if (selectedPattern() != shownSelected)
        changed = true;

    if (changed)
        refreshControls();
}

void RandomizerPage::resized()
{
    auto area = getLocalBounds();

    // splits a row into n cells of equal width
    const auto equal = [] (juce::Rectangle<int> row, int n, int gap)
    {
        std::vector<juce::Rectangle<int>> cells;
        const int width = (row.getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i)
        {
            cells.push_back (row.removeFromLeft (width));
            row.removeFromLeft (gap);
        }
        return cells;
    };

    // the mode and the amount
    {
        auto row = area.removeFromTop (28);
        randomizeMode->setBounds (row.removeFromLeft (112));
        row.removeFromLeft (4);
        mutateMode->setBounds (row.removeFromLeft (92));
        row.removeFromLeft (18);
        amountLabel->setBounds (row.removeFromLeft (136));
        amountSlider.setBounds (row.withTrimmedRight (4));
        area.removeFromTop (8);
    }

    // ALL and the seed
    {
        auto row = area.removeFromTop (30);
        allButton->setBounds (row.removeFromLeft (176));
        row.removeFromLeft (14);
        seedLabel->setBounds (row.removeFromLeft (36));
        seedBox.setBounds (row.removeFromLeft (124).withSizeKeepingCentre (124, 26));
        row.removeFromLeft (6);
        useSeedButton->setBounds (row.removeFromLeft (76).withSizeKeepingCentre (76, kRowHeight));
        area.removeFromTop (10);
    }

    // the tabs
    {
        auto row = area.removeFromTop (26);
        modulesTabButton->setBounds (row.removeFromLeft (120));
        row.removeFromLeft (6);
        optionsTabButton->setBounds (row.removeFromLeft (120));
        area.removeFromTop (10);
    }

    generateButton->setBounds (area.removeFromBottom (28));
    area.removeFromBottom (8);

    if (tab == modulesTab)
    {
        // the gate column is a little wider: its module names and states are longer
        const int gap = 10, usable = area.getWidth() - 2 * gap, gateWidth = usable * 38 / 100, channelWidth = (usable - gateWidth) / 2;
        auto col1 = area.removeFromLeft (gateWidth);
        area.removeFromLeft (gap);
        auto col2 = area.removeFromLeft (channelWidth);
        area.removeFromLeft (gap);
        auto col3 = area.removeFromLeft (channelWidth);

        groups[gateGroup]->setBounds (col1.removeFromTop (groups[gateGroup]->preferredHeight()));
        col1.removeFromTop (8);
        groups[patternGroup]->setBounds (col1.removeFromTop (groups[patternGroup]->preferredHeight()));

        groups[channel1Group]->setBounds (col2.removeFromTop (groups[channel1Group]->preferredHeight()));
        groups[channel2Group]->setBounds (col3.removeFromTop (groups[channel2Group]->preferredHeight()));

        // the last result under the two channels
        auto result = col2.getUnion (col3);
        result.removeFromTop (12);
        resultHeading->setBounds (result.removeFromTop (16));
        resultLabel.setBounds (result.withTrimmedBottom (4));
        return;
    }

    // OPTIONS
    styleLabel->setBounds (area.removeFromTop (16));
    area.removeFromTop (2);
    for (size_t row = 0; row < 2; ++row)
    {
        const auto cells = equal (area.removeFromTop (kRowHeight), 7, kGap);
        for (size_t i = 0; i < 7; ++i)
            styleButtons[row * 7 + i]->setBounds (cells[i]);
        area.removeFromTop (kGap + 2);
    }

    area.removeFromTop (6);

    {
        auto row = area.removeFromTop (30);
        learnButton->setBounds (row.removeFromLeft (190).removeFromTop (kRowHeight));
        row.removeFromLeft (10);
        learnNote->setBounds (row);
        area.removeFromTop (kGap);
    }

    {
        const auto cells = equal (area.removeFromTop (kRowHeight), 4, kGap);
        typesButton->setBounds (cells[0]);
        reachButton->setBounds (cells[1]);
        euclidButton->setBounds (cells[2]);
        combineButton->setBounds (cells[3]);
        area.removeFromTop (kGap + 4);
    }

    // a label, an optional AUTO button and a slider
    const auto sliderRow = [&] (juce::Label& label, StateButton* autoButton, NudgeSlider& slider)
    {
        auto r = area.removeFromTop (kRowHeight);
        label.setBounds (r.removeFromLeft (150));
        if (autoButton != nullptr)
            autoButton->setBounds (r.removeFromLeft (50));
        else
            r.removeFromLeft (50);
        r.removeFromLeft (8);
        slider.setBounds (r.withTrimmedRight (4));
        area.removeFromTop (kGap + 2);
    };

    sliderRow (*densityLabel, densityAuto, densitySlider);
    sliderRow (*accentLabel, nullptr, accentSlider);
    sliderRow (*tiesLabel, tiesAuto, tiesSlider);

    area.removeFromTop (8);

    {
        const auto cells = equal (area.removeFromTop (kRowHeight), 3, kGap);
        followButton->setBounds (cells[0]);
        sourceButton->setBounds (cells[1]);
        methodButton->setBounds (cells[2]);
        area.removeFromTop (kGap + 2);
    }

    sourceNote->setBounds (area.removeFromTop (std::min (area.getHeight(), 30)));
}
} // namespace ug

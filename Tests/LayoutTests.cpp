// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- main page layout: the cards, their slots and the bands (MainLayout.h) --------------------------------------------------
void testMainPageLayout (const TestEnv&)
{
    namespace L = ug::layout;
    using Rect = L::Rect;

    const auto allInside = [] (const Rect& outer, const std::vector<Rect>& items)
    {
        for (const auto& r : items)
            if (r.isEmpty() || ! outer.contains (r))
                return false;
        return true;
    };
    const auto noOverlap = [] (const std::vector<Rect>& items)
    {
        for (size_t i = 0; i < items.size(); ++i)
            for (size_t j = i + 1; j < items.size(); ++j)
                if (items[i].intersects (items[j]))
                    return false;
        return true;
    };

    const Rect page (0, 0, UltraGateAudioProcessorEditor::kDesignWidth, UltraGateAudioProcessorEditor::kDesignHeight);
    const Rect toolbar (4, L::kToolbarY, L::kToolbarWidth, L::kToolbarHeight);
    const Rect footer (0, L::kFooter.y, page.getWidth(), L::kFooter.height);

    // the cards: inside the page, clear of each other and of the toolbar, the footer and the controls row
    std::vector<Rect> cards { L::gateKnobCard(), L::stepCard() };
    for (int chain = 0; chain < 2; ++chain)
        for (int column = 0; column < L::kFxColumnCount; ++column)
            cards.push_back (L::fxCard (chain, column));

    std::vector<Rect> everything = cards;
    everything.push_back (toolbar);
    everything.push_back (footer);
    everything.push_back (L::macroStrip());
    everything.push_back (L::transportBar());
    everything.push_back (Rect (0, L::kControlsBand.y, page.getWidth(), L::kControlsBand.height));
    CHECK (allInside (page, cards) && allInside (page, { L::macroStrip(), L::transportBar() }) && noOverlap (everything));
    CHECK (L::kControlsBand.y + L::kControlsBand.height <= L::kGateBand.y
           && L::kGateBand.y + L::kGateBand.height <= L::kChainBands[0].y
           && L::kChainBands[0].y + L::kChainBands[0].height <= L::kChainBands[1].y
           && L::kChainBands[1].y + L::kChainBands[1].height <= L::kMacroBand.y
           && L::kMacroBand.y + L::kMacroBand.height <= L::kTransport.y
           && L::kTransport.y + L::kTransport.height <= L::kFooter.y);
    CHECK (L::fxCard (0, 0).getWidth() == L::kFxColumns[0].width && L::fxCard (1, 4) == Rect (640, 386, 156, 190));

    // the window is 620 plus the macro strip for one row of steps; a second row makes the grid and the window kSecondRowExtra taller, and
    // the steps and ties 30% shorter (the timing strip lives in the step card)
    static_assert (UltraGateAudioProcessorEditor::kDesignHeight == 620 + L::kMacroBandHeight && UltraGateAudioProcessorEditor::kDesignHeight == 654);
    static_assert (UltraGateAudioProcessorEditor::kDesignHeightTwoRows == 654 + L::kSecondRowExtra);
    static_assert (L::kGateBand.height == 102 && L::kChainBands[0].y == 188 && L::kFooter.y == 601 + L::kMacroBandHeight);
    static_assert (ug::StepGridComponent::kHeight == 70 && ug::StepGridComponent::kTwoRowsExtra == L::kSecondRowExtra);

    // the open timing panel starts where the strip is, spans the page, and stays on it, over the top of channel 1 and nothing below it
    for (const int e : { 0, L::kSecondRowExtra })
    {
        CHECK (L::timingPanel (e).getPosition().y == L::timingStrip (e).getY() && L::timingPanel (e).getWidth() > L::timingStrip (e).getWidth());
        CHECK (L::timingPanel (e).getBottom() <= L::kChainBands[1].y + e && L::timingPanel (e).getBottom() > L::kChainBands[0].y + e);
    }

    // the widgets of every card stay inside it and do not overlap, in both chains
    for (int column = 0; column < L::kFxColumnCount; ++column)
    {
        const Rect card = L::fxCard (0, column).withZeroOrigin();
        std::vector<Rect> slots;

        if (column == L::delayColumn || column == L::filterColumn || column == L::modColumn)
        {
            slots.push_back (L::slot::header());
            for (int i = 0; i < 3; ++i)
                slots.push_back (L::slot::knobOfThree (i));

            if (column == L::delayColumn)
                slots.insert (slots.end(), { L::slot::syncButton(), L::slot::timeButton(), L::slot::doubleButton(), L::slot::dotButton() });
            else
                for (int k = 0; k < 3; ++k)
                    slots.push_back (L::slot::typeButton (k));
        }
        else if (column == L::eqColumn)
        {
            slots.push_back (L::slot::header());
            for (int c = 0; c < 2; ++c)
                for (int r = 0; r < 2; ++r)
                    slots.push_back (L::slot::eqKnob (c, r));
        }
        else
        {
            for (int c = 0; c < 2; ++c)
                for (int r = 0; r < 2; ++r)
                    slots.push_back (L::slot::channelKnob (c, r));

            slots.push_back (L::slot::lfoSyncButton());
            slots.push_back (L::slot::lfoLengthButton());
        }

        CHECK (allInside (card, slots) && noOverlap (slots));
        CHECK (L::inCard (1, column, slots[0]) == slots[0].translated (L::fxCard (1, column).getX(), L::fxCard (1, column).getY()));
    }

    // the gate band: knobs in their card; the grid, its legend and the pattern strips in theirs
    std::vector<Rect> gateKnobs;
    for (int c = 0; c < 2; ++c)
        for (int r = 0; r < 2; ++r)
            gateKnobs.push_back (L::gateKnob (c, r));
    // (the two knob columns overlap by 2 px, as they always have: 52 px wide on a 50 px pitch)
    const auto gateKnobOverlap = L::gateKnob (0, 0).getRight() - L::gateKnob (1, 0).getX();
    CHECK (allInside (L::gateKnobCard(), gateKnobs) && gateKnobOverlap >= 0 && gateKnobOverlap <= 2
           && L::gateKnob (0, 0).getBottom() <= L::gateKnob (0, 1).getY());

    const Rect stepGrid (L::stepGridOrigin().x, L::stepGridOrigin().y, ug::StepGridComponent::kWidth, ug::StepGridComponent::kHeight);
    const Rect strips (L::patternStripsOrigin().x, L::patternStripsOrigin().y, ug::PatternPreviewComponent::kWidth, ug::PatternPreviewComponent::kHeight);
    const std::vector<Rect> inStepCard { stepGrid, L::timingStrip(), strips };
    CHECK (allInside (L::stepCard(), inStepCard) && noOverlap (inStepCard));

    // with a second row: the gate band is taller, the grid, the strip and the knobs go with it, and the chains move down by as much
    {
        const int e = L::kSecondRowExtra;
        const Rect grid2 (L::stepGridOrigin().x, L::stepGridOrigin().y, ug::StepGridComponent::kWidth, ug::StepGridComponent::kHeightTwoRows);
        const Rect strips2 (L::patternStripsOrigin (e).x, L::patternStripsOrigin (e).y, ug::PatternPreviewComponent::kWidth, ug::PatternPreviewComponent::kHeight);
        const std::vector<Rect> inStepCard2 { grid2, L::timingStrip (e), strips2 };
        CHECK (allInside (L::stepCard (e), inStepCard2) && noOverlap (inStepCard2));
        CHECK (L::stepCard (e).getBottom() == L::stepCard().getBottom() + e && L::stepCard (e).getBottom() <= L::kChainBands[0].y + e);

        std::vector<Rect> knobs2;
        for (int c = 0; c < 2; ++c)
            for (int r = 0; r < 2; ++r)
                knobs2.push_back (L::gateKnob (c, r, e));
        CHECK (allInside (L::gateKnobCard (e), knobs2) && L::gateKnob (0, 0, e).getBottom() <= L::gateKnob (0, 1, e).getY());
    }

    // the controls row: nothing overlaps, and everything is on the page and in the row's band or just beside it
    std::vector<Rect> controls { L::patternCaption(), L::modeCaption(), L::modeButton(), L::routeCaption(), L::routeButton(),
                                 L::autoButton(), L::midiButton() };
    for (int n = 1; n <= ug::kNumPatterns; ++n)
        controls.push_back (L::patternButton (n));
    CHECK (allInside (Rect (0, L::kControlsBand.y, page.getWidth(), L::kControlsBand.height), controls) && noOverlap (controls));

    // the footer: version and status side by side, inside it; the meters are two rows tall, to the right of them and of the transport row, inside the page
    const Rect meters (L::footerMeters().x, L::footerMeters().y, ug::LevelMeterComponent::kWidth, ug::LevelMeterComponent::kHeight);
    const std::vector<Rect> footerParts { L::footerVersion(), L::footerStatus() };
    const std::vector<Rect> footerAndMeters { L::footerVersion(), L::footerStatus(), meters, L::transportBar() };
    CHECK (allInside (footer.withHeight (footer.getHeight() + 2), footerParts) && noOverlap (footerAndMeters));
    CHECK (page.contains (meters) && meters.getBottom() <= L::kFooter.y + L::kFooter.height + 2 && meters.getY() >= L::kPanelBottom);
    CHECK (L::kPanelTop >= toolbar.getBottom() && L::kPanelBottom <= L::kFooter.y);
}

// ---- UI follow-ups: undo across pattern switching, strips, dividers, button reset, wording (3.1 to 3.7) ------------------------
void testUiFollowUps (const TestEnv& env)
{
    const auto& settingsFile = env.settingsFile;

    // wording: "Channel 1", and "step" only for exactly one
    const juce::String arrow { juce::CharPointer_UTF8 (" \xE2\x86\x92 ") };
    const auto plain = [] (int index, float value) { return ug::formatParameterValue (index, value); };
    CHECK (ug::describeParameterChange (ug::idx::chain (1, ug::idx::filterCutoff), 0.2f, 0.4f, plain).startsWith ("Channel 2 Filter Cutoff: "));
    CHECK (ug::parameterName (ug::idx::chain (0, ug::idx::delayTime)) == "Ch1 Delay Time");     // the host still sees the short name
    CHECK (ug::formatParameterValue (ug::idx::attack, 1.0f) == "1.00 step" && ug::formatParameterValue (ug::idx::attack, 0.5f) == "0.50 steps");
    CHECK (ug::formatParameterValue (ug::idx::decay, 0.5f) == "1.00 step" && ug::formatParameterValue (ug::idx::decay, 1.0f) == "2.00 steps");

    // undoing a step edit after the pattern changed: the edited pattern's cell changes, nothing else does
    {
        UltraGateAudioProcessor proc;
        ug::StepGridComponent grid (proc.apvts, proc.currentStep, proc.undoHistory);

        for (int p = 1; p <= ug::kNumPatterns; ++p)
            for (int n = 1; n <= ug::kMaxSteps; ++n)
            {
                setParam (proc, ug::idx::patternStep (p, n), 0.0f);                                     // empty patterns to edit
                setParam (proc, ug::idx::patternTie (p, n), 0.0f);
            }

        setParam (proc, ug::idx::activePattern, 0.2f);                                          // pattern 2 is in the grid
        CHECK (getParam (proc, ug::idx::patternStep (2, 3)) < 0.5f);
        grid.beginStroke (false, 3, false, false);
        grid.endStroke();                                                                       // step 3 on, in pattern 2
        CHECK (getParam (proc, ug::idx::patternStep (2, 3)) > 0.5f && getParam (proc, ug::idx::patternStep (1, 3)) < 0.5f);

        // AUTO switching moves on to pattern 3, which has its own step 5
        setParam (proc, ug::idx::patternStep (3, 5), 1.0f);
        setParam (proc, ug::idx::activePattern, 0.3f);

        CHECK (proc.undoHistory.undo());
        CHECK (getParam (proc, ug::idx::patternStep (2, 3)) < 0.5f);                            // pattern 2 lost step 3
        CHECK (getParam (proc, ug::idx::patternStep (3, 5)) > 0.5f);                            // pattern 3 is untouched
        CHECK (proc.undoHistory.redo());
        CHECK (getParam (proc, ug::idx::patternStep (2, 3)) > 0.5f && getParam (proc, ug::idx::patternStep (3, 5)) > 0.5f);

        // a tie, in the pattern that is in the grid now
        setParam (proc, ug::idx::activePattern, 0.4f);
        grid.beginStroke (true, 7, false, false);
        grid.endStroke();
        CHECK (getParam (proc, ug::idx::patternTie (4, 7)) > 0.5f && getParam (proc, ug::idx::patternTie (3, 7)) < 0.5f);
        setParam (proc, ug::idx::activePattern, 0.1f);                                          // undone while pattern 1 is in the grid
        CHECK (proc.undoHistory.undo() && getParam (proc, ug::idx::patternTie (4, 7)) < 0.5f);
        CHECK (proc.undoHistory.redo() && getParam (proc, ug::idx::patternTie (4, 7)) > 0.5f);
    }

    // the pattern strips: which strip a position belongs to, and the selection callback
    {
        using Preview = ug::PatternPreviewComponent;
        CHECK (Preview::patternAt ({ 0, 5 }) == 1 && Preview::patternAt ({ 71, 5 }) == 1 && Preview::patternAt ({ 72, 5 }) == 0);   // the gap
        CHECK (Preview::patternAt ({ 74, 0 }) == 2 && Preview::patternAt ({ 3 * 74 + 10, 15 }) == 4);
        CHECK (Preview::patternAt ({ 295, 5 }) == 0 && Preview::patternAt ({ -1, 5 }) == 0);
        CHECK (Preview::patternAt ({ 10, -1 }) == 0 && Preview::patternAt ({ 10, Preview::kHeight }) == 0);

        UltraGateAudioProcessor proc;
        Preview preview (proc.apvts);
        int selected = 0;
        preview.onSelect = [&selected] (int pattern) { selected = pattern; };
        CHECK (preview.selectAt ({ 80, 8 }) && selected == 2);
        selected = 0;
        CHECK (! preview.selectAt ({ 73, 8 }) && selected == 0);
    }

    // a strip of a 32-step pattern has two lines of 16, one of a shorter pattern one line; every cell stays inside the strip
    {
        using Preview = ug::PatternPreviewComponent;
        const juce::Rectangle<float> strip (12.0f, 0.0f, 57.5f, static_cast<float> (Preview::kHeight));   // the label, then up to 3 px before the outline's edge
        const auto first = Preview::stepCell (16, 0), last = Preview::stepCell (16, 15);
        CHECK (Preview::stepCell (32, 0) .getX() == first.getX() && Preview::stepCell (32, 16).getX() == first.getX());   // 17 is under 1
        CHECK (Preview::stepCell (32, 15).getX() == last.getX() && Preview::stepCell (32, 31).getX() == last.getX());
        CHECK (Preview::stepCell (32, 16).getY() > Preview::tieCell (32, 0).getBottom());     // the second line starts under the first line's ties
        CHECK (Preview::stepCell (16, 0).getY() == 3.0f && Preview::tieCell (16, 0).getY() == 11.0f);   // one line: as before

        for (const int cells : { 16, 32 })
            for (int n = 0; n < cells; ++n)
                CHECK (strip.contains (Preview::stepCell (cells, n)) && strip.contains (Preview::tieCell (cells, n))
                       && Preview::tieCell (cells, n).getBottom() <= Preview::kHeight
                       && ! Preview::stepCell (cells, n).intersects (Preview::tieCell (cells, n)));

        CHECK (Preview::tieCell (16, 5).getX() == Preview::stepCell (16, 5).getX() + Preview::kTieShift);   // ties are shifted to the right, as in the grid
        CHECK (Preview::tieCell (32, 20).getX() == Preview::stepCell (32, 20).getX() + Preview::kTieShift);
    }

    // the strips show every pattern as it is; the sequencer's pattern only decides which one is bright
    {
        UltraGateAudioProcessor proc;
        std::atomic<int> live { 1 };
        ug::PatternPreviewComponent preview (proc.apvts, &live);

        for (int p = 1; p <= ug::kNumPatterns; ++p)
            for (int n = 1; n <= ug::kMaxSteps; ++n)
            {
                setParam (proc, ug::idx::patternStep (p, n), 0.0f);
                setParam (proc, ug::idx::patternTie (p, n), 0.0f);
            }

        setParam (proc, ug::idx::patternStep (1, 1), 1.0f);
        setParam (proc, ug::idx::patternStep (2, 4), 1.0f);
        setParam (proc, ug::idx::patternTie (2, 4), 1.0f);
        setParam (proc, ug::idx::activePattern, 0.2f);                                          // pattern 2 is selected, not yet playing
        preview.refresh();
        CHECK (preview.getShownSteps (1) == 1u && preview.getShownSteps (2) == (1u << 3) && preview.getShownTies (2) == (1u << 3));
        CHECK (preview.getShownSteps (3) == 0u && preview.getShownSteps (4) == 0u);

        live = 2;                                                                               // the sequencer switched: the steps stay where they are
        setParam (proc, ug::idx::patternStep (2, 10), 1.0f);
        preview.refresh();
        CHECK (preview.getShownSteps (2) == ((1u << 3) | (1u << 9)) && preview.getShownSteps (1) == 1u);

        ug::PatternPreviewComponent alone (proc.apvts);                                         // no source: the selected one is assumed to play
        alone.refresh();
        CHECK (alone.getShownSteps (2) == ((1u << 3) | (1u << 9)));
    }

    // the grid shows and edits the selected pattern at once, whatever the sequencer plays
    {
        UltraGateAudioProcessor proc;
        ug::StepGridComponent grid (proc.apvts, proc.currentStep, proc.undoHistory);

        for (int p = 1; p <= ug::kNumPatterns; ++p)
            for (int n = 1; n <= ug::kMaxSteps; ++n)
            {
                setParam (proc, ug::idx::patternStep (p, n), 0.0f);
                setParam (proc, ug::idx::patternTie (p, n), 0.0f);
            }

        setParam (proc, ug::idx::patternStep (1, 1), 1.0f);
        setParam (proc, ug::idx::patternStep (3, 3), 1.0f);
        setParam (proc, ug::idx::patternStep (3, 7), 1.0f);
        CHECK (grid.cellIsOn (false, 1) && ! grid.cellIsOn (false, 3));

        setParam (proc, ug::idx::activePattern, 0.3f);                                          // select pattern 3
        CHECK (grid.cellIsOn (false, 3) && grid.cellIsOn (false, 7) && ! grid.cellIsOn (false, 1));

        grid.beginStroke (false, 4, false, false);
        grid.endStroke();                                                                       // an edit goes to pattern 3
        CHECK (getParam (proc, ug::idx::patternStep (3, 4)) > 0.5f && getParam (proc, ug::idx::patternStep (1, 4)) < 0.5f && grid.cellIsOn (false, 4));
        grid.beginStroke (true, 2, false, false);
        grid.endStroke();
        CHECK (getParam (proc, ug::idx::patternTie (3, 2)) > 0.5f && grid.cellIsOn (true, 2));
        grid.beginStroke (false, 3, false, true);                                               // shift+click: the whole row
        grid.endStroke();
        CHECK (! grid.cellIsOn (false, 3) && ! grid.cellIsOn (false, 4) && ! grid.cellIsOn (false, 7));   // step 3 was on, so the row is cleared

        CHECK (proc.undoHistory.undo());
        CHECK (grid.cellIsOn (false, 3) && grid.cellIsOn (false, 4) && grid.cellIsOn (false, 7));
        CHECK (proc.undoHistory.undo() && ! grid.cellIsOn (true, 2));
        CHECK (proc.undoHistory.undo() && ! grid.cellIsOn (false, 4));
        CHECK (proc.undoHistory.redo() && grid.cellIsOn (false, 4));
        CHECK (getParam (proc, ug::idx::patternStep (1, 1)) > 0.5f);                            // pattern 1 was not touched by any of it
    }

    // the grid dims the cells past the pattern's length
    {
        UltraGateAudioProcessor proc;
        std::atomic<int> length { 16 };
        ug::StepGridComponent grid (proc.apvts, proc.currentStep, proc.undoHistory, &length);
        grid.setSize (ug::StepGridComponent::kWidth, ug::StepGridComponent::kHeight);
        const auto pixel = [&grid] (int x, int y) { return grid.createComponentSnapshot (grid.getLocalBounds(), false).getPixelAt (x, y); };

        const auto full = pixel (15 * 41 + 20, 50);                                             // inside step 16
        length = 12;
        const auto dimmed = pixel (15 * 41 + 20, 50);
        CHECK (full != dimmed);
        CHECK (pixel (20, 50) == pixel (20, 50));
    }

    // the sequencer: the grid shows the selected pattern at once, and the sequencer follows at the next bar
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        proc.setPlayHead (&playHead);
        ug::StepGridComponent grid (proc.apvts, proc.currentStep, proc.undoHistory);

        allFxOff (proc);
        for (int p = 1; p <= ug::kNumPatterns; ++p)
            for (int n = 1; n <= ug::kMaxSteps; ++n)
            {
                setParam (proc, ug::idx::patternStep (p, n), 0.0f);
                setParam (proc, ug::idx::patternTie (p, n), 0.0f);
            }

        setParam (proc, ug::idx::patternStep (1, 3), 1.0f);                                     // pattern 1
        setParam (proc, ug::idx::patternStep (2, 6), 1.0f);                                     // pattern 2 has step 6
        run (proc, playHead, 0.0, 1.0);                                                         // the sequencer plays pattern 1
        CHECK (proc.getLivePattern().load() == 1);

        grid.beginStroke (false, 9, false, false);
        grid.endStroke();                                                                       // pattern 1's step 9
        CHECK (getParam (proc, ug::idx::patternStep (1, 9)) > 0.5f);

        setParam (proc, ug::idx::activePattern, 0.2f);                                          // select pattern 2 half-way through the bar
        CHECK (proc.getLivePattern().load() == 1);                                              // the sequencer still plays pattern 1
        CHECK (grid.cellIsOn (false, 6) && ! grid.cellIsOn (false, 3) && ! grid.cellIsOn (false, 9));   // the grid shows pattern 2
        grid.beginStroke (false, 10, false, false);
        grid.endStroke();                                                                       // so this edit is pattern 2's
        CHECK (getParam (proc, ug::idx::patternStep (2, 10)) > 0.5f && getParam (proc, ug::idx::patternStep (1, 10)) < 0.5f);

        run (proc, playHead, 1.0, 3.5);                                                         // past the start of the next bar
        settle();   // the editor follows the audio thread on its timer
        CHECK (proc.getLivePattern().load() == 2);
        CHECK (grid.cellIsOn (false, 6) && grid.cellIsOn (false, 10) && ! grid.cellIsOn (false, 3));    // the grid did not change
        CHECK (getParam (proc, ug::idx::patternStep (1, 3)) > 0.5f && getParam (proc, ug::idx::patternStep (1, 9)) > 0.5f);   // pattern 1 keeps its steps

        CHECK (proc.undoHistory.undo());                                                        // pattern 2's edit
        CHECK (getParam (proc, ug::idx::patternStep (2, 10)) < 0.5f && getParam (proc, ug::idx::patternStep (2, 6)) > 0.5f);
        CHECK (proc.undoHistory.undo());                                                        // pattern 1's edit
        CHECK (getParam (proc, ug::idx::patternStep (1, 9)) < 0.5f && getParam (proc, ug::idx::patternStep (1, 3)) > 0.5f);
        CHECK (proc.undoHistory.redo() && proc.undoHistory.redo());
        CHECK (getParam (proc, ug::idx::patternStep (1, 9)) > 0.5f && getParam (proc, ug::idx::patternStep (2, 10)) > 0.5f);

        // loading settings makes the grid describe the selected pattern at once
        juce::MemoryBlock state;
        proc.getStateInformation (state);
        UltraGateAudioProcessor restored;
        restored.setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        CHECK (restored.getLivePattern().load() == ug::decodePatternNumber (getParam (restored, ug::idx::activePattern)));
        CHECK (getParam (restored, ug::idx::patternStep (1, 9)) > 0.5f && getParam (restored, ug::idx::patternStep (2, 10)) > 0.5f);
    }

    // the beat dividers are a setting, and the grid honours it
    {
        CHECK (ug::Settings::beatDividers());                                                   // on by default
        UltraGateAudioProcessor proc;
        ug::StepGridComponent grid (proc.apvts, proc.currentStep, proc.undoHistory);
        const auto pixel = [&grid] (int x, int y) { return grid.createComponentSnapshot (grid.getLocalBounds(), false).getPixelAt (x, y); };

        const auto withDividers = pixel (163, 50);                                              // in the gap after step 4
        ug::Settings::setBeatDividers (false);
        CHECK (! ug::Settings::beatDividers());
        const auto without = pixel (163, 50);
        CHECK (withDividers != without);
        CHECK (pixel (20, 50) == pixel (20, 50));                                               // (the snapshot is stable)

        const auto file = juce::File::getSpecialLocation (juce::File::tempDirectory)
                              .getChildFile ("ultragate_dividers_" + uniqueSuffix() + ".xml");
        ug::Settings::setFileOverride (file);
        ug::Settings::setBeatDividers (false);
        ug::Settings::setFileOverride (file);                                                   // forget the cache: read back from the file
        CHECK (! ug::Settings::beatDividers());
        ug::Settings::setBeatDividers (true);
        ug::Settings::setFileOverride (file);
        CHECK (ug::Settings::beatDividers());
        file.deleteFile();
        ug::Settings::setFileOverride (settingsFile);
        ug::Settings::setBeatDividers (true);
    }

    // a button that controls a setting resets it with Home or the menu; a right-click is never a press
    {
        ug::StateButton button;
        button.setSize (60, 20);
        int presses = 0, resets = 0;
        button.onClick = [&presses] { ++presses; };

        const auto mouse = [&button] (bool right, bool down)
        {
            const auto source = juce::Desktop::getInstance().getMainMouseSource();
            const juce::Point<float> position (10.0f, 10.0f);
            const auto mods = right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier;
            const juce::MouseEvent e (source, position, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &button, &button,
                                      juce::Time::getCurrentTime(), position, juce::Time::getCurrentTime(), 1, false);
            if (down) button.mouseDown (e); else button.mouseUp (e);
        };

        mouse (false, true);
        mouse (false, false);
        CHECK (presses == 1);                                                                   // a left click presses
        mouse (true, true);
        mouse (true, false);
        CHECK (presses == 1);                                                                   // a right click does not, even without a menu

        CHECK (! button.resetToDefault() && ! button.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)));   // nothing to reset
        button.onResetToDefault = [&resets] { ++resets; };
        CHECK (button.keyPressed (juce::KeyPress (juce::KeyPress::homeKey)) && resets == 1);
        CHECK (button.resetToDefault() && resets == 2 && presses == 1);

        bool allowed = false;
        button.isButtonEnabled = [&allowed] { return allowed; };
        button.refresh();
        CHECK (! button.resetToDefault() && resets == 2);                                       // a greyed-out button is left alone
    }
}

// ---- program selector helpers ---------------------------------------------------------------------------------------------
void testProgramSelectorHelpers (const TestEnv& env)
{
    const auto& presetFolder = env.presetFolder;

    CHECK (ug::steppedProgramIndex (0, -1, 10) == 9);             // wraps backwards
    CHECK (ug::steppedProgramIndex (9, 1, 10) == 0);              // and forwards
    CHECK (ug::steppedProgramIndex (5, 1, 10) == 6 && ug::steppedProgramIndex (5, -1, 10) == 4);
    CHECK (ug::steppedProgramIndex (3, 1, 0) == 0);               // empty bank

    // with no preset loaded, forwards starts at the first preset and backwards at the last
    UltraGateAudioProcessor backwards, forwards;
    CHECK (backwards.stepProgram (-1) && backwards.getActivePresetName() == "Random 02");
    CHECK (forwards.stepProgram (1) && forwards.getActivePresetName() == "Tight Chop");
    CHECK (forwards.stepProgram (-1) && forwards.getActivePresetName() == "Random 02");

    // no presets at all: the host still sees one program, "Init", and stepping does nothing. Creating a processor
    // writes nothing (hosts and builds do that just to scan); using it installs the built-in bank.
    const auto emptyFolder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_empty");
    ug::PresetLibrary::setFolderOverride (emptyFolder);
    ug::Settings::setSeededBankRevision ("Starter", 0);                // as on a first run
    {
        UltraGateAudioProcessor empty;
        CHECK (! emptyFolder.exists());
        CHECK (empty.getNumPrograms() == 128 && empty.getProgramName (0) == "Init" && empty.getProgramName (1) == "(empty)");
        CHECK (empty.getProgramBank().isEmpty() && ! empty.stepProgram (1) && ! empty.getActivePreset().isValid());
        setParam (empty, ug::idx::gateGain, 0.3f);
        CHECK (empty.isProgramModified());
        empty.setCurrentProgram (0);                              // "Init" loads the default settings
        CHECK (! empty.isProgramModified() && empty.undoHistory.getUndoNames()[0] == "Load Init");
        empty.setCurrentProgram (1);                              // an empty slot does nothing
        CHECK (empty.undoHistory.getUndoNames().size() == 1);

        ug::PresetsPage::Actions actions;
        actions.current = [&empty] { return empty.getActivePreset(); };
        actions.load    = [&empty] (const ug::PresetRef& ref) { return empty.loadPreset (ref); };
        actions.save    = [&empty] (const ug::PresetRef& ref) { return empty.savePreset (ref); };
        actions.remove  = [&empty] (const ug::PresetRef& ref) { return empty.deletePreset (ref); };
        actions.rename  = [&empty] (const ug::PresetRef& ref, const juce::String& name) { return empty.renamePreset (ref, name); };
        {
            ug::PresetsPage page (actions);                       // the browser copes with an empty library
            page.setSize (520, 480);
            page.refresh (true);
        }

        empty.prepareToPlay (kSampleRate, kBlock);                // first real use
        CHECK (emptyFolder.getChildFile ("Starter").isDirectory() && ug::Settings::seededBankRevision ("Starter") == 2);
        CHECK (empty.getProgramName (0) == "Init" && empty.getProgramBank() == "Starter" && empty.stepProgram (1) && empty.getActivePresetName() == "Init");
        {
            ug::PresetsPage page (actions);                       // ... and with the built-in bank
            page.setSize (520, 480);
            page.refresh (true);
        }
    }
    ug::PresetLibrary::setFolderOverride (presetFolder);
    emptyFolder.deleteRecursively();

    // OPEN PRESETS FOLDER: the folder is made when it is missing, and the FOLDER button runs the action (a failure does not crash)
    {
        const auto folder = presetFolder.getSiblingFile (presetFolder.getFileName() + "_open");
        ug::PresetLibrary::setFolderOverride (folder);
        CHECK (! folder.exists());
        CHECK (ug::PresetLibrary::ensureFolder() == folder && folder.isDirectory());
        CHECK (ug::PresetLibrary::ensureFolder() == folder);

        int openCalls = 0;
        bool opens = true;
        ug::PresetsPage::Actions actions;
        actions.openFolder = [&] { ++openCalls; return opens; };
        actions.rescanFolder = [] {};
        ug::PresetsPage page (actions);
        page.setSize (520, 480);

        auto* button = findButton (page, "FOLDER");
        CHECK (button != nullptr && page.getLocalBounds().contains (button->getBounds()));
        if (button != nullptr)
        {
            button->trigger();
            CHECK (openCalls == 1);
            opens = false;
            button->trigger();
            CHECK (openCalls == 2);
        }

        ug::PresetsPage withoutAction ({});                     // nothing to open: the button does nothing
        withoutAction.setSize (520, 480);
        if (auto* inactive = findButton (withoutAction, "FOLDER"))
            inactive->trigger();

        ug::PresetLibrary::setFolderOverride (presetFolder);
        folder.deleteRecursively();
    }

    UltraGateAudioProcessor proc;
    const auto starter = ug::PresetLibrary::scanBank ("Starter");
    CHECK (starter.has_value());
    CHECK (! proc.isProgramModified());                           // a fresh processor is "Init" unchanged
    setParam (proc, ug::idx::gateGain, 0.3f);
    CHECK (proc.isProgramModified());
    proc.setCurrentProgram (9);                                   // loading a preset clears the marker
    CHECK (! proc.isProgramModified());
    setParam (proc, ug::idx::patternMode, 0.5f);
    CHECK (proc.isProgramModified());
    setParam (proc, ug::idx::patternMode, starter->presets[9].values[ug::idx::patternMode]);
    CHECK (! proc.isProgramModified());                           // putting a value back clears it again
}

// ---- undo history list: names, ordering and multi-step undo / redo -------------------------------------------------------
void testUndoHistoryList (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    auto* gain = proc.apvts.getParameter (ug::paramId (ug::idx::gateGain));
    auto* decay = proc.apvts.getParameter (ug::paramId (ug::idx::decay));
    const float gain0 = gain->getValue();

    ug::setParameterValue (gain, 0.5f);
    ug::setParameterValue (decay, 0.7f);
    ug::setParameterValue (gain, 0.2f);

    const auto undoNames = proc.undoHistory.getUndoNames();
    CHECK (undoNames.size() == 3);
    CHECK (undoNames[0].startsWith ("Gate Gain: ") && undoNames[1].startsWith ("Gate Decay: "));   // newest first
    CHECK (proc.undoHistory.getUndoNames (2).size() == 2);                                           // limited
    CHECK (proc.undoHistory.getRedoNames().isEmpty());

    CHECK (proc.undoHistory.undoSteps (2) == 2);                                                     // picks the 2nd entry
    CHECK (std::abs (gain->getValue() - 0.5f) < 1.0e-5f);
    const auto redoNames = proc.undoHistory.getRedoNames();
    CHECK (redoNames.size() == 2 && redoNames[0].startsWith ("Gate Decay: "));                      // nearest first
    CHECK (proc.undoHistory.redoSteps (5) == 2);                                                     // stops at the end
    CHECK (std::abs (gain->getValue() - 0.2f) < 1.0e-5f && std::abs (decay->getValue() - 0.7f) < 1.0e-5f);
    CHECK (proc.undoHistory.undoSteps (10) == 3);
    CHECK (std::abs (gain->getValue() - gain0) < 1.0e-5f);

    // a group can be renamed after its edits; unnamed steps get a placeholder
    proc.undoHistory.clear();
    {
        ug::ScopedUndoGroup group (proc.undoHistory, "first name");
        ug::setParameterValue (gain, 0.9f);
        proc.undoHistory.setGroupName ("Renamed group");
    }
    CHECK (proc.undoHistory.getUndoNames().size() == 1 && proc.undoHistory.getUndoNames()[0] == "Renamed group");

    proc.setCurrentProgram (4);
    CHECK (proc.undoHistory.getUndoNames()[0] == "Load preset " + proc.getProgramName (4));
}

// ---- split buttons -------------------------------------------------------------------------------------------------------
void testSplitButtons (const TestEnv&)
{
    int opened = 0;
    bool enabled = true;
    ug::StateButton button;
    button.hasDropDown = true;
    button.isButtonEnabled = [&] { return enabled; };
    button.onDropDown = [&] { ++opened; };
    button.refresh();

    CHECK (button.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
    CHECK (opened == 1);
    enabled = false;
    button.refresh();
    button.openDropDown();                              // disabled: nothing happens
    CHECK (opened == 1);

    ug::StateButton plain;                              // no drop-down: Down is not handled
    CHECK (! plain.keyPressed (juce::KeyPress (juce::KeyPress::downKey)));
}

// ---- undo list wording and mode-aware value text -----------------------------------------------------------------------
void testUndoListWording (const TestEnv&)
{
    using Grid = ug::StepGridComponent;
    CHECK (Grid::describeStroke (1u << 4, 0, true) == "Step 5 on");
    CHECK (Grid::describeStroke (0x7Cu, 0, false) == "Steps 3-7 off");               // bits 2..6
    CHECK (Grid::describeStroke (273u, 0, true) == "Steps 1, 5, 9 on");              // bits 0, 4, 8
    CHECK (Grid::describeStroke (341u, 0, true) == "5 steps on");                    // scattered, more than four
    CHECK (Grid::describeStroke (0xFFFFu, 0, true) == "All steps on");
    CHECK (Grid::describeStroke (0, 0xFFFFu, false) == "All ties off");
    CHECK (Grid::describeStroke (14u, 12u, true) == "Steps 2-4 and ties 3-4 on");
    CHECK (Grid::describeStroke (0, 0, true) == "Edit grid");

    UltraGateAudioProcessor proc;
    const ug::ValueTextFn text = [&] (int index, float value)
    {
        return proc.apvts.getParameter (ug::paramId (index))->getText (value, 0);
    };
    const juce::String arrow { juce::CharPointer_UTF8 (" \xE2\x86\x92 ") };

    CHECK (ug::describeParameterChange (ug::idx::routing, 0.0f, 0.5f, text) == "Gate Routing: Normal" + arrow + "Passthru");
    CHECK (ug::describeParameterChange (ug::idx::disableAutoSwitch, 0.0f, 1.0f, text)
           == "Auto pattern switching: On" + arrow + "Off");                      // the AUTO button reads the right way round
    CHECK (ug::describeParameterChange (ug::idx::fxOn (0, ug::idx::fxDelay), 1.0f, 0.0f, text)
           == "Channel 1 Delay: On" + arrow + "Off");
    const auto sameText = ug::describeParameterChange (ug::idx::gateGain, 0.8f, 0.8f, text);
    CHECK (sameText.startsWith ("Gate Gain: ") && ! sameText.contains (arrow));

    // delay time and LFO rate follow their sync mode
    const int delayMode = ug::idx::chain (0, ug::idx::delayMode), delayTime = ug::idx::chain (0, ug::idx::delayTime);
    const int lfoMode = ug::idx::chain (0, ug::idx::chanLfoMode), lfoRate = ug::idx::chain (0, ug::idx::chanLfoRate);
    CHECK (text (delayTime, 0.5f).contains ("beat") && text (lfoRate, 0.5f).contains ("Bar"));   // synced by default
    setParam (proc, delayMode, 1.0f);
    setParam (proc, lfoMode, 1.0f);
    CHECK (text (delayTime, 0.5f) == "0.50 s");
    CHECK (text (lfoRate, 0.5f) == "50 %");
    CHECK (text (ug::idx::chain (1, ug::idx::delayTime), 0.5f).contains ("beat"));              // chain 2 is still synced

    CHECK (text (ug::idx::chain (0, ug::idx::syncFactor), 0.5f) == "x2");
    CHECK (text (ug::idx::chain (0, ug::idx::syncFactor), 0.25f) == "x1");
    CHECK (text (ug::idx::chain (0, ug::idx::syncFactor), 0.375f) == "x1.5");

    // button clicks that change several parameters
    std::array<float, ug::kNumParams> before {}, after {};
    before[static_cast<size_t> (delayMode)] = 1.0f;                                   // free -> synced, which also resets the time
    after[static_cast<size_t> (delayMode)] = 0.0f;
    after[static_cast<size_t> (delayTime)] = 0.5f;
    CHECK (ug::describeChange (before, after, text, "tip") == "Channel 1 Delay Time Mode: Free" + arrow + "Tempo Sync");

    before = {};
    after = {};
    before[static_cast<size_t> (ug::idx::activePattern)] = 0.1f;
    after[static_cast<size_t> (ug::idx::activePattern)] = 0.3f;
    after[static_cast<size_t> (ug::idx::patternMode)] = 0.5f;
    CHECK (ug::describeChange (before, after, text, "tip") == "Select pattern 3");

    before = {};
    after = {};
    after[static_cast<size_t> (ug::idx::attack)] = 0.5f;
    after[static_cast<size_t> (ug::idx::decay)] = 0.5f;
    CHECK (ug::describeChange (before, after, text, "my tip") == "my tip");
    CHECK (ug::describeChange (before, before, text, {}) == "Change settings");
}

// ---- step grid strokes: erase, whole-row fill, undo grouping --------------------------------------------------------
void testStepGridStrokes (const TestEnv&)
{
    UltraGateAudioProcessor proc;
    std::atomic<int> shownStep { 0 };
    ug::StepGridComponent grid (proc.apvts, shownStep, proc.undoHistory);
    ug::PatternPreviewComponent preview (proc.apvts);

    const auto stepOn = [&] (int n) { return getParam (proc, ug::idx::patternStep (1, n)) > 0.5f; };
    const auto tieOn  = [&] (int n) { return getParam (proc, ug::idx::patternTie (1, n)) > 0.5f; };

    CHECK (stepOn (1) && ! stepOn (4));              // program 1 defaults

    grid.beginStroke (false, 4, false, false);       // click an off cell: turns on
    grid.endStroke();
    CHECK (stepOn (4));

    grid.beginStroke (false, 4, true, false);        // erase
    grid.endStroke();
    CHECK (! stepOn (4));

    grid.beginStroke (false, 4, true, false);        // erasing an off cell leaves it off
    grid.endStroke();
    CHECK (! stepOn (4));

    proc.undoHistory.clear();
    grid.beginStroke (false, 4, false, true);        // whole row on (pressed cell was off)
    grid.endStroke();
    bool allOn = true;
    for (int n = 1; n <= ug::kNumSteps; ++n)
        allOn = allOn && stepOn (n);
    CHECK (allOn);
    CHECK (proc.undoHistory.getUndoNames()[0] == "All steps on");

    CHECK (proc.undoHistory.undo());                 // the row fill is one undo step
    CHECK (stepOn (1) && ! stepOn (4));
    CHECK (! proc.undoHistory.canUndo());

    grid.beginStroke (false, 1, true, true);         // whole row erased
    grid.endStroke();
    bool allOff = true;
    for (int n = 1; n <= ug::kNumSteps; ++n)
        allOff = allOff && ! stepOn (n);
    CHECK (allOff);

    grid.beginStroke (true, 3, false, true);         // tie row is independent of the step row
    grid.endStroke();
    CHECK (tieOn (1) && tieOn (16) && allOff);

    preview.refresh();                               // smoke: draws without problems
    juce::Image image (juce::Image::ARGB, ug::PatternPreviewComponent::kWidth, ug::PatternPreviewComponent::kHeight, true);
    juce::Graphics g (image);
    preview.paint (g);
}

// ---- the compact two-row grid, the timing strip and the attention system (0.33.0) ------------------------------------------------
void clearPatterns (UltraGateAudioProcessor& p)
{
    for (int pattern = 1; pattern <= ug::kNumPatterns; ++pattern)
        for (int n = 1; n <= ug::kMaxSteps; ++n)
        {
            setParam (p, ug::idx::patternStep (pattern, n), 0.0f);
            setParam (p, ug::idx::patternTie (pattern, n), 0.0f);
        }
}

// geometry: one row has the sizes of the original grid; above 16 steps there are two rows of cells 30% shorter, ties as thin strips above their steps
void testGridGeometry ()
{
    using Grid = ug::StepGridComponent;

    UltraGateAudioProcessor proc;
    std::atomic<int> length { 24 };
    Grid grid (proc.apvts, proc.currentStep, proc.undoHistory, &length);
    bool tie = false;

    static_assert (Grid::kHeight == 70 && Grid::kHeightTwoRows == 52 + 44 && Grid::kWidth == 678);
    CHECK (Grid::rowsFor (16) == 1 && Grid::rowsFor (17) == 2 && grid.shownRows() == 2 && grid.getHeight() == Grid::kHeightTwoRows);
    CHECK (grid.cellNumberAt ({ 5, 25 }, tie) == 1 && ! tie);                                   // steps are 24 high, from y 20
    CHECK (grid.cellNumberAt ({ 5, 80 }, tie) == 17 && ! tie);                                  // the second row's steps start at y 72
    CHECK (grid.cellNumberAt ({ 15 * 41 + 5, 80 }, tie) == 32 && ! tie);
    CHECK (grid.cellNumberAt ({ 23 + 3 * 41 + 5, 52 + 3 }, tie) == 20 && tie);
    CHECK (grid.cellNumberAt ({ 23 + 5, 10 }, tie) == 1 && tie && grid.cellNumberAt ({ 23 + 5, 19 }, tie) == 1 && tie);   // 18 high, and the gap below
    CHECK (grid.cellNumberAt ({ 5, 8 }, tie) == 0 && grid.cellNumberAt ({ 5, 60 }, tie) == 0);   // outside any cell
    CHECK (grid.cellNumberAt ({ 5, 48 }, tie) == 0 && grid.cellNumberAt ({ 23 + 5, 48 }, tie) == 0);   // the gap between the rows (44 to 52)

    // the grid is as tall as its rows: the original 70 px for one row, with the original cells (steps 34 high from y 34, ties 26 from y 5)
    length = 12;
    grid.refresh();
    CHECK (grid.shownRows() == 1 && grid.getHeight() == Grid::kHeight && grid.cellNumberAt ({ 5, 70 }, tie) == 0);   // no second row, nothing to hit
    CHECK (grid.cellNumberAt ({ 5, 40 }, tie) == 1 && ! tie && grid.cellNumberAt ({ 5, 66 }, tie) == 1 && ! tie);
    CHECK (grid.cellNumberAt ({ 5, 30 }, tie) == 0 && grid.cellNumberAt ({ 23 + 5, 10 }, tie) == 1 && tie && grid.cellNumberAt ({ 23 + 5, 30 }, tie) == 1 && tie);

    length = 17;
    grid.refresh();
    CHECK (grid.shownRows() == 2 && grid.getHeight() == Grid::kHeightTwoRows);
}

// editing the second row: a click, a whole-row fill (every step of the pattern), undo, and the keyboard
void testSecondRowEditing ()
{
    using Grid = ug::StepGridComponent;

    UltraGateAudioProcessor proc;
    clearPatterns (proc);
    std::atomic<int> length { 24 };
    Grid grid (proc.apvts, proc.currentStep, proc.undoHistory, &length);

    grid.beginStroke (false, 20, false, false);
    grid.endStroke();
    CHECK (getParam (proc, ug::idx::patternStep (1, 20)) > 0.5f && grid.cellIsOn (false, 20) && proc.undoHistory.getUndoNames()[0] == "Step 20 on");

    proc.undoHistory.clear();
    grid.beginStroke (true, 3, false, true);
    grid.endStroke();
    bool fill = true;
    for (int n = 1; n <= 24; ++n)
        fill = fill && grid.cellIsOn (true, n);
    CHECK (fill && ! grid.cellIsOn (true, 25) && proc.undoHistory.getUndoNames()[0] == "All ties on");   // "all" is the 24 steps of the pattern
    CHECK (proc.undoHistory.undo() && ! grid.cellIsOn (true, 1) && ! grid.cellIsOn (true, 24));

    // Down from a step goes to the thin strip of the row below, Up comes back, End goes to the last cell
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::downKey)) && grid.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (grid.cellIsOn (true, 17) && ! grid.cellIsOn (false, 1));
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::upKey)) && grid.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (grid.cellIsOn (false, 1));
    CHECK (grid.keyPressed (juce::KeyPress (juce::KeyPress::endKey)) && grid.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
    CHECK (grid.cellIsOn (false, 32));
}

// where the beat lines and the bar lines go
void testBeatAndBarLines ()
{
    using Grid = ug::StepGridComponent;

    const double sixteenth = ug::stepLengthInQuarters (ug::StepSize::sixteenth, ug::StepFeel::straight);
    const double triplet = ug::stepLengthInQuarters (ug::StepSize::sixteenth, ug::StepFeel::triplet);
    CHECK (Grid::endsOnMultiple (4, sixteenth, 1.0) && ! Grid::endsOnMultiple (3, sixteenth, 1.0) && Grid::endsOnMultiple (16, sixteenth, 4.0));
    CHECK (Grid::endsOnMultiple (14, sixteenth, 3.5) && ! Grid::endsOnMultiple (13, sixteenth, 3.5));   // 7/8: the bar is 14 steps
    CHECK (Grid::endsOnMultiple (6, triplet, 1.0) && ! Grid::endsOnMultiple (4, triplet, 1.0));         // a beat is 6 sixteenth triplets
    CHECK (! Grid::endsOnMultiple (0, sixteenth, 1.0) && ! Grid::endsOnMultiple (4, sixteenth, 0.0));

    UltraGateAudioProcessor proc;
    Grid grid (proc.apvts, proc.currentStep, proc.undoHistory);
    const auto pixel = [&grid] (int x, int y) { return grid.createComponentSnapshot (grid.getLocalBounds(), false).getPixelAt (x, y); };

    grid.setMarks (sixteenth, 1.0, 4.0);                                                 // 4/4: the bar line is after step 16, a beat line after step 12
    const auto barLine = pixel (656, 45), beatLine = pixel (491, 45);
    grid.setMarks (sixteenth, 1.0, 3.0);                                                 // 3/4: the bar line is after step 12 instead
    CHECK (pixel (656, 45) != barLine && pixel (491, 45) != beatLine);
}

// the attention logic
void testTimingAttention ()
{
    using A = ug::TimingAttention;
    using R = ug::AttentionReason;

    const auto snap = [] (int numerator, int denominator, int steps)
    {
        ug::TimingSnapshot s;
        s.valid = true;
        s.signatureKnown = true;
        s.numerator = numerator;
        s.denominator = denominator;
        s.layout.steps = steps;
        return s;
    };

    // a host signature change that changes the length: raised once, with what it was
    {
        A a;
        a.update (snap (4, 4, 16));
        CHECK (! a.hasAttention() && ! a.takeExpandRequest());

        a.update (snap (7, 4, 28));
        CHECK (a.reason() == R::signatureChanged && a.stepsBefore() == 16);
        CHECK (a.message().contains ("4/4 to 7/4") && a.message().contains ("28 steps") && a.message().contains ("was 16"));
        CHECK (a.shortMessage().contains ("4/4 to 7/4") && (a.targets() & ug::targetLength) != 0 && (a.targets() & ug::targetSource) != 0);
        CHECK (a.takeExpandRequest() && ! a.takeExpandRequest());                       // asks to open once

        a.acknowledge();
        CHECK (! a.hasAttention() && a.stepsBefore() == 0);
        a.update (snap (7, 4, 28));
        CHECK (! a.hasAttention());                                                     // nothing more until something new happens
    }

    // not for a change that leaves the length alone, not for the Standalone's own clock, not before a signature is known
    {
        A a;
        a.update (snap (4, 4, 16));
        a.update (snap (3, 4, 16));                                                     // FREE: the length is the same
        CHECK (! a.hasAttention());

        auto clock = snap (3, 4, 12);
        clock.fromClock = true;
        a.update (clock);
        CHECK (! a.hasAttention());

        A b;
        auto unknown = snap (4, 4, 16);
        unknown.signatureKnown = false;
        b.update (unknown);
        b.update (snap (7, 8, 14));                                                     // the first signature the host gives
        CHECK (! b.hasAttention());

        A c;
        auto idle = snap (4, 4, 16);
        idle.valid = false;
        c.update (idle);
        c.update (snap (7, 8, 14));
        CHECK (! c.hasAttention());                                                     // the first real timing is the baseline
    }

    // a bar that needs too many steps, or is not a whole number of them: a state, raised when it begins and again after it has ended
    {
        A a;
        auto capped = snap (4, 4, ug::kMaxSteps);
        capped.layout.capped = true;
        capped.layout.exactFit = false;
        capped.layout.remainder = true;
        a.update (capped);
        CHECK (a.reason() == R::capped && a.message().contains ("32") && (a.targets() & ug::targetStepSize) != 0);
        a.acknowledge();
        a.update (capped);
        CHECK (! a.hasAttention());
        a.update (snap (4, 4, 16));
        a.update (capped);
        CHECK (a.reason() == R::capped);

        A b;
        auto remainder = snap (7, 8, 13);
        remainder.layout.followsBar = true;
        remainder.layout.exactFit = false;
        remainder.layout.remainder = true;
        b.update (remainder);
        CHECK (b.reason() == R::remainder && b.message().contains ("silent") && b.targets() == ug::targetBarFit);
        remainder.layout.remainder = false;
        remainder.layout.lastStepShortened = true;
        b.acknowledge();
        b.update (snap (7, 8, 13));                                                     // the bar fits again
        b.update (remainder);
        CHECK (b.reason() == R::remainder && b.message().contains ("cut"));

        A c;
        auto free = remainder;
        free.layout.followsBar = false;                                                 // FREE has no bar to fit
        c.update (free);
        CHECK (! c.hasAttention());
    }

    // a preset that was converted: once per preset
    {
        A a;
        auto legacy = snap (4, 4, 16);
        legacy.valid = false;                                                           // it needs no timing
        legacy.legacyPreset = true;
        legacy.presetId = "Bank/Old";
        a.update (legacy);
        CHECK (a.reason() == R::legacyPreset && a.message().contains ("original format"));
        a.acknowledge();
        a.update (legacy);
        CHECK (! a.hasAttention());
        legacy.presetId = "Bank/Other";
        a.update (legacy);
        CHECK (a.reason() == R::legacyPreset);
        legacy.legacyPreset = false;
        a.update (legacy);
        CHECK (! a.hasAttention());
    }

    // a host that sends no signature: only after it has gone without one for a while
    {
        A a;
        auto none = snap (4, 4, 16);
        none.signatureKnown = false;
        for (int i = 0; i < A::kNoSignatureTicks - 1; ++i)
            a.update (none);
        CHECK (! a.hasAttention());
        a.update (none);
        CHECK (a.reason() == R::noSignature && a.message().contains ("4/4 is assumed"));
        a.update (snap (4, 4, 16));
        CHECK (! a.hasAttention());

        A b;
        none.fromClock = true;                                                          // the Standalone always has one
        for (int i = 0; i < 2 * A::kNoSignatureTicks; ++i)
            b.update (none);
        CHECK (! b.hasAttention());
    }

    // several at once: the most important first, the others counted; a loop or jump is a brief note only
    {
        A a;
        auto both = snap (4, 4, ug::kMaxSteps);
        both.signatureKnown = false;
        both.layout.capped = true;
        both.layout.exactFit = false;
        both.layout.remainder = true;
        for (int i = 0; i < A::kNoSignatureTicks; ++i)
            a.update (both);
        CHECK (a.reason() == R::capped && a.othersPending() == 1 && (a.targets() & ug::targetSource) != 0);

        A b;
        auto position = snap (4, 4, 16);
        b.update (position);
        position.jumps = 1;
        b.update (position);
        CHECK (b.jumpNoted() && ! b.hasAttention() && ! b.takeExpandRequest());
        for (int i = 0; i < A::kJumpTicks; ++i)
            b.update (position);
        CHECK (! b.jumpNoted());
    }
}

// the processor publishes what the strip shows: the bar, and every loop or jump
void testProcessorPublishesTiming ()
{
    UltraGateAudioProcessor proc;
    proc.prepareToPlay (kSampleRate, kBlock);
    FakePlayHead playHead;
    playHead.numerator = 4;
    proc.setPlayHead (&playHead);
    allFxOff (proc);

    CHECK (! proc.getTimingDisplay().valid && proc.getPositionJumps() == 0);
    run (proc, playHead, 0.0, 1.0);
    CHECK (proc.getTimingDisplay().valid && proc.getTimingDisplay().bar == 1 && proc.getPositionJumps() == 0);   // starting is not a jump
    run (proc, playHead, 46 * kBlock / kSampleRate * 2.0, 1.0);                          // exactly where the last block ended
    CHECK (proc.getPositionJumps() == 0);                                                // running on is not one either
    run (proc, playHead, 8.0, 1.0);
    CHECK (proc.getPositionJumps() == 1 && proc.getTimingDisplay().bar == 3);
}

// the strip in the editor: collapsed or open, what its buttons do, Escape, and an attention that opens it by itself
void testTimingStripInEditor ()
{
    using Grid = ug::StepGridComponent;
    namespace L = ug::layout;

    const auto findStrip = [] (auto&& self, juce::Component& root) -> ug::TimingStrip*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* found = dynamic_cast<ug::TimingStrip*> (child))
                return found;
            if (auto* found = self (self, *child))
                return found;
        }
        return nullptr;
    };

    const auto findGrid = [] (auto&& self, juce::Component& root) -> Grid*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* found = dynamic_cast<Grid*> (child))
                return found;
            if (auto* found = self (self, *child))
                return found;
        }
        return nullptr;
    };

    const auto findTransport = [] (auto&& self, juce::Component& root) -> ug::TransportBar*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* found = dynamic_cast<ug::TransportBar*> (child))
                return found;
            if (auto* found = self (self, *child))
                return found;
        }
        return nullptr;
    };

    ug::Settings::setTimingExpanded (false);

    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        auto editor = openEditor (proc);

        auto* strip = findStrip (findStrip, *editor);
        auto* grid = findGrid (findGrid, *editor);
        CHECK (strip != nullptr && grid != nullptr);

        if (strip != nullptr && grid != nullptr)
        {
            CHECK (strip->getBounds() == L::timingStrip() && ! strip->isExpanded() && ! strip->isShowingAttention());
            CHECK (strip->summaryText().contains ("1/16") && strip->summaryText().contains ("AUTO 16 steps"));
            CHECK (grid->shownRows() == 1);

            // open it: the panel floats over channel 1 (the strip's own area grows, the window does not)
            strip->getToggleButton().trigger();
            CHECK (strip->isExpanded() && strip->getBounds() == L::timingPanel() && ug::Settings::timingExpanded());
            CHECK (editor->getHeight() == UltraGateAudioProcessorEditor::kDesignHeight);

            // it takes clicks on its line and its body only: the pattern strips beside the line (and the card above) stay reachable
            const auto local = [] (int x, int y) { return juce::Point<int> (x - L::timingPanel().getX(), y - L::timingPanel().getY()); };
            CHECK (strip->hitTest (local (200, 172).x, local (200, 172).y) && strip->hitTest (local (100, 260).x, local (100, 260).y));
            CHECK (! strip->hitTest (local (500, 172).x, local (500, 172).y) && ! strip->hitTest (local (50, 172).x, local (50, 172).y));
            CHECK (strip->getAutoButton().isVisible() && ! strip->getGotItButton().isVisible());

            // the buttons change the settings and keep the rhythm (one undo step each)
            const auto before = getParam (proc, ug::idx::patternStep (1, 1));
            strip->getSizeButton (3).trigger();
            CHECK (ug::decodeStepSize (getParam (proc, ug::idx::stepSize)) == ug::StepSize::thirtySecond && strip->getSizeButton (3).isLitNow());
            CHECK (getParam (proc, ug::idx::patternStep (1, 1)) == before);
            strip->getFeelButton (1).trigger();
            CHECK (ug::decodeStepFeel (getParam (proc, ug::idx::stepFeel)) == ug::StepFeel::triplet);
            strip->getFreeButton().trigger();
            CHECK (getParam (proc, ug::idx::lengthMode) == 1.0f && strip->getFreeButton().isLitNow() && ! strip->getAutoButton().isLitNow());
            const int steps = proc.currentLayout().steps;
            strip->getLengthMinusButton().trigger();
            CHECK (proc.currentLayout().steps == steps - 1);
            strip->getLengthPlusButton().trigger();
            CHECK (proc.currentLayout().steps == steps);
            strip->getFitButton (1).trigger();
            CHECK (getParam (proc, ug::idx::barFit) == 1.0f && strip->getFitButton (1).isLitNow());
            strip->getFitButton (0).trigger();
            CHECK (getParam (proc, ug::idx::barFit) == 0.0f);
            CHECK (proc.undoHistory.undo() && getParam (proc, ug::idx::barFit) == 1.0f);        // each was one undo step
            CHECK (proc.undoHistory.redo());
            strip->getAutoButton().trigger();
            CHECK (getParam (proc, ug::idx::lengthMode) == 0.0f);

            // a pattern of more than 16 steps gets the second row of the grid: the grid, the page and the window grow by the extra
            // height, with the same width, and everything under the gate band moves down with it
            CHECK (editor->getHeight() == UltraGateAudioProcessorEditor::kDesignHeight && grid->getHeight() == Grid::kHeight);
            UltraGateAudioProcessor::TimingChange longer;
            longer.length = 24;
            proc.changePatternTiming (longer);
            eventually ([&]
            {
                CHECK (grid->shownRows() == 2 && strip->summaryText().contains ("FREE 24 steps"));
                CHECK (grid->getHeight() == Grid::kHeightTwoRows && editor->getWidth() == UltraGateAudioProcessorEditor::kDesignWidth
                       && editor->getHeight() == UltraGateAudioProcessorEditor::kDesignHeightTwoRows);
                CHECK (strip->getBounds() == L::timingPanel (L::kSecondRowExtra));                   // (it was open)
            });
            auto* transport = findTransport (findTransport, *editor);
            CHECK (transport != nullptr && transport->getY() == L::kTransport.y + L::kSecondRowExtra);   // everything under the gate band moved down

            // Escape closes it, once
            CHECK (editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
            CHECK (! strip->isExpanded() && strip->getBounds() == L::timingStrip (L::kSecondRowExtra) && ! ug::Settings::timingExpanded());
            CHECK (! editor->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));

            // back to 16 steps: the original size again, with the window's width kept
            longer.length = 16;
            proc.changePatternTiming (longer);
            eventually ([&]
            {
                CHECK (grid->shownRows() == 1 && grid->getHeight() == Grid::kHeight && strip->getBounds() == L::timingStrip()
                       && editor->getWidth() == UltraGateAudioProcessorEditor::kDesignWidth && editor->getHeight() == UltraGateAudioProcessorEditor::kDesignHeight);
                CHECK (transport != nullptr && transport->getY() == L::kTransport.y);
            });

            // a window at another size keeps its width and the aspect ratio of the page it shows
            editor->setSize (1203, juce::roundToInt (1203.0 * UltraGateAudioProcessorEditor::kDesignHeight / UltraGateAudioProcessorEditor::kDesignWidth));
            longer.length = 24;
            proc.changePatternTiming (longer);
            eventually ([&]
            {
                CHECK (editor->getWidth() == 1203
                       && editor->getHeight() == juce::roundToInt (1203.0 * UltraGateAudioProcessorEditor::kDesignHeightTwoRows / UltraGateAudioProcessorEditor::kDesignWidth));
            });
        }
    }

    // in a host that changes its signature: the strip opens by itself, says why, and GOT IT puts it away again
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        playHead.numerator = 4;
        proc.setPlayHead (&playHead);
        allFxOff (proc);
        run (proc, playHead, 0.0, 0.5);

        auto editor = openEditor (proc);

        auto* strip = findStrip (findStrip, *editor);
        CHECK (strip != nullptr);

        if (strip != nullptr)
        {
            CHECK (! strip->isShowingAttention() && ! strip->isExpanded());

            playHead.numerator = 7;
            run (proc, playHead, 0.0, 0.5);
            eventually ([&]
            {
                CHECK (strip->getAttention().reason() == ug::AttentionReason::signatureChanged && strip->isShowingAttention());
                CHECK (strip->isExpanded() && ! ug::Settings::timingExpanded());                 // opened for the attention, not remembered
                CHECK (strip->getMessageLabel().isVisible() && strip->getMessageLabel().getText().contains ("was 16"));
                CHECK (strip->getGotItButton().isVisible() && strip->getDescription().contains ("4/4 to 7/4"));
            });

            strip->getGotItButton().trigger();
            CHECK (! strip->getAttention().hasAttention() && ! strip->isExpanded() && strip->getBounds() == L::timingStrip (L::kSecondRowExtra));   // 28 steps: two rows
            pump (250);
            CHECK (! strip->getAttention().hasAttention());                                // and it stays put

            // opened by the user, collapsing it dismisses a new attention too
            strip->setExpanded (true);
            playHead.numerator = 3;
            run (proc, playHead, 0.0, 0.5);
            eventually ([&]
            {
                CHECK (strip->isExpanded() && strip->getAttention().reason() == ug::AttentionReason::signatureChanged);
            });
            strip->getToggleButton().trigger();
            CHECK (! strip->isExpanded() && ! strip->getAttention().hasAttention());
        }

        ug::Settings::setTimingExpanded (false);
    }

    // a bar that needs more than 32 steps: the pattern is capped, the strip says so
    {
        UltraGateAudioProcessor proc;
        proc.prepareToPlay (kSampleRate, kBlock);
        FakePlayHead playHead;
        playHead.numerator = 4;
        proc.setPlayHead (&playHead);
        allFxOff (proc);
        setParam (proc, ug::idx::stepSize, ug::encodeStepSize (ug::StepSize::sixtyFourth));
        run (proc, playHead, 0.0, 0.5);

        auto editor = openEditor (proc);

        if (auto* strip = findStrip (findStrip, *editor))
        {
            CHECK (strip->getAttention().reason() == ug::AttentionReason::capped && strip->isExpanded());
            CHECK (strip->getMessageLabel().getText().contains ("32"));
        }
        else
        {
            CHECK (false);
        }
    }
}

// the window's height and the user setting
void testWindowHeightAndSetting ()
{
    static_assert (UltraGateAudioProcessorEditor::kDesignHeight == 654 && UltraGateAudioProcessorEditor::kDesignHeightTwoRows == 680);
    using E = UltraGateAudioProcessorEditor;
    CHECK (E::sanitisedSize (802, 654).y == 654 && E::sanitisedSize (802, 680, 2).y == 680);   // a stored size keeps its width, the height follows the rows
    CHECK (E::sanitisedSize (1604, 1241, 2) == juce::Point<int> (1604, 1360) && E::sanitisedSize (0, 0, 2) == juce::Point<int> (802, 680));
    ug::Settings::setTimingExpanded (true);
    CHECK (ug::Settings::timingExpanded());
    ug::Settings::setTimingExpanded (false);
    CHECK (! ug::Settings::timingExpanded());
}

void testTwoRowGridAndTimingStrip (const TestEnv&)
{
    using Grid = ug::StepGridComponent;
    namespace L = ug::layout;

    testGridGeometry ();

    testSecondRowEditing ();

    testBeatAndBarLines ();

    testTimingAttention ();

    testProcessorPublishesTiming ();

    testTimingStripInEditor ();

    testWindowHeightAndSetting ();
}

} // namespace

void runLayoutTests (const TestEnv& env)
{
    testMainPageLayout (env);
    testUiFollowUps (env);
    testProgramSelectorHelpers (env);
    testUndoHistoryList (env);
    testSplitButtons (env);
    testUndoListWording (env);
    testStepGridStrokes (env);
    testTwoRowGridAndTimingStrip (env);
}
} // namespace ugtest

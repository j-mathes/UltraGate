// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ParameterSpec.h"
#include "UndoHistory.h"

namespace ug
{
/** The step cells (up to 32) and their tie cells. The active playback step gets a glowing border.

    The cells are laid out in rows of 16: one row for a pattern of up to 16 steps, two rows above that. Each step has a tie strip above it.
    With one row the cells have the standard sizes; with two rows they are 30% shorter and the grid (and so the window) grows by only
    a little. Cells past the pattern's length are dimmed; a faint line marks the end of every beat and an amber line the end of the bar.

    Mouse: click toggles a cell and dragging paints the same value across cells.
    Right-click or Alt+click erases (drag to erase several). Shift+click fills (or clears) the whole row, which here means every step
    (or tie) of the pattern; Shift+right-click clears it. A whole stroke is one undo step.

    Keyboard: arrow keys move a cursor (Left / Right along a row, Up for the tie above, Down for the step below, and on to the next row),
    Space or Enter toggles the cell, Delete or Backspace erases it (with Shift: the whole row).

    Accessibility: every cell is exposed to screen readers as a toggle button ("Step 5", "Tie 5"). */
class StepGridComponent : public juce::Component, public juce::SettableTooltipClient
{
public:
    // Geometry: a row is 16 steps at pitch 41, each with a tie strip above it, the ties shifted by 23 px (the 16th tie therefore
    // extends 23 px past the last step). One row has the sizes of the one-row grid (steps 40 x 34, ties 40 x 26); with two rows the steps
    // (40 x 24) and the ties (40 x 18) are 30% shorter and the rows 52 px apart (an 8 px gap between one row's steps and the next row's ties), so the second row adds only kTwoRowsExtra px.
    static constexpr int kStepsPerRow = 16;
    static constexpr int kWidth  = 678;
    static constexpr int kHeight = 70;              // one row
    static constexpr int kHeightTwoRows = 96;
    static constexpr int kTwoRowsExtra = kHeightTwoRows - kHeight;

    static constexpr int heightFor (int rows) noexcept { return rows > 1 ? kHeightTwoRows : kHeight; }

    /** The grid always shows and edits the selected pattern (its own parameters: the cells are edited directly, whichever pattern the
        sequencer is playing). `lengthSource`, if given, is how many steps the pattern has: cells past it are drawn dimmed, and the grid
        has a second row when it is more than 16. Without it the pattern is taken to have 16 steps. */
    StepGridComponent (juce::AudioProcessorValueTreeState& state, const std::atomic<int>& currentStepSource,
                       UndoHistory& undoHistory, const std::atomic<int>* lengthSource = nullptr);
    ~StepGridComponent() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override;
    void focusLost (FocusChangeType) override;

    /** What a mouse press does: starts a stroke on one cell (number 1..kMaxSteps). With erase the stroke clears cells,
        otherwise it sets the opposite of the pressed cell. With wholeRow the value is applied to every step (or tie) of the pattern. */
    void beginStroke (bool isTie, int number, bool erase, bool wholeRow);
    void endStroke();

    /** Where the faint beat lines and the amber bar lines go: a step is `stepQuarters` long, a beat `beatQuarters` and a bar `barQuarters`
        (all in quarter notes, the pattern counted from its first step). Called from the editor's timer; repaints only when it changed. */
    void setMarks (double stepQuarters, double beatQuarters, double barQuarters);

    /** Whether the end of step number `stepsDone` (1 is the first) falls exactly on a multiple of `unitQuarters` (a beat or a bar). */
    static bool endsOnMultiple (int stepsDone, double stepQuarters, double unitQuarters) noexcept;

    /** The number of grid rows (1 or 2) for a pattern of this many steps. */
    static int rowsFor (int length) noexcept { return length > kStepsPerRow ? 2 : 1; }
    int shownRows() const noexcept { return rowsFor (shownLength()); }

    /** Undo-list text for a stroke that turned the given cells (bit n-1 = cell n) on or off, e.g. "Step 5 on",
        "Steps 3-7 off", "Steps 1, 5, 9 on", "All ties off", "Steps 2-4 and ties 3-4 on". "All" means `cellCount` cells. */
    static juce::String describeStroke (uint32_t stepMask, uint32_t tieMask, bool turnedOn, int cellCount = kNumSteps);

    /** Called from the editor's 100 ms timer. */
    void refresh();

    /** Whether a cell (number 1..kMaxSteps) of the shown pattern is on. */
    bool cellIsOn (bool isTie, int number) const { return isOn ({ isTie, number }); }

    /** The cell under a position, as number 1..kMaxSteps (0 for none), for tests. */
    int cellNumberAt (juce::Point<int> position, bool& isTie) const noexcept
    {
        const auto cell = cellAt (position);
        isTie = cell.isTie;
        return cell.number;
    }

private:
    class CellAccessor;   // invisible per-cell component that carries the accessibility information
    struct Cell { bool isTie = false; int number = 0; };   // number 1..kMaxSteps, 0 = none

    static juce::Rectangle<float> stepBounds (int n, int rows) noexcept;
    static juce::Rectangle<float> tieBounds (int n, int rows) noexcept;
    Cell cellAt (juce::Point<int>) const noexcept;
    int selectedPattern() const noexcept;
    int shownLength() const noexcept;
    int visibleCells() const noexcept { return shownRows() * kStepsPerRow; }
    bool isOn (const Cell&) const;
    void apply (const Cell&, bool value);
    void updateAccessors();

    std::array<std::array<juce::RangedAudioParameter*, kMaxSteps>, kNumPatterns> stepParams {}, tieParams {};
    juce::RangedAudioParameter* activeParam = nullptr;
    const std::atomic<int>* lengthSource = nullptr;
    const std::atomic<int>& currentStep;
    UndoHistory& history;
    std::array<std::unique_ptr<CellAccessor>, 2 * kMaxSteps> accessors;

    bool painting = false;
    bool paintValue = false;
    bool rowFill = false;
    uint32_t changedSteps = 0, changedTies = 0;   // cells the current stroke actually changed
    int strokeCells = kNumSteps;                  // how many cells "all" means for the current stroke
    Cell lastCell;
    Cell cursor { false, 1 };
    bool showCursor = false;
    int shownStep = -1;
    int accessorRows = 0;
    double markStep = 0.25, markBeat = 1.0, markBar = 4.0;
};

/** Compact overview of the four patterns (16 steps + ties each). The outlined strip is the selected pattern, which is also
    the one the grid shows. The strip with bright cells is the one the sequencer is playing; it differs from the selected one
    for up to a bar after a pattern is selected (the sequencer switches at the start of the next cycle), or for as long as no
    audio is running. Every strip shows its pattern's own steps. With more than 16 steps a strip has two lines of 16 cells,
    like the grid's two rows.
    Clicking a strip selects that pattern through onSelect (the same as its PATTERN button; the buttons are the keyboard
    route). */
class PatternPreviewComponent : public juce::Component, public juce::TooltipClient
{
public:
    static constexpr int kWidth  = 296;
    static constexpr int kHeight = 16;
    static constexpr float kCellPitch = 3.5f, kTieShift = 2.0f;   // the ties are shifted like the grid's (23 of 41 px)

    /** `livePatternSource` says which pattern the sequencer is playing; without it the selected pattern is assumed. `lengthSource` is how many steps
        the patterns have: above 16 the strips show 32 cells instead of 16. */
    explicit PatternPreviewComponent (juce::AudioProcessorValueTreeState& state, const std::atomic<int>* livePatternSource = nullptr,
                                      const std::atomic<int>* lengthSource = nullptr);

    /** Called with the pattern number 1..4 when a strip is clicked. */
    std::function<void (int pattern)> onSelect;

    /** Where cell n (0-based) of a strip showing `cells` cells (16 or 32) is drawn, relative to the strip's left edge. Up to 16 cells are one line;
        32 cells are two lines of 16 (steps 1-16 above 17-32, as in the grid), each with the tie line under its steps. */
    static juce::Rectangle<float> stepCell (int cells, int n) noexcept;
    static juce::Rectangle<float> tieCell (int cells, int n) noexcept;

    /** The pattern whose strip is at this position (1..4), or 0 between and outside the strips. */
    static int patternAt (juce::Point<int> position) noexcept;
    /** What a click at this position does: calls onSelect for the strip there. Returns true if it hit a strip. */
    bool selectAt (juce::Point<int> position);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    juce::String getTooltip() override;

    /** Called from the editor's 100 ms timer; repaints only when the shown data changed. */
    void refresh();

    /** The steps (bit n-1 = step n) and ties currently shown for a pattern 1..4, for tests. */
    uint32_t getShownSteps (int pattern) const noexcept   { return shown.steps[static_cast<size_t> (pattern - 1)]; }
    uint32_t getShownTies (int pattern) const noexcept    { return shown.ties[static_cast<size_t> (pattern - 1)]; }

private:
    struct Snapshot
    {
        std::array<uint32_t, kNumPatterns> steps {}, ties {};
        int active = 1, live = 1;   // selected, and the one the sequencer plays
        int cells = kNumSteps;      // how many cells a strip shows: 16 or 32
        bool operator== (const Snapshot& o) const noexcept
        {
            return steps == o.steps && ties == o.ties && active == o.active && live == o.live && cells == o.cells;
        }
    };

    Snapshot read() const;

    std::array<std::array<juce::RangedAudioParameter*, kMaxSteps>, kNumPatterns> stepParams {}, tieParams {};
    juce::RangedAudioParameter* activeParam = nullptr;
    const std::atomic<int>* liveSource = nullptr;
    const std::atomic<int>* lengthSource = nullptr;
    Snapshot shown;
};
} // namespace ug

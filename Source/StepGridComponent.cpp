// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "StepGridComponent.h"

#include <cmath>

#include "ParamControls.h"
#include "Settings.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr float kPitch = 41.0f, kStepW = 40.0f, kTieW = 40.0f, kTieX = 23.0f;

    /** Where the cells of one row go. One row has the sizes of the one-row grid; with two rows the steps and the ties are 30% shorter
        (and the rows are `rowPitch` apart), so that the second row costs only a little height. */
    struct Geometry
    {
        float rowPitch, stepY, stepH, tieY, tieH, tieRadius, tieFont;
        bool numberAtTop;   // the step number sits in the top of a tall step, or in the middle of a short one
    };

    constexpr Geometry kOneRow  { 0.0f,  34.0f, 34.0f, 5.0f, 26.0f, 6.0f, 9.0f, true };
    constexpr Geometry kTwoRows { 52.0f, 20.0f, 24.0f, 0.0f, 18.0f, 4.0f, 8.0f, false };

    constexpr const Geometry& geometryFor (int rows) { return rows > 1 ? kTwoRows : kOneRow; }
}

class StepGridComponent::CellAccessor : public juce::Component
{
public:
    CellAccessor (StepGridComponent& g, bool tie, int n) : grid (g), isTie (tie), number (n)
    {
        setInterceptsMouseClicks (false, false);   // mouse input is handled by the grid itself
        setTitle ((tie ? "Tie " : "Step ") + juce::String (n));
        setDescription (tie ? "Holds the gate level for this step" : "Plays the gate on this step");
    }

    bool isOn() const { return grid.isOn ({ isTie, number }); }

    void toggle()
    {
        grid.beginStroke (isTie, number, false, false);
        grid.endStroke();
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override
    {
        return std::make_unique<Handler> (*this);
    }

private:
    class Handler : public juce::AccessibilityHandler
    {
    public:
        explicit Handler (CellAccessor& c)
            : juce::AccessibilityHandler (c, juce::AccessibilityRole::toggleButton,
                                          juce::AccessibilityActions().addAction (juce::AccessibilityActionType::press,
                                                                                  [&c] { c.toggle(); })),
              cell (c) {}

        juce::AccessibleState getCurrentState() const override
        {
            auto state = juce::AccessibilityHandler::getCurrentState().withCheckable();
            return cell.isOn() ? state.withChecked() : state;
        }

    private:
        CellAccessor& cell;
    };

    StepGridComponent& grid;
    bool isTie;
    int number;
};

StepGridComponent::StepGridComponent (juce::AudioProcessorValueTreeState& state, const std::atomic<int>& source,
                                      UndoHistory& undoHistory, const std::atomic<int>* lengthSourceToUse)
    : lengthSource (lengthSourceToUse), currentStep (source), history (undoHistory)
{
    for (int p = 1; p <= kNumPatterns; ++p)
        for (int n = 1; n <= kMaxSteps; ++n)
        {
            stepParams[static_cast<size_t> (p - 1)][static_cast<size_t> (n - 1)] = state.getParameter (paramId (idx::patternStep (p, n)));
            tieParams[static_cast<size_t> (p - 1)][static_cast<size_t> (n - 1)]  = state.getParameter (paramId (idx::patternTie (p, n)));
        }

    activeParam = state.getParameter (paramId (idx::activePattern));

    setSize (kWidth, kHeight);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setTitle ("Step sequencer grid");
    setDescription ("Arrow keys move, Space toggles a cell, Delete erases it");

    for (int n = 1; n <= kMaxSteps; ++n)
    {
        auto& step = accessors[static_cast<size_t> (n - 1)];
        step = std::make_unique<CellAccessor> (*this, false, n);
        addAndMakeVisible (*step);

        auto& tie = accessors[static_cast<size_t> (kMaxSteps + n - 1)];
        tie = std::make_unique<CellAccessor> (*this, true, n);
        addAndMakeVisible (*tie);
    }

    updateAccessors();
}

StepGridComponent::~StepGridComponent()
{
    endStroke();
}

void StepGridComponent::updateAccessors()
{
    const int rows = shownRows();
    if (rows == accessorRows)
        return;

    // the grid is as tall as its rows need, and the cells are laid out for them
    accessorRows = rows;
    setSize (kWidth, heightFor (rows));

    for (int n = 1; n <= kMaxSteps; ++n)
    {
        const bool shown = n <= rows * kStepsPerRow;
        auto& step = *accessors[static_cast<size_t> (n - 1)];
        auto& tie = *accessors[static_cast<size_t> (kMaxSteps + n - 1)];
        step.setBounds (stepBounds (n, rows).toNearestInt());
        tie.setBounds (tieBounds (n, rows).toNearestInt());
        step.setVisible (shown);
        tie.setVisible (shown);
    }

    repaint();
}

juce::Rectangle<float> StepGridComponent::stepBounds (int n, int rows) noexcept
{
    const auto& g = geometryFor (rows);
    const int row = (n - 1) / kStepsPerRow, column = (n - 1) % kStepsPerRow;
    return { static_cast<float> (column) * kPitch, static_cast<float> (row) * g.rowPitch + g.stepY, kStepW, g.stepH };
}

juce::Rectangle<float> StepGridComponent::tieBounds (int n, int rows) noexcept
{
    const auto& g = geometryFor (rows);
    const int row = (n - 1) / kStepsPerRow, column = (n - 1) % kStepsPerRow;
    return { kTieX + static_cast<float> (column) * kPitch, static_cast<float> (row) * g.rowPitch + g.tieY, kTieW, g.tieH };
}

StepGridComponent::Cell StepGridComponent::cellAt (juce::Point<int> p) const noexcept
{
    const auto point = p.toFloat();
    const int rows = shownRows();
    const auto& g = geometryFor (rows);

    for (int n = 1; n <= visibleCells(); ++n)
    {
        if (stepBounds (n, rows).contains (point)) return { false, n };

        // the strip is thin: the gap down to the step counts as part of the tie
        if (tieBounds (n, rows).withHeight (g.stepY - g.tieY).contains (point)) return { true, n };
    }
    return {};
}

int StepGridComponent::selectedPattern() const noexcept
{
    return activeParam != nullptr ? decodePatternNumber (activeParam->getValue()) : 1;
}

int StepGridComponent::shownLength() const noexcept
{
    return lengthSource != nullptr ? juce::jlimit (1, kMaxSteps, lengthSource->load (std::memory_order_relaxed)) : kNumSteps;
}

bool StepGridComponent::isOn (const Cell& c) const
{
    if (c.number < 1 || c.number > kMaxSteps)
        return false;

    const auto* p = (c.isTie ? tieParams : stepParams)[static_cast<size_t> (selectedPattern() - 1)][static_cast<size_t> (c.number - 1)];
    return p != nullptr && p->getValue() > 0.5f;
}

void StepGridComponent::apply (const Cell& c, bool value)
{
    if (c.number < 1 || c.number > kMaxSteps || isOn (c) == value)
        return;

    setParameterValue ((c.isTie ? tieParams : stepParams)[static_cast<size_t> (selectedPattern() - 1)][static_cast<size_t> (c.number - 1)],
                       value ? 1.0f : 0.0f);

    (c.isTie ? changedTies : changedSteps) |= 1u << (c.number - 1);
}

bool StepGridComponent::endsOnMultiple (int stepsDone, double stepQuarters, double unitQuarters) noexcept
{
    if (stepsDone < 1 || stepQuarters <= 0.0 || unitQuarters <= 0.0)
        return false;

    const double units = static_cast<double> (stepsDone) * stepQuarters / unitQuarters;
    return units >= 1.0 - 1.0e-6 && std::abs (units - std::round (units)) < 1.0e-6;
}

void StepGridComponent::setMarks (double stepQuarters, double beatQuarters, double barQuarters)
{
    if (stepQuarters == markStep && beatQuarters == markBeat && barQuarters == markBar)
        return;

    markStep = stepQuarters;
    markBeat = beatQuarters;
    markBar = barQuarters;
    repaint();
}

juce::String StepGridComponent::describeStroke (uint32_t stepMask, uint32_t tieMask, bool turnedOn, int cellCount)
{
    const auto describeCells = [cellCount] (const juce::String& kind, uint32_t mask) -> juce::String
    {
        int count = 0, lowest = 0, highest = 0;
        for (int n = 1; n <= kMaxSteps; ++n)
            if (((mask >> (n - 1)) & 1u) != 0u)
            {
                ++count;
                if (lowest == 0) lowest = n;
                highest = n;
            }

        if (count == 0)             return {};
        if (count == cellCount)     return "all " + kind + "s";
        if (count == 1)             return kind + " " + juce::String (lowest);
        if (highest - lowest + 1 == count)
            return kind + "s " + juce::String (lowest) + "-" + juce::String (highest);

        if (count > 4)
            return juce::String (count) + " " + kind + "s";

        juce::StringArray numbers;
        for (int n = 1; n <= kMaxSteps; ++n)
            if (((mask >> (n - 1)) & 1u) != 0u)
                numbers.add (juce::String (n));

        return kind + "s " + numbers.joinIntoString (", ");
    };

    const auto steps = describeCells ("step", stepMask);
    const auto ties = describeCells ("tie", tieMask);

    juce::String text = steps.isNotEmpty() && ties.isNotEmpty() ? steps + " and " + ties
                                                               : (steps.isNotEmpty() ? steps : ties);
    if (text.isEmpty())
        return "Edit grid";

    text = text.substring (0, 1).toUpperCase() + text.substring (1);
    return text + (turnedOn ? " on" : " off");
}

void StepGridComponent::refresh()
{
    const int step = currentStep.load (std::memory_order_relaxed);
    if (step != shownStep)
        shownStep = step;

    updateAccessors();
    repaint();   // cheap; keeps cells in sync with host automation and pattern switching
}

void StepGridComponent::paint (juce::Graphics& g)
{
    using namespace ug::theme;

    const int active = currentStep.load (std::memory_order_relaxed);
    const int length = shownLength();
    const int cells = visibleCells();
    const int rows = shownRows();
    const auto& geo = geometryFor (rows);

    // lines at the end of every beat (not after the last step, and not at a row's end); the bar lines are drawn over the cells below
    const auto rowTop = [&geo] (int n) { return static_cast<float> ((n - 1) / kStepsPerRow) * geo.rowPitch; };

    if (Settings::beatDividers())
    {
        g.setColour (textSecondary.withAlpha (0.8f));
        const float top = juce::jmax (0.0f, geo.tieY - 3.0f);
        const float bottom = juce::jmin (static_cast<float> (getHeight()), geo.stepY + geo.stepH + 2.0f);
        for (int n = 1; n < length && n < cells; ++n)
            if (n % kStepsPerRow != 0 && endsOnMultiple (n, markStep, markBeat) && ! endsOnMultiple (n, markStep, markBar))
                g.fillRect (static_cast<float> (n % kStepsPerRow) * kPitch - 1.5f, rowTop (n) + top, 2.0f, bottom - top);
    }

    // a thin line between the rows, in the middle of the gap between one row's steps and the next row's ties
    if (rows > 1)
    {
        const float y = std::floor ((geo.stepY + geo.stepH + geo.rowPitch + geo.tieY) * 0.5f);
        g.setColour (textDim.withAlpha (0.4f));
        g.fillRect (0.0f, y, static_cast<float> (getWidth()), 1.0f);
    }

    // ties first (they sit on a separate row), then steps; cells past the pattern's length are dimmed
    for (int n = 1; n <= cells; ++n)
    {
        const auto r = tieBounds (n, rows);
        const bool on = isOn ({ true, n });

        if (n > length)
            g.beginTransparencyLayer (0.3f);

        if (on)
        {
            g.setColour (accentSoft.withAlpha (0.2f));
            g.fillRoundedRectangle (r.expanded (1.5f), geo.tieRadius + 1.0f);
            g.setGradientFill (juce::ColourGradient::vertical (accentSoft.brighter (0.1f), r.getY(), accentSoft.darker (0.35f), r.getBottom()));
            g.fillRoundedRectangle (r, geo.tieRadius);
            g.setColour (accentSoft.brighter (0.4f));
            g.drawRoundedRectangle (r.reduced (0.5f), geo.tieRadius, 1.0f);
        }
        else
        {
            g.setColour (cellOff.darker (0.1f));
            g.fillRoundedRectangle (r, geo.tieRadius);
            g.setColour (cellOffBorder);
            g.drawRoundedRectangle (r.reduced (0.5f), geo.tieRadius, 1.0f);
        }

        g.setColour (on ? juce::Colour (0xff1a1d24) : textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (geo.tieFont, true));
        g.drawText ("TIE", r.toNearestInt(), juce::Justification::centred, false);

        if (n > length)
            g.endTransparencyLayer();
    }

    for (int n = 1; n <= cells; ++n)
    {
        const auto r = stepBounds (n, rows);
        const bool on = isOn ({ false, n });
        const bool beat = (n - 1) % 4 == 0;

        if (n > length)
            g.beginTransparencyLayer (0.3f);

        if (on)
        {
            g.setColour (accent.withAlpha (0.22f));
            g.fillRoundedRectangle (r.expanded (2.0f), 8.0f);
            g.setGradientFill (juce::ColourGradient::vertical (accent.brighter (0.2f), r.getY(), accent.darker (0.45f), r.getBottom()));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (accent.brighter (0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        }
        else
        {
            g.setColour (beat ? cellOff.brighter (0.1f) : cellOff);
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (beat ? textDim : cellOffBorder);
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        }

        g.setColour (on ? juce::Colour (0xff10131a) : (beat ? textSecondary : textDim));
        g.setFont (UltraGateLookAndFeel::labelFont());
        auto numberArea = r.toNearestInt();
        if (geo.numberAtTop)
            numberArea = numberArea.removeFromTop (16).reduced (0, 1);
        g.drawText (juce::String (n), numberArea, juce::Justification::centred, false);

        if (n > length)
            g.endTransparencyLayer();
    }

    g.setColour (accentSoft.withAlpha (0.9f));
    for (int n = 1; n <= length && n <= cells; ++n)
        if (endsOnMultiple (n, markStep, markBar))
        {
            const float x = static_cast<float> ((n - 1) % kStepsPerRow + 1) * kPitch - 2.0f;   // in the gap after the step, a little wider than a beat line
            g.fillRect (x, rowTop (n) + geo.stepY - 1.0f, 3.0f, geo.stepH + 2.0f);
        }

    // glowing highlight around the active playback step
    if (active >= 1 && active <= cells)
    {
        const auto r = stepBounds (active, rows);
        for (int i = 4; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.09f * static_cast<float> (5 - i)));
            g.drawRoundedRectangle (r.expanded (static_cast<float> (i) * 1.6f), 7.0f + static_cast<float> (i) * 1.6f, 2.0f);
        }
        g.setColour (textPrimary);
        g.drawRoundedRectangle (r.expanded (1.0f), 8.0f, 1.8f);
    }

    // keyboard cursor
    if (showCursor && hasKeyboardFocus (false))
    {
        const auto r = cursor.isTie ? tieBounds (cursor.number, rows) : stepBounds (cursor.number, rows);
        g.setColour (juce::Colours::white);
        g.drawRoundedRectangle (r.expanded (3.0f), 9.0f, 2.0f);
    }
}

void StepGridComponent::beginStroke (bool isTie, int number, bool erase, bool wholeRow)
{
    if (number < 1 || number > kMaxSteps)
        return;

    if (painting)
        endStroke();

    const Cell cell { isTie, number };

    painting = true;
    paintValue = erase ? false : ! isOn (cell);
    changedSteps = changedTies = 0;
    strokeCells = shownLength();   // "all" is every step the pattern has

    history.beginGroup ("Edit grid");   // renamed to say which cells changed when the stroke ends
    rowFill = wholeRow;
    lastCell = cell;

    if (wholeRow)
    {
        for (int n = 1; n <= strokeCells; ++n)
            apply ({ isTie, n }, paintValue);

        // a row fill is described as "all steps" / "all ties" even if some cells already had the value
        auto& changed = isTie ? changedTies : changedSteps;
        if (changed != 0)
            changed = strokeCells >= 32 ? 0xFFFFFFFFu : (1u << strokeCells) - 1u;
    }
    else
    {
        apply (cell, paintValue);
    }

    repaint();
}

void StepGridComponent::endStroke()
{
    if (painting)
    {
        history.setGroupName (describeStroke (changedSteps, changedTies, paintValue, strokeCells));
        history.endGroup();
    }

    painting = false;
    rowFill = false;
    lastCell = {};
}

void StepGridComponent::mouseDown (const juce::MouseEvent& e)
{
    const auto cell = cellAt (e.getPosition());
    if (cell.number < 1)
        return;

    const bool erase = e.mods.isPopupMenu() || e.mods.isAltDown();
    beginStroke (cell.isTie, cell.number, erase, e.mods.isShiftDown());
}

void StepGridComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! painting || rowFill)
        return;

    const auto cell = cellAt (e.getPosition());
    if (cell.number < 1 || (cell.isTie == lastCell.isTie && cell.number == lastCell.number))
        return;

    lastCell = cell;
    apply (cell, paintValue);
    repaint();
}

void StepGridComponent::mouseUp (const juce::MouseEvent&)
{
    endStroke();
}

bool StepGridComponent::keyPressed (const juce::KeyPress& key)
{
    const int code = key.getKeyCode();
    const bool shift = key.getModifiers().isShiftDown();
    const int cells = visibleCells();
    cursor.number = juce::jmin (cursor.number, cells);   // the pattern may have got shorter since the cursor was moved

    if (code == juce::KeyPress::leftKey)       cursor.number = juce::jmax (1, cursor.number - 1);
    else if (code == juce::KeyPress::rightKey) cursor.number = juce::jmin (cells, cursor.number + 1);
    else if (code == juce::KeyPress::upKey)
    {
        if (! cursor.isTie)                         cursor.isTie = true;                // the strip above the step
        else if (cursor.number > kStepsPerRow)      { cursor.isTie = false; cursor.number -= kStepsPerRow; }   // the step of the row above
    }
    else if (code == juce::KeyPress::downKey)
    {
        if (cursor.isTie)                                cursor.isTie = false;
        else if (cursor.number + kStepsPerRow <= cells)  { cursor.isTie = true; cursor.number += kStepsPerRow; }   // the strip of the row below
    }
    else if (code == juce::KeyPress::homeKey)  cursor.number = 1;
    else if (code == juce::KeyPress::endKey)   cursor.number = cells;
    else if (code == juce::KeyPress::spaceKey || code == juce::KeyPress::returnKey)
    {
        beginStroke (cursor.isTie, cursor.number, false, shift);
        endStroke();
    }
    else if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        beginStroke (cursor.isTie, cursor.number, true, shift);
        endStroke();
    }
    else
    {
        return false;   // e.g. Ctrl+Z goes to the editor
    }

    showCursor = true;
    repaint();
    return true;
}

void StepGridComponent::focusGained (juce::Component::FocusChangeType cause)
{
    showCursor = cause != juce::Component::focusChangedByMouseClick;
    repaint();
}

void StepGridComponent::focusLost (juce::Component::FocusChangeType)
{
    showCursor = false;
    repaint();
}

// ---------------------------------------------------------------------------
// PatternPreviewComponent
// ---------------------------------------------------------------------------
PatternPreviewComponent::PatternPreviewComponent (juce::AudioProcessorValueTreeState& state, const std::atomic<int>* livePatternSource,
                                                  const std::atomic<int>* lengthSourceToUse)
    : liveSource (livePatternSource), lengthSource (lengthSourceToUse)
{
    for (int p = 1; p <= kNumPatterns; ++p)
        for (int n = 1; n <= kMaxSteps; ++n)
        {
            stepParams[static_cast<size_t> (p - 1)][static_cast<size_t> (n - 1)] = state.getParameter (paramId (idx::patternStep (p, n)));
            tieParams[static_cast<size_t> (p - 1)][static_cast<size_t> (n - 1)]  = state.getParameter (paramId (idx::patternTie (p, n)));
        }

    activeParam = state.getParameter (paramId (idx::activePattern));
    setInterceptsMouseClicks (true, false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    shown = read();
}

int PatternPreviewComponent::patternAt (juce::Point<int> position) noexcept
{
    constexpr int stripWidth = 74, gap = 2;   // the strips are drawn 74 px apart, each 2 px short of that (see paint)

    if (position.y < 0 || position.y >= kHeight || position.x < 0)
        return 0;

    const int strip = position.x / stripWidth;
    return strip < kNumPatterns && position.x % stripWidth < stripWidth - gap ? strip + 1 : 0;
}

bool PatternPreviewComponent::selectAt (juce::Point<int> position)
{
    const int pattern = patternAt (position);

    if (pattern == 0)
        return false;

    if (onSelect)
        onSelect (pattern);

    return true;
}

void PatternPreviewComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        selectAt (e.getPosition());
}

void PatternPreviewComponent::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (patternAt (e.getPosition()) != 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

juce::String PatternPreviewComponent::getTooltip()
{
    const int pattern = patternAt (getMouseXYRelative());
    return pattern != 0 ? "Select pattern " + juce::String (pattern) + " (same as the PATTERN buttons)" : juce::String();
}

PatternPreviewComponent::Snapshot PatternPreviewComponent::read() const
{
    Snapshot s;
    s.active = activeParam != nullptr ? decodePatternNumber (activeParam->getValue()) : 1;
    s.live = liveSource != nullptr ? juce::jlimit (1, kNumPatterns, liveSource->load()) : s.active;
    s.cells = lengthSource != nullptr && lengthSource->load (std::memory_order_relaxed) > kNumSteps ? kMaxSteps : kNumSteps;

    for (int p = 0; p < kNumPatterns; ++p)
    {
        uint32_t steps = 0, ties = 0;
        for (int n = 0; n < kMaxSteps; ++n)
        {
            const auto* step = stepParams[static_cast<size_t> (p)][static_cast<size_t> (n)];
            const auto* tie = tieParams[static_cast<size_t> (p)][static_cast<size_t> (n)];
            if (step != nullptr && step->getValue() > 0.5f) steps |= 1u << n;
            if (tie != nullptr && tie->getValue() > 0.5f)   ties  |= 1u << n;
        }

        s.steps[static_cast<size_t> (p)] = steps;
        s.ties[static_cast<size_t> (p)]  = ties;
    }

    return s;
}

void PatternPreviewComponent::refresh()
{
    const auto now = read();
    if (! (now == shown))
    {
        shown = now;
        repaint();
    }
}

void PatternPreviewComponent::paint (juce::Graphics& g)
{
    using namespace ug::theme;

    constexpr float stripWidth = 74.0f;

    for (int p = 0; p < kNumPatterns; ++p)
    {
        const bool isSelected = (p + 1) == shown.active;
        const bool isLive = (p + 1) == shown.live;
        const float x0 = static_cast<float> (p) * stripWidth;

        if (isSelected)
        {
            g.setColour (accent.withAlpha (0.18f));
            g.fillRoundedRectangle (x0, 0.0f, stripWidth - 2.0f, static_cast<float> (kHeight), 4.0f);
            g.setColour (accent.withAlpha (0.7f));
            g.drawRoundedRectangle (x0 + 0.5f, 0.5f, stripWidth - 3.0f, static_cast<float> (kHeight) - 1.0f, 4.0f, 1.0f);
        }

        g.setColour (isSelected ? accent : textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.5f, true));
        g.drawText (juce::String (p + 1), juce::Rectangle<float> (x0 + 1.0f, 0.0f, 10.0f, static_cast<float> (kHeight)),
                    juce::Justification::centred, false);

        for (int n = 0; n < shown.cells; ++n)
        {
            const bool stepOn = ((shown.steps[static_cast<size_t> (p)] >> n) & 1u) != 0u;
            const bool tieOn  = ((shown.ties[static_cast<size_t> (p)] >> n) & 1u) != 0u;

            g.setColour (stepOn ? (isLive ? accent : accent.withAlpha (0.6f)) : cellOffBorder);
            g.fillRect (stepCell (shown.cells, n).translated (x0, 0.0f));
            g.setColour (tieOn ? accentSoft : cellOff);
            g.fillRect (tieCell (shown.cells, n).translated (x0, 0.0f));
        }
    }
}

juce::Rectangle<float> PatternPreviewComponent::stepCell (int cells, int n) noexcept
{
    // 12 px of label, then 16 cells, the last tie ending 3 px before the strip outline's edge
    constexpr float lineHeight = 8.0f;
    const bool twoLines = cells > kNumSteps;
    const float x = 12.0f + static_cast<float> (n % kNumSteps) * kCellPitch;
    const float y = twoLines ? static_cast<float> (n / kNumSteps) * lineHeight + 1.0f : 3.0f;
    return { x, y, kCellPitch - 1.0f, twoLines ? 4.0f : 6.0f };
}

juce::Rectangle<float> PatternPreviewComponent::tieCell (int cells, int n) noexcept
{
    // shifted to the right like the grid's ties (23 of its 41 px pitch)
    const auto step = stepCell (cells, n);
    const float x = step.getX() + kTieShift;
    return cells > kNumSteps ? juce::Rectangle<float> (x, step.getBottom() + 1.0f, step.getWidth(), 1.5f)
                             : juce::Rectangle<float> (x, 11.0f, step.getWidth(), 2.0f);
}
} // namespace ug

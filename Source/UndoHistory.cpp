// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "UndoHistory.h"

#include <cmath>

#include "StepGridComponent.h"

namespace ug
{
namespace
{
    /** The pattern a step or tie parameter belongs to (1..4), or 0 for any other parameter. */
    int patternOfParameter (int index) noexcept
    {
        return isCellParameter (index) ? cellOf (index).pattern : 0;
    }
}

class UndoHistory::ParameterAction : public juce::UndoableAction
{
public:
    ParameterAction (UndoHistory& owner, int parameterIndex, float oldValue, float newValue, bool applied = true)
        : history (owner), index (parameterIndex), before (oldValue), after (newValue), alreadyApplied (applied) {}

    // Two edits of the same setting in one step are one action: from the first value to the last. (This is what merges the
    // quick edits that parameterGestureChanged leaves in the same step.)
    juce::UndoableAction* createCoalescedAction (juce::UndoableAction* next) override
    {
        if (auto* other = dynamic_cast<ParameterAction*> (next))
            if (other->index == index)
                return new ParameterAction (history, index, before, other->after, false);

        return nullptr;
    }

    // The change was already applied by the gesture, so the first perform() has nothing to do.
    bool perform() override
    {
        if (alreadyApplied)
        {
            alreadyApplied = false;
            return true;
        }

        history.applyValue (index, after);
        return true;
    }

    bool undo() override
    {
        history.applyValue (index, before);
        return true;
    }

    int getSizeInUnits() override { return 1; }

private:
    UndoHistory& history;
    int index;
    float before, after;
    bool alreadyApplied = true;
};

class UndoHistory::BulkAction : public juce::UndoableAction
{
public:
    BulkAction (UndoHistory& owner, const Values& oldValues, const PresetRef& oldPreset,
                const Values& newValues, const PresetRef& newPreset,
                std::shared_ptr<const MacroLayer> oldLayer, std::shared_ptr<const MacroLayer> newLayer)
        : history (owner), before (oldValues), after (newValues), presetBefore (oldPreset), presetAfter (newPreset),
          layerBefore (std::move (oldLayer)), layerAfter (std::move (newLayer)) {}

    bool perform() override
    {
        if (alreadyApplied)
        {
            alreadyApplied = false;
            return true;
        }

        if (history.applyBulk)
            history.applyBulk (after, presetAfter, layerAfter.get());
        return true;
    }

    bool undo() override
    {
        if (history.applyBulk)
            history.applyBulk (before, presetBefore, layerBefore.get());
        return true;
    }

    int getSizeInUnits() override { return kNumParams; }

private:
    UndoHistory& history;
    Values before, after;
    PresetRef presetBefore, presetAfter;
    std::shared_ptr<const MacroLayer> layerBefore, layerAfter;
    bool alreadyApplied = true;
};

UndoHistory::UndoHistory (juce::AudioProcessorValueTreeState& state, ApplyValues applyBulkFunction)
    : applyBulk (std::move (applyBulkFunction))
{
    for (int i = 0; i < kNumParams; ++i)
    {
        parameters[static_cast<size_t> (i)] = state.getParameter (paramId (i));

        if (auto* p = parameters[static_cast<size_t> (i)])
            p->addListener (this);
    }
}

UndoHistory::~UndoHistory()
{
    for (auto* p : parameters)
        if (p != nullptr)
            p->removeListener (this);
}

void UndoHistory::parameterGestureChanged (int parameterIndex, bool gestureIsStarting)
{
    if (! juce::MessageManager::existsAndIsCurrentThread()
         || ! juce::isPositiveAndBelow (parameterIndex, kNumParams))
        return;

    auto* parameter = parameters[static_cast<size_t> (parameterIndex)];
    if (parameter == nullptr)
        return;

    auto& gesture = gestures[static_cast<size_t> (parameterIndex)];

    if (gestureIsStarting)
    {
        if (gesture.depth++ == 0)
        {
            gesture.startValue = parameter->getValue();
            gesture.merging = false;
        }

        // A lone gesture starts its own step; gestures inside a group (or alongside another gesture) join the open one.
        // A lone gesture on the setting that was edited just before (and is still the newest step) joins that step instead.
        if (activeGestures++ == 0 && groupDepth == 0)
        {
            gesture.merging = gesture.depth == 1 && mergeWindowMs > 0 && lastLoneIndex == parameterIndex
                                && ! isPatternParameter (parameterIndex)
                                && static_cast<int> (now() - lastLoneTime) <= mergeWindowMs;

            if (! gesture.merging)
                startStep ("Change " + parameter->getName (32));
        }
    }
    else if (gesture.depth > 0)
    {
        --activeGestures;

        if (--gesture.depth == 0)
        {
            const float finalValue = parameter->getValue();
            const bool lone = groupDepth == 0 && activeGestures == 0;
            const bool wantedMerge = gesture.merging;   // decided when the gesture started
            gesture.merging = false;

            if (std::abs (finalValue - gesture.startValue) > 1.0e-6f)
            {
                const bool merging = wantedMerge && lone && lastLoneIndex == parameterIndex
                                       && ! undoLog.empty() && ! undoLog.back().bulk && ! undoLog.back().changes.empty();
                float firstValue = gesture.startValue;

                if (merging)
                {
                    auto& last = undoLog.back().changes.back();   // the UndoManager coalesces the new action into the newest one
                    firstValue = last.before;
                    last.after = finalValue;
                }
                else
                {
                    // No step was begun at the start of a gesture that expected to merge; begin one now if it can't after all.
                    if (wantedMerge && lone)
                        startStep ("Change " + parameter->getName (32));

                    currentStep().changes.push_back ({ parameterIndex, patternOfParameter (parameterIndex), gesture.startValue, finalValue });
                }

                manager.perform (new ParameterAction (*this, parameterIndex, gesture.startValue, finalValue));

                // A lone edit is named after what it did, e.g. "Gate Gain: 1.6 dB -> 4.1 dB"; edits inside a group keep the group's name.
                if (lone)
                {
                    manager.setCurrentTransactionName (describeParameterChange (
                        parameterIndex, firstValue, finalValue,
                        [parameter] (int, float value) { return parameter->getText (value, 0); }));

                    lastLoneIndex = parameterIndex;
                    lastLoneTime = now();
                }
                else
                {
                    lastLoneIndex = -1;
                }
            }
        }
    }
}

void UndoHistory::applyValue (int index, float value)
{
    if (auto* parameter = parameters[static_cast<size_t> (index)])
        parameter->setValueNotifyingHost (value);
}

void UndoHistory::startStep (const juce::String& name)
{
    manager.beginNewTransaction (name);
    stepPending = true;
    lastLoneIndex = -1;   // whatever was merging into the previous step cannot any more
}

UndoHistory::Step& UndoHistory::currentStep()
{
    if (stepPending || undoLog.empty())
    {
        undoLog.emplace_back();
        redoLog.clear();   // a new change drops the steps that were undone, as the UndoManager does
        stepPending = false;
    }

    return undoLog.back();
}

void UndoHistory::trimLogs()
{
    // The UndoManager forgets the oldest steps when it is full; the log forgets the same ones.
    const auto drop = [] (std::vector<Step>& log, size_t keep)
    {
        if (log.size() > keep)
            log.erase (log.begin(), log.begin() + static_cast<std::ptrdiff_t> (log.size() - keep));
    };

    drop (undoLog, static_cast<size_t> (manager.getUndoDescriptions().size()));
    drop (redoLog, static_cast<size_t> (manager.getRedoDescriptions().size()));
}

void UndoHistory::beginGroup (const juce::String& name)
{
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;

    if (groupDepth++ == 0)
        startStep (name);
}

void UndoHistory::endGroup()
{
    if (groupDepth > 0 && juce::MessageManager::existsAndIsCurrentThread())
        --groupDepth;
}

void UndoHistory::recordBulkChange (const juce::String& name,
                                    const Values& before, const PresetRef& presetBefore,
                                    const Values& after, const PresetRef& presetAfter,
                                    const MacroLayer* layerBefore, const MacroLayer* layerAfter)
{
    if (! juce::MessageManager::existsAndIsCurrentThread())
        return;

    const auto keep = [] (const MacroLayer* layer) { return layer != nullptr ? std::make_shared<const MacroLayer> (*layer) : std::shared_ptr<const MacroLayer>(); };
    const auto oldLayer = keep (layerBefore), newLayer = keep (layerAfter);

    startStep (name);
    currentStep().bulk = std::make_shared<const Bulk> (Bulk { before, after, presetBefore, presetAfter, oldLayer, newLayer });
    manager.perform (new BulkAction (*this, before, presetBefore, after, presetAfter, oldLayer, newLayer));
}

bool UndoHistory::undo()
{
    if (! juce::MessageManager::existsAndIsCurrentThread() || ! manager.undo())
        return false;

    if (! undoLog.empty())
    {
        redoLog.push_back (std::move (undoLog.back()));
        undoLog.pop_back();
    }

    lastLoneIndex = -1;
    return true;
}

bool UndoHistory::redo()
{
    if (! juce::MessageManager::existsAndIsCurrentThread() || ! manager.redo())
        return false;

    if (! redoLog.empty())
    {
        undoLog.push_back (std::move (redoLog.back()));
        redoLog.pop_back();
    }

    lastLoneIndex = -1;
    return true;
}

void UndoHistory::setGroupName (const juce::String& name)
{
    if (juce::MessageManager::existsAndIsCurrentThread())
        manager.setCurrentTransactionName (name);
}

namespace
{
    juce::StringArray limitedNames (juce::StringArray names, int maxEntries)
    {
        for (auto& name : names)
            if (name.isEmpty())
                name = "Change";

        if (names.size() > maxEntries)
            names.removeRange (juce::jmax (0, maxEntries), names.size() - juce::jmax (0, maxEntries));

        return names;
    }
}

juce::StringArray UndoHistory::getUndoNames (int maxEntries) const
{
    return limitedNames (manager.getUndoDescriptions(), maxEntries);
}

juce::StringArray UndoHistory::getRedoNames (int maxEntries) const
{
    return limitedNames (manager.getRedoDescriptions(), maxEntries);
}

int UndoHistory::undoSteps (int count)
{
    int done = 0;
    while (done < count && undo())
        ++done;
    return done;
}

int UndoHistory::redoSteps (int count)
{
    int done = 0;
    while (done < count && redo())
        ++done;
    return done;
}

void UndoHistory::clear()
{
    manager.clearUndoHistory();
    undoLog.clear();
    redoLog.clear();
    stepPending = true;
    lastLoneIndex = -1;
}

juce::StringArray describePreview (const UndoHistory::Preview& preview, bool undoing, int requested,
                                   const ValueTextFn& valueText, int maxLines)
{
    juce::StringArray lines;
    const int steps = preview.steps > 0 ? preview.steps : requested;
    lines.add ((undoing ? "Undo " : "Redo ") + juce::String (steps) + (steps == 1 ? " step:" : " steps:"));

    // settings that are not cells of the grid
    for (const auto& item : preview.changes)
        if (item.pattern == 0)
            lines.add (describeParameterChange (item.index, item.from, item.to, valueText));

    // cells: one line per pattern
    for (int pattern = 1; pattern <= kNumPatterns; ++pattern)
    {
        uint32_t stepsOn = 0, tiesOn = 0, stepsOff = 0, tiesOff = 0;
        for (const auto& item : preview.changes)
            if (item.pattern == pattern)
            {
                const bool isTie = item.index > kMaxSteps;
                const uint32_t bit = 1u << ((item.index - 1) % kMaxSteps);
                (item.to > 0.5f ? (isTie ? tiesOn : stepsOn) : (isTie ? tiesOff : stepsOff)) |= bit;
            }

        juce::StringArray parts;
        if ((stepsOn | tiesOn) != 0u)   parts.add (StepGridComponent::describeStroke (stepsOn, tiesOn, true));
        if ((stepsOff | tiesOff) != 0u) parts.add (StepGridComponent::describeStroke (stepsOff, tiesOff, false));

        if (! parts.isEmpty())
            lines.add ("Pattern " + juce::String (pattern) + ": " + parts.joinIntoString (", "));
    }

    if (preview.presetChanges)
        lines.add ("Preset: " + (preview.preset.isValid() ? preview.preset.bank + " / " + preview.preset.name : juce::String ("Init")));

    if (preview.macroChanges)
        lines.add ("Macro names and assignments");

    if (lines.size() == 1)
        lines.add ("No change: the steps cancel each other out.");

    if (lines.size() > maxLines)
    {
        const int left = lines.size() - (maxLines - 1);
        lines.removeRange (maxLines - 1, left);
        lines.add ("...and " + juce::String (left) + " more");
    }

    return lines;
}

UndoHistory::Preview UndoHistory::preview (bool undoing, int count)
{
    Preview result;
    trimLogs();

    auto& log = undoing ? undoLog : redoLog;
    const int steps = juce::jmin (count, static_cast<int> (log.size()));
    if (steps <= 0)
        return result;

    result.steps = steps;

    // Play the steps on a copy of the settings, the way undo (or redo) would, and see what is different at the end.
    Values state {};
    for (size_t i = 0; i < state.size(); ++i)
        state[i] = parameters[i] != nullptr ? parameters[i]->getValue() : 0.0f;

    const Values start = state;

    const auto set = [&] (const Change& c, float value) { state[static_cast<size_t> (c.index)] = value; };

    for (int n = 0; n < steps; ++n)
    {
        const auto& step = log[log.size() - 1 - static_cast<size_t> (n)];

        if (step.bulk != nullptr)
        {
            state = undoing ? step.bulk->before : step.bulk->after;
            result.presetChanges = true;
            result.preset = undoing ? step.bulk->presetBefore : step.bulk->presetAfter;

            if (step.bulk->layerBefore != nullptr && step.bulk->layerAfter != nullptr && *step.bulk->layerBefore != *step.bulk->layerAfter)
                result.macroChanges = true;
        }
        else if (undoing)
        {
            for (auto change = step.changes.rbegin(); change != step.changes.rend(); ++change)
                set (*change, change->before);
        }
        else
        {
            for (const auto& change : step.changes)
                set (change, change.after);
        }
    }

    for (int i = 0; i < kNumParams; ++i)
    {
        const float was = start[static_cast<size_t> (i)], will = state[static_cast<size_t> (i)];

        if (isCellParameter (i))
        {
            // a cell: its number counts steps 1..kMaxSteps and then ties kMaxSteps + 1..2 * kMaxSteps, and it belongs to its pattern
            if ((was > 0.5f) != (will > 0.5f))
            {
                const auto cell = cellOf (i);
                result.changes.push_back ({ (cell.isTie ? kMaxSteps : 0) + cell.number, cell.pattern, was > 0.5f ? 1.0f : 0.0f, will > 0.5f ? 1.0f : 0.0f });
            }
        }
        else if (std::abs (was - will) > 1.0e-6f)
        {
            result.changes.push_back ({ i, 0, was, will });
        }
    }

    return result;
}
} // namespace ug

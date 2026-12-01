// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <functional>
#include <memory>
#include <vector>

#include <juce_audio_processors/juce_audio_processors.h>

#include "Macros.h"
#include "ParameterSpec.h"
#include "UndoWording.h"
#include "PresetTypes.h"

namespace ug
{
/**
 * Undo / redo for user edits of the parameters.
 *
 * Only edits made through a parameter change gesture (dial drags, typed values, button clicks, host UI edits)
 * and explicit bulk changes (loading a preset) are recorded. Writes without a gesture - host automation playback,
 * the pattern-memory mirroring from the audio thread, state restore - are never recorded.
 *
 * A gesture on its own is one undo step. Wrap several edits in beginGroup() / endGroup() (or ScopedUndoGroup)
 * to make them one step. All methods must be called on the message thread; calls from other threads are ignored.
 */
class UndoHistory : private juce::AudioProcessorParameter::Listener
{
public:
    using Values = std::array<float, kNumParams>;
    /** Applies a complete set of normalised parameter values, the preset that is active with them (an empty reference for none) and, when the step
        recorded them, the macro layer (nullptr: leave the layer as it is). Used by undo / redo of bulk changes. */
    using ApplyValues = std::function<void (const Values&, const PresetRef& preset, const MacroLayer* macroLayer)>;

    UndoHistory (juce::AudioProcessorValueTreeState& state, ApplyValues applyBulk);
    ~UndoHistory() override;

    /** Edits of one parameter that follow each other within this many milliseconds are one step (holding an arrow key, a
        run of mouse-wheel notches, a few quick drags). 0 turns merging off. The clock is the time source (for tests). */
    static constexpr int kDefaultMergeWindowMs = 700;
    void setMergeWindowMs (int milliseconds) noexcept                  { mergeWindowMs = milliseconds; }
    void setClock (std::function<uint32_t()> milliseconds)             { clock = std::move (milliseconds); }

    /** One setting that would change if a step were undone or redone. A cell (step or tie) has the pattern it belongs to and a number
        that counts steps 1..kMaxSteps and then ties kMaxSteps + 1..2 * kMaxSteps; anything else has pattern 0. */
    struct PreviewItem { int index; int pattern; float from, to; };

    /** What undoing (or redoing) the nearest `count` steps would do, worked out without doing it: the net change of every
        setting, and the preset that would be loaded if one of the steps was a preset load. */
    struct Preview
    {
        std::vector<PreviewItem> changes;
        bool presetChanges = false;
        bool macroChanges = false;   // the macro layer (names, assignments) is different at the end
        PresetRef preset;          // empty = no preset (Init)
        int steps = 0;             // how many steps it covers (fewer than asked for if there are not that many)
    };
    Preview preview (bool undoing, int count);

    void beginGroup (const juce::String& name);
    void endGroup();

    /** Records a change that has already been applied (e.g. a preset load). The macro layers (both, or neither) say what the layer was and is: a change
        of the assignments alone passes the same values twice. */
    void recordBulkChange (const juce::String& name,
                           const Values& before, const PresetRef& presetBefore,
                           const Values& after, const PresetRef& presetAfter,
                           const MacroLayer* layerBefore = nullptr, const MacroLayer* layerAfter = nullptr);

    bool canUndo() const { return manager.canUndo(); }
    bool canRedo() const { return manager.canRedo(); }
    bool undo();
    bool redo();
    void clear();

    /** Renames the step being recorded by the current group (or the next one, if nothing has been recorded yet). */
    void setGroupName (const juce::String& name);

    /** Names of the recorded steps, nearest first: the first undo name is what UNDO would undo next, the first redo
        name is what REDO would redo next. At most maxEntries are returned; unnamed steps are called "Change". */
    juce::StringArray getUndoNames (int maxEntries = 25) const;
    juce::StringArray getRedoNames (int maxEntries = 25) const;

    /** Undoes (redoes) up to `count` steps, as if the button had been pressed that many times.
        Returns how many steps were actually performed. */
    int undoSteps (int count);
    int redoSteps (int count);

private:
    class ParameterAction;
    class BulkAction;

    /** One recorded change of a setting, kept next to the UndoManager (which cannot list what is in an old step). */
    struct Change { int index; int pattern; float before, after; };
    struct Bulk
    {
        Values before, after;
        PresetRef presetBefore, presetAfter;
        std::shared_ptr<const MacroLayer> layerBefore, layerAfter;   // null when the step did not record the layer
    };
    struct Step
    {
        std::vector<Change> changes;
        std::shared_ptr<const Bulk> bulk;   // set for a preset load or similar: it replaces everything
    };

    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int parameterIndex, bool gestureIsStarting) override;

    struct Gesture { int depth = 0; float startValue = 0.0f; bool merging = false; };

    /** Sets a parameter for undo / redo. */
    void applyValue (int index, float value);

    void startStep (const juce::String& name);          // begins an UndoManager step and the matching log entry
    Step& currentStep();                                 // the log entry of the step being recorded (made on first use)
    void trimLogs();                                     // the UndoManager drops old steps; so does the log
    uint32_t now() const { return clock ? clock() : juce::Time::getMillisecondCounter(); }

    std::array<juce::RangedAudioParameter*, kNumParams> parameters {};
    std::array<Gesture, kNumParams> gestures {};
    ApplyValues applyBulk;
    std::function<uint32_t()> clock;
    int mergeWindowMs = kDefaultMergeWindowMs;

    std::vector<Step> undoLog, redoLog;   // newest last, like the UndoManager's stacks (the redo log's last entry is the next redo)
    bool stepPending = true;              // an UndoManager step was begun and has no action yet: the next change starts a log entry
    int lastLoneIndex = -1;               // the parameter of the last single edit, while that edit is still the newest step
    uint32_t lastLoneTime = 0;

    // Keeps at least 100 steps; older ones are dropped once the total size exceeds 2000 units.
    juce::UndoManager manager { 2000, 100 };
    int groupDepth = 0;
    int activeGestures = 0;
};

/** Groups every edit made during its lifetime into a single undo step. */
class ScopedUndoGroup
{
public:
    ScopedUndoGroup (UndoHistory& history, const juce::String& name) : target (history) { target.beginGroup (name); }
    ~ScopedUndoGroup() { target.endGroup(); }

    ScopedUndoGroup (const ScopedUndoGroup&) = delete;
    ScopedUndoGroup& operator= (const ScopedUndoGroup&) = delete;

private:
    UndoHistory& target;
};
/** The text of a preview, one line per change: a heading ("Undo 3 steps:"), the settings that change ("Gate Gain: 4.1 dB -> 1.6 dB"),
    the cells of each pattern that turn on or off ("Pattern 2: Steps 3-7 off"), and the preset that would be loaded. Long lists
    are cut to `maxLines` lines with a count of what is left out. `requested` is how many steps were asked about. */
juce::StringArray describePreview (const UndoHistory::Preview& preview, bool undoing, int requested,
                                   const ValueTextFn& valueText, int maxLines = 7);

} // namespace ug

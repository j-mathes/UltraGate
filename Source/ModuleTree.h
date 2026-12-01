// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <juce_gui_basics/juce_gui_basics.h>

#include "ModuleSummary.h"

namespace ug
{
/** The parts of the RANDOMIZER panel's module tree, after the Mutate / Randomize panes of Massive XL: a group (a lock above an icon button) with a tree of slots, each a
    numbered circle that triggers one module, the module's name and what it holds now, and a small lock. */

/** A padlock: open (the module changes), closed (locked) or half (some of a group's modules are locked). */
class LockButton : public juce::Button
{
public:
    enum class State { unlocked, locked, mixed };

    LockButton();

    void setState (State newState);
    State getState() const noexcept { return state; }

    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    State state = State::unlocked;
};

/** The square icon of a group. Pressing it triggers every module of the group. */
class GroupButton : public juce::Button
{
public:
    enum class Glyph { gate, pattern, channel };

    GroupButton (Glyph glyph, juce::Colour accent);

    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    Glyph glyph;
    juce::Colour accent;
};

/** The numbered circle of a slot. Pressing it triggers that one module. */
class SlotButton : public juce::Button
{
public:
    SlotButton (const juce::String& number, juce::Colour accent);

    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    juce::String number;
    juce::Colour accent;
};

/** One row of the tree: the circle, the module's name and state, and its lock. */
class ModuleSlot : public juce::Component
{
public:
    static constexpr int kHeight = 24, kCircle = 20, kLockSize = 14;

    ModuleSlot (const juce::String& number, juce::Colour accent, int nameWidth);

    void setSummary (const ModuleSummary& summary);
    void setLocked (bool shouldBeLocked);
    void setLockEnabled (bool enabled);
    bool isLocked() const noexcept     { return lock.getState() == LockButton::State::locked; }
    const ModuleSummary& getSummary() const noexcept { return summary; }

    SlotButton& getTrigger() noexcept  { return trigger; }
    LockButton& getLock() noexcept     { return lock; }

    void setNames (const juce::String& triggerTitle, const juce::String& lockTitle, const juce::String& triggerTip, const juce::String& lockTip);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::Colour accent;
    int nameWidth;
    ModuleSummary summary;
    SlotButton trigger;
    LockButton lock;
};

/** A group: a title, a lock and an icon button on the left, and a tree of slots to the right of them. */
class ModuleGroup : public juce::Component
{
public:
    static constexpr int kTitleHeight = 18, kIconSize = 36, kTrunkWidth = 48;

    /** `nameWidth` is the width of the column of module names in the slots (0: the slots show only their state, as the patterns do). */
    ModuleGroup (const juce::String& title, GroupButton::Glyph glyph, juce::Colour accent, const std::vector<juce::String>& slotNumbers, int nameWidth);

    int getNumSlots() const noexcept          { return slots.size(); }
    ModuleSlot& getSlot (int index) noexcept  { return *slots[index]; }
    LockButton& getLock() noexcept            { return lock; }
    GroupButton& getIcon() noexcept           { return icon; }
    int preferredHeight() const noexcept      { return kTitleHeight + slots.size() * ModuleSlot::kHeight + 4; }

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    juce::String title;
    juce::Colour accent;
    GroupButton icon;
    LockButton lock;
    juce::OwnedArray<ModuleSlot> slots;
};
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#pragma once

#include <array>
#include <functional>

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Animator.h"
#include "Macros.h"
#include "ParamControls.h"

namespace ug
{
/** The pad of the MORPH panel: a square with the four corners (1 top left, 2 top right, 3 bottom left, 4 bottom right) and the puck. A click or a drag puts the puck there; the arrow keys
    move it (Shift: finely) and the keys 1 to 4 put it on a corner. Dim while the morph is off. While the animator is on it moves the puck: the pad then shows the path and the puck's trail,
    and the mouse and the keys leave the puck alone. */
class MorphPad : public juce::Component
{
public:
    struct Callbacks
    {
        std::function<float()> getX, getY;                 // the puck, 0 to 1
        std::function<void (float, float)> setPuck;        // moves it
        std::function<void (bool)> gesture;                // a drag starts (true) or ends (false): one undo step
        std::function<bool()> isOn;
        std::function<std::array<float, kNumCorners>()> getWeights;
        std::function<bool()> isAnimating;                 // the animator moves the puck
        std::function<AnimatorSettings()> getAnimator;
        std::function<double()> getPhase;                  // where the animator is on its path, 0 to 1
        std::function<animator::Shape()> getShape;         // the path's shape on the pad
        std::function<bool()> isEditing;                   // EDIT SHAPE is on: the pad shows the frame and its handles and a drag changes the shape (not the puck)
        std::function<bool()> isLocked;                    // the shape is locked: nothing changes it
        std::function<void (bool)> shapeGesture;           // a drag of the shape starts (true) or ends (false): one undo step
        std::function<void (int, juce::Point<float>, bool)> shapeDrag;   // what is dragged (see MorphPad::Drag), where the mouse is on the pad (0 to 1, and beyond), Shift
        std::function<void()> shapeReset;                  // double-click
        std::function<void (float)> shapeWheel;            // the wheel: bigger or smaller
    };

    /** What a drag of the pad changes while the shape is edited. */
    enum Drag { dragNone = -1, dragMove = 0, dragRotate = 1, dragScale = 2 };

    explicit MorphPad (Callbacks callbacks);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

    /** Where in the pad (0 to 1 on both axes) a point of the component is. */
    juce::Point<float> toPad (juce::Point<float> p) const;
    /** The same without the limit to the pad (the handles of the shape can be pulled outside it). */
    juce::Point<float> toPadUnlimited (juce::Point<float> p) const;
    juce::Rectangle<float> padArea() const;
    juce::Point<float> puckPosition() const;
    /** What a click or drag at this point does (for tests). */
    void placeAt (juce::Point<float> p);

    /** The handles of the shape's frame, in the pad component's coordinates: the size handle (the lower right corner of the frame) and the rotation handle (on a stem above it). */
    struct Handles { juce::Point<float> size, rotate, stemFrom; };
    Handles getHandles() const;
    /** The drag that starts at a point of the component while the shape is edited: a handle, or the body (a move). */
    int dragAt (juce::Point<float> p) const;

private:
    // the parts of paint(), in the order they are drawn
    void paintBackground (juce::Graphics&, juce::Rectangle<float> area, bool on) const;
    void paintCorners (juce::Graphics&, juce::Rectangle<float> area, juce::Colour colour, bool on) const;
    void paintAnimator (juce::Graphics&, juce::Rectangle<float> area, juce::Colour colour);
    void paintShapeFrame (juce::Graphics&, juce::Rectangle<float> area, juce::Colour colour, const animator::Shape& shape, bool shapeLocked) const;
    void paintPuck (juce::Graphics&, juce::Colour colour, bool on) const;

    Callbacks cb;
    bool dragging = false;
    int shapeDragKind = dragNone, hoverKind = dragNone;
    juce::Point<float> grab;   // where in the shape a move took hold, so that it does not jump to the mouse

    // the animator's path as it is drawn: built again only when the settings that shape it or the pad's size change
    juce::Path cachedPath;
    AnimatorSettings cachedPathFor;
    bool cachedPathMade = false;
    juce::Rectangle<float> cachedPathArea;
};

/** A small round button of the pad's corners: a dice (random macro values in the snapshot) or a store icon (the macros as they are now). */
class CornerButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Kind { dice, store };

    CornerButton (Kind kindOfButton, int cornerIndex);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; down = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

    void trigger() { if (onClick) onClick(); }
    Kind getKind() const noexcept { return kind; }
    int getCorner() const noexcept { return corner; }

private:
    Kind kind;
    int corner;
    bool hover = false, down = false;
};

/** A small button of the animator's paths: a drawing of the path, lit when it is the one in use. */
class PathButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit PathButton (int pathIndex);

    std::function<void()> onClick;

    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { hover = false; down = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override  { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override   { repaint(); }

    void trigger() { if (onClick) onClick(); }
    void setSelected (bool nowSelected);
    bool isSelected() const noexcept { return selected; }
    int getPath() const noexcept { return path; }

private:
    int path;
    bool selected = false, hover = false, down = false;
};

/** The MORPH panel (PLAN_generators.md 6.2 and 6.3), in the side panel: the pad with its four snapshots, the eight macros with their morph switches, what the puck is doing, and the animator
    that moves it.

    The snapshots are eight macro values each. The puck blends them; a macro whose morph switch is on takes the blend as its value (its dial then only shows it), the others keep their
    dials. A corner's dice gives it random values, its store button keeps the macros as they are now. The animator moves the puck along one of twelve paths. Every edit is one undo step, made by
    the processor; the page keeps no state of its own. */
class MorphPage : public juce::Component, private juce::Timer
{
public:
    struct Actions
    {
        std::function<MacroLayer()> getLayer;
        std::function<float()> getPuckX, getPuckY;
        std::function<void (float, float)> setPuck;
        std::function<void (bool)> puckGesture;
        std::function<float (int)> getMacroValue;
        std::function<bool (int)> isMorphed;
        std::function<void (bool)> setEnabled;
        std::function<void (int, bool)> setSwitch;
        std::function<void (bool)> setAllSwitches;
        std::function<void (int)> randomise;
        std::function<void (int)> capture;
        std::function<void()> clearSnapshots;
        std::function<void (const juce::String&)> status;
        std::function<bool()> isAnimatorOn;
        std::function<void (bool)> setAnimatorOn;
        std::function<std::pair<float, float>()> getLivePuck;               // where the puck is (the animator's place while it is on)
        std::function<double()> getPhase;
        std::function<void (const AnimatorSettings&, const juce::String&)> setAnimator;   // one undo step
        std::function<void (const AnimatorSettings&)> previewAnimator;      // a drag of the speed or the shape: heard, but no step yet
        std::function<bool()> isEditingShape;                               // EDIT SHAPE (kept by the editor, so that it stays when the panel is closed and opened)
        std::function<void (bool)> setEditingShape;
    };

    MorphPage (juce::AudioProcessorValueTreeState& state, Actions actions);
    ~MorphPage() override;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Brings everything up to date (also done by a timer). */
    void refresh();

    // for tests
    MorphPad& getPad() noexcept { return pad; }
    CornerButton& getCornerButton (int corner, CornerButton::Kind kind);
    StateButton& getPowerButton() noexcept { return powerButton; }
    StateButton& getMacroSwitch (int macro);
    juce::Slider& getDial (int macro);
    juce::String getReadout() const { return readout.getText(); }
    juce::String getWeightText (int corner) const;
    StateButton& getAllOnButton() noexcept { return allOnButton; }
    StateButton& getAllOffButton() noexcept { return allOffButton; }
    StateButton& getClearButton() noexcept { return clearButton; }
    bool isDialShowingMorph (int macro) const;
    StateButton& getAnimatorButton() noexcept { return animatorButton; }
    PathButton& getPathButton (int path) { return *pathButtons[path]; }
    StateButton& getReverseButton() noexcept { return reverseButton; }
    StateButton& getSyncButton() noexcept { return syncButton; }
    StateButton& getModeButton (AnimatorMode mode) noexcept { return modeButtons[static_cast<size_t> (mode)]; }
    juce::Slider& getSpeedSlider() noexcept { return speedSlider; }
    juce::String getSpeedText() const { return speedLabel.getText(); }

    // the shape
    StateButton& getEditButton() noexcept { return editButton; }
    StateButton& getLockButton() noexcept { return lockButton; }
    StateButton& getFlipButton() noexcept { return flipButton; }
    StateButton& getResetShapeButton() noexcept { return resetShapeButton; }
    static constexpr int kNumShapeDials = 6;   // SIZE, STRETCH, ROTATE, MOVE X, MOVE Y, START
    juce::Slider& getShapeDial (int index);
    juce::String getShapeDialLabel (int index) const;
    bool isShapeEditing() const noexcept { return editing; }

private:
    class Column;
    class ShapeDial;

    void timerCallback() override;
    void speedChanged();
    std::pair<float, float> puckNow() const;
    /** The settings the page shows, with the change made by `edit`, as one undo step called `name`. */
    void changeAnimator (const juce::String& name, const std::function<void (AnimatorSettings&)>& edit);
    /** A drag of the shape on the pad (or of one of its dials): `begin` takes the settings it starts from, `end` makes the whole drag one undo step. */
    void shapeGesture (bool begin, const juce::String& undoName = "Animator shape");
    void shapeDrag (int what, juce::Point<float> padPoint, bool shift);
    /** Makes `settings` heard while the shape is being dragged (no undo step yet). */
    void shapePreview (const AnimatorSettings& settings);

    Actions actions;
    MorphPad pad;
    juce::OwnedArray<CornerButton> cornerButtons;
    juce::OwnedArray<Column> columns;
    StateButton powerButton, allOnButton, allOffButton, clearButton;
    juce::Label readout;
    std::array<juce::Label, kNumCorners> weightLabels;
    std::array<float, kNumCorners> shownWeights {};
    MacroLayer shownLayer;
    float shownX = -1.0f, shownY = -1.0f;

    StateButton animatorButton, reverseButton, syncButton;
    std::array<StateButton, 3> modeButtons;
    juce::OwnedArray<PathButton> pathButtons;
    juce::Slider speedSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Label speedCaption, speedLabel;
    bool animating = false, updatingSpeed = false, draggingSpeed = false, speedIsSynced = true;
    int timerHz = 15;
    AnimatorSettings speedDragStart;

    // the shape
    StateButton editButton, lockButton, flipButton, resetShapeButton;
    juce::OwnedArray<ShapeDial> shapeDials;
    animator::Shape shownShape;
    AnimatorSettings shapeFor;
    bool shapeMade = false, editing = false;
    bool shapeDragging = false;
    AnimatorSettings shapeDragStart;   // where a drag of the shape (on the pad or with a dial) began, and what it is now
    AnimatorSettings shapeDragNow;
    juce::String shapeUndoName;
};
} // namespace ug

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "MorphPage.h"

#include "ParameterSpec.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
// ===========================================================================
// MorphPad
// ===========================================================================
MorphPad::MorphPad (Callbacks callbacks)
    : cb (std::move (callbacks))
{
    setWantsKeyboardFocus (true);
    setTitle ("Morph pad");
    setDescription ("The puck blends the four snapshots. Click or drag to move it, use the arrow keys (Shift: finely), or press 1 to 4 to put it on a corner.");
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

juce::Rectangle<float> MorphPad::padArea() const
{
    const auto r = getLocalBounds().toFloat().reduced (10.0f);
    const float side = juce::jmin (r.getWidth(), r.getHeight());
    return r.withSizeKeepingCentre (side, side);
}

juce::Point<float> MorphPad::toPad (juce::Point<float> p) const
{
    const auto a = padArea();
    return { juce::jlimit (0.0f, 1.0f, (p.x - a.getX()) / a.getWidth()), juce::jlimit (0.0f, 1.0f, (p.y - a.getY()) / a.getHeight()) };
}

juce::Point<float> MorphPad::toPadUnlimited (juce::Point<float> p) const
{
    const auto a = padArea();
    return { (p.x - a.getX()) / a.getWidth(), (p.y - a.getY()) / a.getHeight() };
}

MorphPad::Handles MorphPad::getHandles() const
{
    const auto a = padArea();
    const auto shape = cb.getShape ? cb.getShape() : animator::Shape();
    const auto toPx = [&a] (std::pair<float, float> q) { return juce::Point<float> (a.getX() + q.first * a.getWidth(), a.getY() + q.second * a.getHeight()); };

    Handles h;
    const auto keep = a.reduced (7.0f);   // a handle is always on the pad, so that it can be reached (the frame of a turned shape reaches past its edge)
    const auto onPad = [&keep] (juce::Point<float> p) { return juce::Point<float> (juce::jlimit (keep.getX(), keep.getRight(), p.x), juce::jlimit (keep.getY(), keep.getBottom(), p.y)); };
    h.size = onPad (toPx (shape.framePoint (shape.halfX, shape.halfY)));
    h.stemFrom = toPx (shape.framePoint (0.0f, -shape.halfY));

    // the rotation handle is above the frame (in its own axes); where that would be off the pad it goes inside the frame instead
    const float stem = 22.0f / a.getWidth();
    const std::pair<float, float> outside { shape.framePoint (0.0f, -shape.halfY - stem) };
    const bool fits = outside.first > 0.02f && outside.first < 0.98f && outside.second > 0.02f && outside.second < 0.98f;
    h.rotate = onPad (toPx (fits ? outside : shape.framePoint (0.0f, -shape.halfY + stem)));
    return h;
}

int MorphPad::dragAt (juce::Point<float> p) const
{
    const auto h = getHandles();

    if (p.getDistanceFrom (h.size) <= 9.0f)   return dragScale;
    if (p.getDistanceFrom (h.rotate) <= 9.0f) return dragRotate;
    return dragMove;
}

juce::Point<float> MorphPad::puckPosition() const
{
    const auto a = padArea();
    return { a.getX() + (cb.getX ? cb.getX() : 0.0f) * a.getWidth(), a.getY() + (cb.getY ? cb.getY() : 0.0f) * a.getHeight() };
}

void MorphPad::placeAt (juce::Point<float> p)
{
    const auto q = toPad (p);

    if (cb.setPuck)
        cb.setPuck (q.x, q.y);

    repaint();
}

void MorphPad::mouseDown (const juce::MouseEvent& e)
{
    // EDIT SHAPE: a handle or the body of the shape is taken (and nothing, when it is locked)
    if (cb.isEditing && cb.isEditing())
    {
        if (e.mods.isPopupMenu() || (cb.isLocked && cb.isLocked()))
            return;

        grabKeyboardFocus();
        shapeDragKind = dragAt (e.position);

        if (shapeDragKind == dragMove)
        {
            const auto shape = cb.getShape ? cb.getShape() : animator::Shape();
            const auto at = toPadUnlimited (e.position);
            grab = { at.x - shape.centreX, at.y - shape.centreY };
        }

        if (cb.shapeGesture)
            cb.shapeGesture (true);

        mouseDrag (e);
        return;
    }

    if (e.mods.isPopupMenu() || (cb.isAnimating && cb.isAnimating()))
        return;   // the animator moves the puck

    grabKeyboardFocus();
    dragging = true;

    if (cb.gesture)
        cb.gesture (true);

    placeAt (e.position);
}

void MorphPad::mouseDrag (const juce::MouseEvent& e)
{
    if (shapeDragKind != dragNone)
    {
        auto at = toPadUnlimited (e.position);

        if (shapeDragKind == dragMove)
            at = { at.x - grab.x, at.y - grab.y };

        if (cb.shapeDrag)
            cb.shapeDrag (shapeDragKind, at, e.mods.isShiftDown());

        repaint();
        return;
    }

    if (dragging)
        placeAt (e.position);
}

void MorphPad::mouseUp (const juce::MouseEvent& e)
{
    if (shapeDragKind != dragNone)
    {
        mouseDrag (e);
        shapeDragKind = dragNone;

        if (cb.shapeGesture)
            cb.shapeGesture (false);

        return;
    }

    if (! dragging)
        return;

    placeAt (e.position);
    dragging = false;

    if (cb.gesture)
        cb.gesture (false);
}

void MorphPad::mouseMove (const juce::MouseEvent& e)
{
    const bool editing = cb.isEditing && cb.isEditing() && ! (cb.isLocked && cb.isLocked());
    const int now = editing ? dragAt (e.position) : dragNone;

    if (now != hoverKind)
    {
        hoverKind = now;
        setMouseCursor (now == dragScale || now == dragRotate ? juce::MouseCursor::PointingHandCursor
                                                              : (now == dragMove ? juce::MouseCursor::DraggingHandCursor
                                                                                 : (cb.isAnimating && cb.isAnimating() ? juce::MouseCursor::NormalCursor : juce::MouseCursor::CrosshairCursor)));
        repaint();
    }
}

void MorphPad::mouseExit (const juce::MouseEvent&)
{
    if (hoverKind != dragNone)
    {
        hoverKind = dragNone;
        repaint();
    }
}

void MorphPad::mouseDoubleClick (const juce::MouseEvent&)
{
    if (cb.isEditing && cb.isEditing() && ! (cb.isLocked && cb.isLocked()) && cb.shapeReset)
        cb.shapeReset();
}

void MorphPad::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (cb.isEditing && cb.isEditing())
    {
        if (! (cb.isLocked && cb.isLocked()) && cb.shapeWheel)
            cb.shapeWheel (wheel.deltaY);

        return;
    }

    juce::Component::mouseWheelMove (e, wheel);
}

bool MorphPad::keyPressed (const juce::KeyPress& key)
{
    if ((cb.isAnimating && cb.isAnimating()) || (cb.isEditing && cb.isEditing()))
        return false;

    const float x = cb.getX ? cb.getX() : 0.0f, y = cb.getY ? cb.getY() : 0.0f;
    const float step = key.getModifiers().isShiftDown() ? 0.005f : 0.02f;
    float dx = 0.0f, dy = 0.0f;

    if (key.isKeyCode (juce::KeyPress::leftKey))       dx = -step;
    else if (key.isKeyCode (juce::KeyPress::rightKey)) dx = step;
    else if (key.isKeyCode (juce::KeyPress::upKey))    dy = -step;
    else if (key.isKeyCode (juce::KeyPress::downKey))  dy = step;

    float nx = x, ny = y;
    bool handled = false;

    if (dx != 0.0f || dy != 0.0f)
    {
        nx = juce::jlimit (0.0f, 1.0f, x + dx);
        ny = juce::jlimit (0.0f, 1.0f, y + dy);
        handled = true;
    }
    else
    {
        const auto character = key.getTextCharacter();

        if (character >= '1' && character <= '4')
        {
            nx = morph::cornerX (character - '1');
            ny = morph::cornerY (character - '1');
            handled = true;
        }
    }

    if (! handled)
        return false;

    if (cb.gesture)
        cb.gesture (true);

    if (cb.setPuck)
        cb.setPuck (nx, ny);

    if (cb.gesture)
        cb.gesture (false);

    repaint();
    return true;
}

void MorphPad::paint (juce::Graphics& g)
{
    const auto area = padArea();
    const bool on = cb.isOn && cb.isOn();
    const auto colour = on ? theme::macro : theme::textDim;

    paintBackground (g, area, on);
    paintCorners (g, area, colour, on);
    paintAnimator (g, area, colour);
    paintPuck (g, colour, on);

    if (hasKeyboardFocus (false))
    {
        g.setColour (theme::textPrimary);
        g.drawRoundedRectangle (area.reduced (1.5f), 7.0f, 1.5f);
    }
}

void MorphPad::paintBackground (juce::Graphics& g, juce::Rectangle<float> area, bool on) const
{
    g.setColour (theme::cellOff);
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (theme::cellOffBorder);
    g.drawRoundedRectangle (area, 8.0f, 1.0f);

    // a grid of dots, as the pad of a synthesizer has
    g.setColour (theme::textDim.withAlpha (on ? 0.45f : 0.25f));
    constexpr int dots = 17;
    for (int i = 0; i < dots; ++i)
        for (int j = 0; j < dots; ++j)
            g.fillEllipse (area.getX() + area.getWidth() * (static_cast<float> (i) + 0.5f) / static_cast<float> (dots) - 1.0f,
                           area.getY() + area.getHeight() * (static_cast<float> (j) + 0.5f) / static_cast<float> (dots) - 1.0f, 2.0f, 2.0f);
}

void MorphPad::paintCorners (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, bool on) const
{
    // the corners, each glowing as much as it counts at the puck (kept inside the pad)
    const auto weights = cb.getWeights ? cb.getWeights() : std::array<float, kNumCorners> {};

    {
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path inside;
        inside.addRoundedRectangle (area, 8.0f);
        g.reduceClipRegion (inside);

        for (int c = 0; c < kNumCorners; ++c)
        {
            const float cx = area.getX() + morph::cornerX (c) * area.getWidth(), cy = area.getY() + morph::cornerY (c) * area.getHeight();
            const float w = weights[static_cast<size_t> (c)];
            const float radius = 22.0f + 46.0f * w;

            juce::ColourGradient glow (colour.withAlpha (on ? 0.10f + 0.40f * w : 0.05f), cx, cy, colour.withAlpha (0.0f), cx + radius, cy, true);
            g.setGradientFill (glow);
            g.fillEllipse (cx - radius, cy - radius, radius * 2.0f, radius * 2.0f);
        }
    }
}

void MorphPad::paintAnimator (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour)
{
    // the animator: the path, and a trail behind the puck that fades out (also while the shape is edited)
    const bool editingShape = cb.isEditing && cb.isEditing();
    const bool shapeLocked = cb.isLocked && cb.isLocked();

    if (((cb.isAnimating && cb.isAnimating()) || editingShape) && cb.getAnimator)
    {
        const auto settings = cb.getAnimator();
        const auto shape = cb.getShape ? cb.getShape() : animator::makeShape (settings);
        const double phase = cb.getPhase ? cb.getPhase() : 0.0;
        const auto toPoint = [&] (double at)
        {
            const auto q = shape.at (at);
            return juce::Point<float> (area.getX() + q.first * area.getWidth(), area.getY() + q.second * area.getHeight());
        };

        if (! cachedPathMade || cachedPathFor != settings || cachedPathArea != area)
        {
            cachedPath.clear();
            constexpr int segments = 200;
            cachedPath.startNewSubPath (toPoint (0.0));
            for (int i = 1; i <= segments; ++i)
                cachedPath.lineTo (toPoint (static_cast<double> (i) / segments));

            cachedPathFor = settings;
            cachedPathMade = true;
            cachedPathArea = area;
        }

        g.setColour (colour.withAlpha (editingShape ? 0.55f : 0.28f));
        g.strokePath (cachedPath, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (cb.isAnimating && cb.isAnimating())
        {
            constexpr int trail = 24;
            constexpr double length = 0.14;   // of a trip
            auto from = toPoint (phase - length);
            for (int i = 1; i <= trail; ++i)
            {
                const auto to = toPoint (phase - length * (1.0 - static_cast<double> (i) / trail));
                g.setColour (colour.withAlpha (0.75f * static_cast<float> (i) / trail));
                g.drawLine ({ from, to }, 2.4f);
                from = to;
            }
        }

        if (editingShape)
            paintShapeFrame (g, area, colour, shape, shapeLocked);
    }
}

/** The frame round the shape, with the handles that size and turn it (dim and hollow when the shape is locked). */
void MorphPad::paintShapeFrame (juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour, const animator::Shape& shape, bool shapeLocked) const
{
    juce::Graphics::ScopedSaveState saved (g);
    g.reduceClipRegion (area.toNearestInt());   // the frame of a turned shape can reach past the pad's edge
    const auto corner = [&] (float sx, float sy)
    {
        const auto q = shape.framePoint (sx * shape.halfX, sy * shape.halfY);
        return juce::Point<float> (area.getX() + q.first * area.getWidth(), area.getY() + q.second * area.getHeight());
    };

    juce::Path frame;
    frame.startNewSubPath (corner (-1.0f, -1.0f));
    frame.lineTo (corner (1.0f, -1.0f));
    frame.lineTo (corner (1.0f, 1.0f));
    frame.lineTo (corner (-1.0f, 1.0f));
    frame.closeSubPath();

    const float dashes[] = { 4.0f, 3.0f };
    juce::Path dashed;
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, frame, dashes, 2);
    const auto handleColour = shapeLocked ? theme::textDim : theme::textPrimary;
    g.setColour (handleColour.withAlpha (shapeLocked ? 0.5f : 0.7f));
    g.fillPath (dashed);

    const auto h = getHandles();
    g.setColour (handleColour.withAlpha (shapeLocked ? 0.5f : 0.8f));
    g.drawLine ({ h.stemFrom, h.rotate }, 1.0f);

    const auto drawHandle = [&] (juce::Point<float> at, bool circle, bool hot)
    {
        const auto box = juce::Rectangle<float> (10.0f, 10.0f).withCentre (at);

        if (! shapeLocked)
        {
            g.setColour (hot ? colour : theme::cellOff);
            circle ? g.fillEllipse (box) : g.fillRect (box);
        }

        g.setColour (handleColour.withAlpha (shapeLocked ? 0.5f : 0.95f));
        circle ? g.drawEllipse (box, 1.3f) : g.drawRect (box, 1.3f);
    };
    drawHandle (h.size, false, hoverKind == dragScale || shapeDragKind == dragScale);
    drawHandle (h.rotate, true, hoverKind == dragRotate || shapeDragKind == dragRotate);

    if (shapeLocked)
    {
        g.setColour (theme::textDim);
        g.setFont (UltraGateLookAndFeel::captionFont());
        g.drawText ("SHAPE LOCKED", area.toNearestInt().removeFromBottom (20), juce::Justification::centred, false);
    }
}

void MorphPad::paintPuck (juce::Graphics& g, juce::Colour colour, bool on) const
{
    // the puck
    const auto p = puckPosition();
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (p.x - 11.0f, p.y - 9.0f, 22.0f, 22.0f);
    g.setColour (colour.withAlpha (0.3f));
    g.fillEllipse (p.x - 12.0f, p.y - 12.0f, 24.0f, 24.0f);
    g.setColour (colour);
    g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
    g.setColour (theme::textPrimary.withAlpha (on ? 0.9f : 0.5f));
    g.drawEllipse (p.x - 10.0f, p.y - 10.0f, 20.0f, 20.0f, 1.3f);
}

// ===========================================================================
// CornerButton
// ===========================================================================
CornerButton::CornerButton (Kind kindOfButton, int cornerIndex)
    : kind (kindOfButton), corner (cornerIndex)
{
    setWantsKeyboardFocus (true);
    const auto number = juce::String (corner + 1);

    if (kind == Kind::dice)
    {
        setTitle ("Random snapshot " + number);
        setTooltip ("Snapshot " + number + ": give it random macro values (one undo step)");
    }
    else
    {
        setTitle ("Store snapshot " + number);
        setTooltip ("Snapshot " + number + ": store the macros as they are now (one undo step)");
    }

    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void CornerButton::mouseUp (const juce::MouseEvent& e)
{
    const bool inside = getLocalBounds().contains (e.getPosition());
    const bool wasDown = down;
    down = false;
    repaint();

    if (wasDown && inside && ! e.mods.isPopupMenu())
        trigger();
}

bool CornerButton::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        trigger();
        return true;
    }

    return false;
}

void CornerButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const auto colour = theme::macro;

    g.setColour (down ? colour.withAlpha (0.3f) : (hover ? theme::cellOffBorder : theme::cellOff));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (hover ? colour : theme::cellOffBorder);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);

    if (hasKeyboardFocus (false))
    {
        g.setColour (theme::textPrimary);
        g.drawRoundedRectangle (bounds.reduced (1.5f), 5.0f, 1.5f);
    }

    const auto c = bounds.getCentre();
    g.setColour (hover ? theme::textPrimary : colour);

    if (kind == Kind::dice)
    {
        const auto face = juce::Rectangle<float> (12.0f, 12.0f).withCentre (c);
        g.drawRoundedRectangle (face, 2.5f, 1.3f);

        for (const auto offset : { juce::Point<float> (-3.2f, -3.2f), { 3.2f, -3.2f }, { 0.0f, 0.0f }, { -3.2f, 3.2f }, { 3.2f, 3.2f } })
            g.fillEllipse (c.x + offset.x - 1.0f, c.y + offset.y - 1.0f, 2.0f, 2.0f);
    }
    else
    {
        // four brackets round a dot: "take what is there"
        const float h = 6.5f, arm = 3.5f;
        juce::Path brackets;
        for (const int sx : { -1, 1 })
            for (const int sy : { -1, 1 })
            {
                const float x = c.x + static_cast<float> (sx) * h, y = c.y + static_cast<float> (sy) * h;
                brackets.startNewSubPath (x - static_cast<float> (sx) * arm, y);
                brackets.lineTo (x, y);
                brackets.lineTo (x, y - static_cast<float> (sy) * arm);
            }
        g.strokePath (brackets, juce::PathStrokeType (1.4f));
        g.fillEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f);
    }
}

// ===========================================================================
// PathButton
// ===========================================================================
PathButton::PathButton (int pathIndex)
    : path (pathIndex)
{
    setWantsKeyboardFocus (true);
    setTitle ("Animator path: " + animator::pathName (path));
    setTooltip ("Path " + juce::String (path + 1) + ": " + animator::pathName (path) + " (one undo step)");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void PathButton::setSelected (bool nowSelected)
{
    if (selected != nowSelected)
    {
        selected = nowSelected;
        repaint();
    }
}

void PathButton::mouseUp (const juce::MouseEvent& e)
{
    const bool inside = getLocalBounds().contains (e.getPosition());
    const bool wasDown = down;
    down = false;
    repaint();

    if (wasDown && inside && ! e.mods.isPopupMenu())
        trigger();
}

bool PathButton::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        trigger();
        return true;
    }

    return false;
}

void PathButton::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const auto colour = theme::macro;

    g.setColour (selected ? colour.withAlpha (0.28f) : (down ? colour.withAlpha (0.15f) : theme::cellOff));
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (selected || hover ? colour : theme::cellOffBorder);
    g.drawRoundedRectangle (bounds, 5.0f, selected ? 1.6f : 1.0f);

    if (hasKeyboardFocus (false))
    {
        g.setColour (theme::textPrimary);
        g.drawRoundedRectangle (bounds.reduced (1.5f), 4.0f, 1.5f);
    }

    const auto icon = bounds.reduced (6.0f, 5.0f);
    juce::Path drawing;
    constexpr int segments = 72;

    for (int i = 0; i <= segments; ++i)
    {
        const auto q = animator::pointAt (path, static_cast<double> (i) / segments);
        const juce::Point<float> p (icon.getX() + q.first * icon.getWidth(), icon.getY() + q.second * icon.getHeight());

        if (i == 0)
            drawing.startNewSubPath (p);
        else
            drawing.lineTo (p);
    }

    g.setColour (selected ? theme::textPrimary : (hover ? colour : theme::textSecondary));
    g.strokePath (drawing, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ===========================================================================
// MorphPage::Column: one macro, with its dial and its morph switch
// ===========================================================================
class MorphPage::Column : public juce::Component
{
public:
    Column (MorphPage& ownerPage, juce::AudioProcessorValueTreeState& state, int macroIndex)
        : owner (ownerPage),
          index (macroIndex),
          param (*state.getParameter (paramId (idx::macro (macroIndex + 1)))),
          attachment (param, dial, nullptr)
    {
        dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        dial.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        dial.setColour (juce::Slider::rotarySliderFillColourId, theme::macro);
        dial.setVelocityBasedMode (false);
        dial.setWantsKeyboardFocus (true);
        dial.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)); };
        dial.tooltipProvider = [this] { return name + ": " + param.getCurrentValueAsText() + (morphed ? " (driven by the morph)" : juce::String()); };
        dial.onReset = [this] { setParameterValue (&param, param.getDefaultValue()); };
        dial.onNudge = [this] (float delta) { setParameterValue (&param, param.getValue() + delta); };
        addAndMakeVisible (dial);

        morphSwitch.accent = theme::macro;
        morphSwitch.fontHeight = 8.5f;
        morphSwitch.accessibleToggle = true;
        morphSwitch.getText = [] { return juce::String ("MORPH"); };
        morphSwitch.isLit = [this] { return ((owner.shownLayer.morph.mask >> index) & 1u) != 0u; };
        morphSwitch.onClick = [this]
        {
            if (owner.actions.setSwitch)
                owner.actions.setSwitch (index, ((owner.shownLayer.morph.mask >> index) & 1u) == 0u);

            owner.refresh();
        };
        morphSwitch.setTitle ("Morph switch " + juce::String (index + 1));
        addAndMakeVisible (morphSwitch);
    }

    void update (const MacroLayer& layer, bool nowMorphed, float value)
    {
        const auto newName = macros::displayName (layer, index);

        if (newName != name)
        {
            name = newName;
            morphSwitch.setTooltip ("On: the puck drives " + name + " (its dial then only shows the value). Off: " + name + " keeps its own dial.");
            morphSwitch.setTitle ("Morph switch for " + name);
            repaint();
        }

        if (nowMorphed != morphed)
        {
            morphed = nowMorphed;
            dial.setEnabled (! morphed);
            dial.setAlpha (morphed ? 0.75f : 1.0f);

            if (! morphed)
                dial.setValue (value, juce::dontSendNotification);
        }

        if (morphed)
            dial.setValue (value, juce::dontSendNotification);

        morphSwitch.refresh();
    }

    bool showsMorph() const noexcept { return morphed; }
    juce::Slider& getDial() noexcept { return dial; }
    StateButton& getSwitch() noexcept { return morphSwitch; }

    void resized() override
    {
        auto area = getLocalBounds();
        dial.setBounds (area.removeFromTop (36).withSizeKeepingCentre (36, 36));
        nameArea = area.removeFromTop (14);
        area.removeFromTop (2);
        morphSwitch.setBounds (area.removeFromTop (18).withSizeKeepingCentre (juce::jmin (area.getWidth(), 58), 18));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (theme::macro);
        g.setFont (UltraGateLookAndFeel::captionFont());
        g.drawFittedText (juce::String (index + 1) + "  " + name, nameArea, juce::Justification::centred, 1, 0.8f);
    }

private:
    MorphPage& owner;
    const int index;
    juce::RangedAudioParameter& param;
    KnobSlider dial;
    juce::SliderParameterAttachment attachment;
    StateButton morphSwitch;
    juce::Rectangle<int> nameArea;
    juce::String name;
    bool morphed = false;
};

// ===========================================================================
// MorphPage::ShapeDial: one of the shape's settings (size, stretch, rotation, place, start), a small dial with its name under it
// ===========================================================================
class MorphPage::ShapeDial : public juce::Component
{
public:
    struct Spec
    {
        const char* name;
        double minimum, maximum, interval, fallback;
        std::function<double (const AnimatorSettings&)> get;
        std::function<void (AnimatorSettings&, double)> set;
        std::function<juce::String (double)> text;
        const char* undoName;
    };

    ShapeDial (MorphPage& ownerPage, Spec specOfDial)
        : owner (ownerPage), spec (std::move (specOfDial))
    {
        dial.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        dial.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        dial.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        dial.setRange (spec.minimum, spec.maximum, spec.interval);
        dial.setValue (spec.fallback, juce::dontSendNotification);
        dial.setColour (juce::Slider::rotarySliderFillColourId, theme::macro);
        dial.setVelocityBasedMode (false);
        dial.setWantsKeyboardFocus (true);
        dial.setTitle (juce::String ("Shape ") + spec.name);
        dial.getProperties().set ("noReadout", true);
        dial.tooltipProvider = [this] { return juce::String (spec.name) + ": " + spec.text (dial.getValue()) + (owner.shownLayer.animator.locked ? " (the shape is locked)" : ""); };
        dial.onReset = [this] { setTo (spec.fallback); };
        dial.onDoubleClick = [this] { setTo (spec.fallback); };
        dial.onNudge = [this] (float delta) { setTo (juce::jlimit (spec.minimum, spec.maximum, dial.getValue() + static_cast<double> (delta) * (spec.maximum - spec.minimum))); };
        const juce::Component::SafePointer<ShapeDial> self (this);
        dial.onContextMenu = [self]
        {
            if (self == nullptr)
                return;

            juce::PopupMenu menu;
            menu.addItem (1, "Reset to default (" + self->spec.text (self->spec.fallback) + ")");
            menu.showMenuAsync (juce::PopupMenu::Options(), [self] (int result)
            {
                if (self != nullptr && result == 1)
                    self->setTo (self->spec.fallback);
            });
        };
        dial.onDragStart = [this]
        {
            dragging = true;
            owner.shapeGesture (true, spec.undoName);
            repaint();
        };
        dial.onValueChange = [this] { valueChanged(); };
        dial.onDragEnd = [this]
        {
            dragging = false;
            owner.shapeGesture (false, spec.undoName);
            repaint();
        };
        dial.addMouseListener (this, false);
        addAndMakeVisible (dial);
        setTitle (juce::String ("Shape ") + spec.name);
    }

    /** Brings the dial to the settings (not while it is being dragged), and greys it while the shape is locked. */
    void update (const AnimatorSettings& settings)
    {
        if (! dragging)
        {
            updating = true;
            dial.setValue (spec.get (settings), juce::dontSendNotification);
            updating = false;
        }

        const bool enabled = ! settings.locked;

        if (dial.isEnabled() != enabled)
        {
            dial.setEnabled (enabled);
            setAlpha (enabled ? 1.0f : 0.45f);
        }

        repaint (labelArea());
    }

    juce::Slider& getDial() noexcept { return dial; }
    juce::String getLabelText() const { return showsValue() ? spec.text (dial.getValue()) : juce::String (spec.name); }
    bool showsValue() const noexcept { return labelHover || dragging; }

    void resized() override
    {
        auto area = getLocalBounds();
        dial.setBounds (area.removeFromTop (28).withSizeKeepingCentre (26, 26));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (showsValue() ? theme::textPrimary : theme::macro);
        g.setFont (UltraGateLookAndFeel::uiFont (9.5f, true));
        g.drawFittedText (getLabelText(), labelArea(), juce::Justification::centred, 1, 0.8f);
    }

    void mouseEnter (const juce::MouseEvent& e) override { hover (e); }
    void mouseMove (const juce::MouseEvent& e) override  { hover (e); }
    void mouseDrag (const juce::MouseEvent& e) override  { hover (e); }
    void mouseExit (const juce::MouseEvent& e) override  { hover (e); }

private:
    juce::Rectangle<int> labelArea() const { return getLocalBounds().removeFromBottom (12); }

    void hover (const juce::MouseEvent& e)
    {
        const bool over = labelArea().contains (e.getEventRelativeTo (this).getPosition());

        if (over != labelHover)
        {
            labelHover = over;
            repaint (labelArea());
        }
    }

    void setTo (double value)
    {
        dial.setValue (juce::jlimit (spec.minimum, spec.maximum, value), juce::sendNotificationSync);
    }

    void valueChanged()
    {
        if (updating)
            return;

        if (dragging)
        {
            auto settings = owner.shapeDragStart;
            spec.set (settings, dial.getValue());
            owner.shapePreview (settings);
        }
        else
        {
            const auto value = dial.getValue();
            owner.changeAnimator (spec.undoName, [this, value] (AnimatorSettings& s) { spec.set (s, value); });
        }

        repaint (labelArea());
    }

    MorphPage& owner;
    Spec spec;
    KnobSlider dial;
    bool labelHover = false, dragging = false, updating = false;
};

// ===========================================================================
// MorphPage
// ===========================================================================
namespace
{
    constexpr int kPadSide = 308;     // the pad component (the pad itself is 10 px inside it on every side)
    constexpr int kCornerRow = 26;    // a row of corner buttons above and below the pad
    constexpr int kRightX = 336;      // the right column
    constexpr int kMacroRowY = kCornerRow + kPadSide + kCornerRow + 6;
    constexpr int kMacroColumnHeight = 74;
    constexpr int kShapeRowY = kMacroRowY + kMacroColumnHeight + 2;   // the strip of the shape's controls under the macros
}

MorphPage::MorphPage (juce::AudioProcessorValueTreeState& state, Actions a)
    : actions (std::move (a)),
      pad ({ [this] { return puckNow().first; },
             [this] { return puckNow().second; },
             [this] (float x, float y) { if (actions.setPuck) actions.setPuck (x, y); },
             [this] (bool begin) { if (actions.puckGesture) actions.puckGesture (begin); },
             [this] { return shownLayer.morph.enabled; },
             [this] { return shownWeights; },
             [this] { return animating; },
             [this] { return shownLayer.animator; },
             [this] { return actions.getPhase ? actions.getPhase() : 0.0; },
             [this] { return shownShape; },
             [this] { return editing; },
             [this] { return shownLayer.animator.locked; },
             [this] (bool begin) { shapeGesture (begin); },
             [this] (int what, juce::Point<float> point, bool shift) { shapeDrag (what, point, shift); },
             [this]
             {
                 if (! shownLayer.animator.locked)
                     changeAnimator ("Animator shape reset", [] (AnimatorSettings& s) { s = animator::plainShape (s, true); });
             },
             [this] (float delta)
             {
                 if (! shownLayer.animator.locked && delta != 0.0f)
                     changeAnimator ("Animator size", [delta] (AnimatorSettings& s) { s.size *= 1.0f + 0.5f * delta; });
             } })
{
    addAndMakeVisible (pad);

    for (int corner = 0; corner < kNumCorners; ++corner)
        for (const auto kind : { CornerButton::Kind::dice, CornerButton::Kind::store })
        {
            auto* button = cornerButtons.add (new CornerButton (kind, corner));
            button->onClick = [this, corner, kind]
            {
                if (kind == CornerButton::Kind::dice)
                {
                    if (actions.randomise)
                        actions.randomise (corner);
                }
                else if (actions.capture)
                {
                    actions.capture (corner);
                }

                refresh();
            };
            addAndMakeVisible (button);
        }

    for (int m = 0; m < kNumMacros; ++m)
        addAndMakeVisible (columns.add (new Column (*this, state, m)));

    powerButton.accent = theme::macro;
    powerButton.fontHeight = 12.0f;
    powerButton.accessibleToggle = true;
    powerButton.getText = [this] { return juce::String (shownLayer.morph.enabled ? "MORPH ON" : "MORPH OFF"); };
    powerButton.isLit = [this] { return shownLayer.morph.enabled; };
    powerButton.onClick = [this]
    {
        if (actions.setEnabled)
            actions.setEnabled (! shownLayer.morph.enabled);

        refresh();
    };
    powerButton.setTooltip ("On: the puck drives the macros that have their MORPH switch on, with the values it blends from the four snapshots. Off: every macro keeps its own dial.");
    addAndMakeVisible (powerButton);

    const auto setUpButton = [this] (StateButton& button, const juce::String& text, const juce::String& tip, std::function<void()> action)
    {
        button.accent = theme::macro;
        button.fontHeight = 10.5f;
        button.getText = [text] { return text; };
        button.isLit = [] { return false; };
        button.onClick = [this, action] { action(); refresh(); };
        button.setTooltip (tip);
        addAndMakeVisible (button);
    };
    setUpButton (allOnButton, "ALL ON", "Switch the morph on for every macro", [this] { if (actions.setAllSwitches) actions.setAllSwitches (true); });
    setUpButton (allOffButton, "ALL OFF", "Switch the morph off for every macro: they all keep their own dials", [this] { if (actions.setAllSwitches) actions.setAllSwitches (false); });
    setUpButton (clearButton, "CLEAR SNAPSHOTS", "Put all four snapshots back to 0", [this] { if (actions.clearSnapshots) actions.clearSnapshots(); });

    readout.setFont (UltraGateLookAndFeel::labelFont());
    readout.setColour (juce::Label::textColourId, theme::textSecondary);
    readout.setTitle ("Puck position");
    addAndMakeVisible (readout);

    for (auto& label : weightLabels)
    {
        label.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
        label.setColour (juce::Label::textColourId, theme::textSecondary);
        addAndMakeVisible (label);
    }

    // --- the animator ---------------------------------------------------------------------------------------------------------------------
    animatorButton.accent = theme::macro;
    animatorButton.fontHeight = 12.0f;
    animatorButton.accessibleToggle = true;
    animatorButton.getText = [this] { return juce::String (animating ? "ANIMATOR ON" : "ANIMATOR OFF"); };
    animatorButton.isLit = [this] { return animating; };
    animatorButton.onClick = [this]
    {
        if (actions.setAnimatorOn)
            actions.setAnimatorOn (! animating);

        refresh();
    };
    animatorButton.setTooltip ("On: the animator moves the puck along the path below (locked to the host's bar position while it plays, free-running when it is stopped). Off: the puck stays where you put it.");
    addAndMakeVisible (animatorButton);

    for (int p = 0; p < kNumAnimatorPaths; ++p)
    {
        auto* button = pathButtons.add (new PathButton (p));
        button->onClick = [this, p] { changeAnimator ("Animator path", [p] (AnimatorSettings& s) { s.path = p; }); };
        addAndMakeVisible (button);
    }

    const auto setUpToggle = [this] (StateButton& button, const juce::String& text, const juce::String& tip, std::function<bool()> lit, std::function<void()> action)
    {
        button.accent = theme::macro;
        button.fontHeight = 10.0f;
        button.accessibleToggle = true;
        button.getText = [text] { return text; };
        button.isLit = std::move (lit);
        button.onClick = [this, action] { action(); refresh(); };
        button.setTooltip (tip);
        addAndMakeVisible (button);
    };
    setUpToggle (reverseButton, "REVERSE", "Run the path the other way round", [this] { return shownLayer.animator.reverse; },
                 [this] { changeAnimator ("Animator direction", [] (AnimatorSettings& s) { s.reverse = ! s.reverse; }); });
    setUpToggle (syncButton, "SYNC", "On: a trip round the path takes a number of bars of the time signature. Off: it runs at a rate in Hz.", [this] { return shownLayer.animator.sync; },
                 [this] { changeAnimator ("Animator sync", [] (AnimatorSettings& s) { s.sync = ! s.sync; }); });

    const char* const modeTexts[3] = { "FOLLOW", "RETRIGGER", "FREEZE" };
    const char* const modeTips[3] = { "Keeps going. Locked to the host's bar position while it plays (a loop or a jump gives the same movement); free-running while it is stopped.",
                                      "Starts the path again when the pattern changes or the transport starts.",
                                      "Holds the puck where it is until you choose FOLLOW or RETRIGGER." };

    for (int m = 0; m < 3; ++m)
    {
        const auto mode = static_cast<AnimatorMode> (m);
        setUpToggle (modeButtons[static_cast<size_t> (m)], modeTexts[m], modeTips[m], [this, mode] { return shownLayer.animator.mode == mode; },
                     [this, mode] { changeAnimator ("Animator mode", [mode] (AnimatorSettings& s) { s.mode = mode; }); });
    }

    speedCaption.setFont (UltraGateLookAndFeel::captionFont());
    speedCaption.setColour (juce::Label::textColourId, theme::textSecondary);
    speedCaption.setText ("SPEED", juce::dontSendNotification);
    addAndMakeVisible (speedCaption);

    speedLabel.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
    speedLabel.setColour (juce::Label::textColourId, theme::macro);
    speedLabel.setJustificationType (juce::Justification::centredRight);
    speedLabel.setTitle ("Animator speed");
    addAndMakeVisible (speedLabel);

    speedSlider.setTitle ("Animator speed");
    speedSlider.setTooltip ("How long a trip round the path takes: a number of bars when SYNC is on, otherwise a rate in Hz");
    speedSlider.setColour (juce::Slider::trackColourId, theme::macro);
    speedSlider.setColour (juce::Slider::thumbColourId, theme::textPrimary);
    speedSlider.setWantsKeyboardFocus (true);
    speedSlider.onDragStart = [this]
    {
        draggingSpeed = true;
        speedDragStart = actions.getLayer ? actions.getLayer().animator : shownLayer.animator;
    };
    speedSlider.onValueChange = [this] { speedChanged(); };
    speedSlider.onDragEnd = [this]
    {
        draggingSpeed = false;
        auto s = speedDragStart;

        if (s.sync)
            s.bars = juce::roundToInt (speedSlider.getValue());
        else
            s.hz = animator::quantisedHz (static_cast<float> (speedSlider.getValue()));

        if (actions.previewAnimator)
            actions.previewAnimator (speedDragStart);   // the one step starts from where the drag did

        if (s != speedDragStart && actions.setAnimator)
            actions.setAnimator (s, "Animator speed");

        refresh();
    };
    addAndMakeVisible (speedSlider);

    // --- the shape of the path --------------------------------------------------------------------------------------------------------------
    {
        const auto percent = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)) + " %"; };
        const auto signedPercent = [] (double v) { const int p = juce::roundToInt (v * 100.0); return juce::String (p > 0 ? "+" : "") + juce::String (p) + " %"; };
        const auto degrees = [] (double v) { return juce::String (v, 1) + juce::String (juce::CharPointer_UTF8 ("\xC2\xB0")); };

        const std::array<ShapeDial::Spec, kNumShapeDials> specs {{
            { "SIZE",    animator::kMinSize, 1.0, 0.01, 1.0, [] (const AnimatorSettings& s) { return static_cast<double> (s.size); },
                         [] (AnimatorSettings& s, double v) { s.size = static_cast<float> (v); }, percent, "Animator size" },
            { "STRETCH", -static_cast<double> (animator::kMaxStretch), animator::kMaxStretch, 0.01, 0.0, [] (const AnimatorSettings& s) { return static_cast<double> (s.stretch); },
                         [] (AnimatorSettings& s, double v) { s.stretch = static_cast<float> (v); }, signedPercent, "Animator stretch" },
            { "ROTATE",  -180.0, 180.0, 0.5, 0.0, [] (const AnimatorSettings& s) { return static_cast<double> (s.rotate); },
                         [] (AnimatorSettings& s, double v) { s.rotate = static_cast<float> (v); }, degrees, "Animator rotation" },
            { "MOVE X",  -1.0, 1.0, 0.01, 0.0, [] (const AnimatorSettings& s) { return static_cast<double> (s.moveX); },
                         [] (AnimatorSettings& s, double v) { s.moveX = static_cast<float> (v); }, signedPercent, "Animator move" },
            { "MOVE Y",  -1.0, 1.0, 0.01, 0.0, [] (const AnimatorSettings& s) { return static_cast<double> (s.moveY); },
                         [] (AnimatorSettings& s, double v) { s.moveY = static_cast<float> (v); }, signedPercent, "Animator move" },
            { "START",   0.0, 0.99, 0.01, 0.0, [] (const AnimatorSettings& s) { return static_cast<double> (s.start); },
                         [] (AnimatorSettings& s, double v) { s.start = static_cast<float> (v); }, percent, "Animator start" } }};

        for (const auto& spec : specs)
            addAndMakeVisible (shapeDials.add (new ShapeDial (*this, spec)));
    }

    editButton.accent = theme::macro;
    editButton.fontHeight = 9.5f;
    editButton.accessibleToggle = true;
    editButton.getText = [] { return juce::String ("EDIT SHAPE"); };
    editButton.isLit = [this] { return editing; };
    editButton.onClick = [this]
    {
        editing = ! editing;

        if (actions.setEditingShape)
            actions.setEditingShape (editing);

        refresh();
    };
    editButton.setTooltip ("Edit the shape of the path on the pad: drag the path to move it, the square handle to size and stretch it (Shift keeps its proportions), the round handle to turn it (Shift: in steps of 15 degrees), "
                           "the wheel to size it, double-click to put it back. While this is on the pad does not move the puck.");
    addAndMakeVisible (editButton);

    lockButton.accent = theme::macro;
    lockButton.fontHeight = 9.5f;
    lockButton.accessibleToggle = true;
    lockButton.getText = [] { return juce::String ("LOCK SHAPE"); };
    lockButton.isLit = [this] { return shownLayer.animator.locked; };
    lockButton.onClick = [this] { changeAnimator ("Animator shape lock", [] (AnimatorSettings& s) { s.locked = ! s.locked; }); };
    lockButton.setTooltip ("Locks the shape so that it cannot be changed by accident: the handles on the pad, the dials, FLIP and RESET do nothing until it is unlocked. Saved with the preset.");
    addAndMakeVisible (lockButton);

    setUpToggle (flipButton, "FLIP", "Mirror the path left to right (locked with the shape)", [this] { return shownLayer.animator.flip; },
                 [this] { if (! shownLayer.animator.locked) changeAnimator ("Animator flip", [] (AnimatorSettings& s) { s.flip = ! s.flip; }); });
    setUpToggle (resetShapeButton, "RESET", "Put the shape back to how the path is drawn: size, stretch, rotation, place, start and flip (locked with the shape)", [] { return false; },
                 [this] { if (! shownLayer.animator.locked) changeAnimator ("Animator shape reset", [] (AnimatorSettings& s) { s = animator::plainShape (s, true); }); });
    flipButton.isButtonEnabled = [this] { return ! shownLayer.animator.locked; };
    resetShapeButton.isButtonEnabled = [this] { return ! shownLayer.animator.locked; };

    setFocusContainerType (FocusContainerType::focusContainer);
    refresh();
    startTimerHz (timerHz);
}

MorphPage::~MorphPage()
{
    stopTimer();
}

void MorphPage::resized()
{
    pad.setBounds (0, kCornerRow, kPadSide, kPadSide);

    // the corner buttons: above the pad (corners 1 and 2) and below it (3 and 4), the numbers beside them are painted
    const int padLeft = 10, padRight = kPadSide - 10;
    for (auto* button : cornerButtons)
    {
        const int corner = button->getCorner();
        const bool left = corner % 2 == 0, top = corner < 2;
        const int y = top ? 1 : kCornerRow + kPadSide + 1;
        const int diceSlot = button->getKind() == CornerButton::Kind::dice ? 0 : 1;
        const int x = left ? padLeft + 16 + diceSlot * 26 : padRight - 16 - 22 - diceSlot * 26;
        button->setBounds (x, y, 22, 22);
    }

    for (int m = 0; m < kNumMacros; ++m)
        columns[m]->setBounds (m * getWidth() / kNumMacros, kMacroRowY, getWidth() / kNumMacros - 2, kMacroColumnHeight);

    auto right = juce::Rectangle<int> (kRightX, kCornerRow, getWidth() - kRightX, kMacroRowY - kCornerRow - 4);
    powerButton.setBounds (right.removeFromTop (26));
    right.removeFromTop (6);
    readout.setBounds (right.removeFromTop (16));
    right.removeFromTop (2);

    for (auto& label : weightLabels)
    {
        label.setBounds (right.removeFromTop (16));
        right.removeFromTop (1);
    }

    right.removeFromTop (5);
    {
        auto row = right.removeFromTop (22);
        const int third = (row.getWidth() - 8) / 3;
        allOnButton.setBounds (row.removeFromLeft (third));
        row.removeFromLeft (4);
        allOffButton.setBounds (row.removeFromLeft (third));
        row.removeFromLeft (4);
        clearButton.setBounds (row);
    }
    right.removeFromTop (8);

    animatorButton.setBounds (right.removeFromTop (26));
    right.removeFromTop (4);

    for (int row = 0; row < 2; ++row)
    {
        auto r = right.removeFromTop (26);
        const int w = (r.getWidth() - 5 * 3) / 6;

        for (int i = 0; i < 6; ++i)
            pathButtons[row * 6 + i]->setBounds (r.getX() + i * (w + 3), r.getY(), w, r.getHeight());

        right.removeFromTop (3);
    }

    right.removeFromTop (3);
    {
        auto row = right.removeFromTop (22);
        reverseButton.setBounds (row.removeFromLeft (row.getWidth() / 2 - 2));
        row.removeFromLeft (4);
        syncButton.setBounds (row);
    }
    right.removeFromTop (4);
    {
        auto row = right.removeFromTop (20);
        speedCaption.setBounds (row.removeFromLeft (44));
        speedLabel.setBounds (row.removeFromRight (58));
        speedSlider.setBounds (row.reduced (2, 0));
    }
    right.removeFromTop (4);
    {
        auto row = right.removeFromTop (22);
        const int third = (row.getWidth() - 8) / 3;

        for (int m = 0; m < 3; ++m)
        {
            modeButtons[static_cast<size_t> (m)].setBounds (row.removeFromLeft (third));
            row.removeFromLeft (4);
        }
    }

    // the shape's strip under the macros: EDIT and LOCK, the six dials, FLIP and RESET
    {
        auto strip = juce::Rectangle<int> (0, kShapeRowY, getWidth(), juce::jmax (0, getHeight() - kShapeRowY));
        const int rowHeight = juce::jmax (14, (strip.getHeight() - 3) / 2);

        auto left = strip.removeFromLeft (74);
        editButton.setBounds (left.removeFromTop (rowHeight));
        left.removeFromTop (3);
        lockButton.setBounds (left.removeFromTop (rowHeight));
        strip.removeFromLeft (6);

        for (auto* dial : shapeDials)
            dial->setBounds (strip.removeFromLeft (66));

        strip.removeFromLeft (8);
        auto end = strip.removeFromLeft (62);
        flipButton.setBounds (end.removeFromTop (rowHeight));
        end.removeFromTop (3);
        resetShapeButton.setBounds (end.removeFromTop (rowHeight));
    }
}

void MorphPage::paint (juce::Graphics& g)
{
    // the numbers of the corners, beside their buttons
    g.setColour (theme::macro);
    g.setFont (UltraGateLookAndFeel::uiFont (12.0f, true));

    for (int corner = 0; corner < kNumCorners; ++corner)
    {
        const bool left = corner % 2 == 0, top = corner < 2;
        const int y = top ? 1 : kCornerRow + kPadSide + 1;
        const int x = left ? 10 : kPadSide - 10 - 14;
        g.drawText (juce::String (corner + 1), x, y, 14, 22, left ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
    }

    // how much each corner counts at the puck
    for (int corner = 0; corner < kNumCorners; ++corner)
    {
        const auto b = weightLabels[static_cast<size_t> (corner)].getBounds();
        const float w = shownWeights[static_cast<size_t> (corner)];
        const auto track = juce::Rectangle<float> (static_cast<float> (b.getX() + 66), static_cast<float> (b.getCentreY()) - 3.0f, static_cast<float> (b.getWidth() - 66), 6.0f);
        g.setColour (theme::cellOff);
        g.fillRoundedRectangle (track, 3.0f);
        g.setColour (theme::macro.withAlpha (shownLayer.morph.enabled ? 0.9f : 0.4f));
        g.fillRoundedRectangle (track.withWidth (juce::jmax (0.0f, track.getWidth() * w)), 3.0f);
    }
}

void MorphPage::shapeGesture (bool begin, const juce::String& undoName)
{
    if (begin)
    {
        shapeDragging = true;
        shapeUndoName = undoName;
        shapeDragStart = actions.getLayer ? actions.getLayer().animator : shownLayer.animator;
        shapeDragNow = shapeDragStart;
        return;
    }

    if (! shapeDragging)
        return;

    shapeDragging = false;

    if (shapeDragNow != shapeDragStart)
    {
        if (actions.previewAnimator)
            actions.previewAnimator (shapeDragStart);   // the one step starts from where the drag did

        if (actions.setAnimator)
            actions.setAnimator (shapeDragNow, shapeUndoName);
    }

    refresh();
}

void MorphPage::shapePreview (const AnimatorSettings& settings)
{
    shapeDragNow = animator::sanitised (settings);

    if (actions.previewAnimator)
        actions.previewAnimator (shapeDragNow);

    refresh();
}

void MorphPage::shapeDrag (int what, juce::Point<float> padPoint, bool shift)
{
    if (! shapeDragging)
        return;

    switch (what)
    {
        case MorphPad::dragMove:   shapePreview (animator::movedTo (shapeDragStart, padPoint.x, padPoint.y)); break;
        case MorphPad::dragRotate: shapePreview (animator::rotatedTo (shapeDragStart, padPoint.x, padPoint.y, shift ? 15.0f : 0.0f)); break;
        case MorphPad::dragScale:  shapePreview (animator::scaledTo (shapeDragStart, padPoint.x, padPoint.y, shift)); break;
        default: break;
    }
}

juce::Slider& MorphPage::getShapeDial (int index)       { return shapeDials[index]->getDial(); }
juce::String MorphPage::getShapeDialLabel (int index) const { return shapeDials[index]->getLabelText(); }

std::pair<float, float> MorphPage::puckNow() const
{
    if (actions.getLivePuck)
        return actions.getLivePuck();

    return { actions.getPuckX ? actions.getPuckX() : 0.0f, actions.getPuckY ? actions.getPuckY() : 0.0f };
}

void MorphPage::changeAnimator (const juce::String& name, const std::function<void (AnimatorSettings&)>& edit)
{
    auto settings = actions.getLayer ? actions.getLayer().animator : shownLayer.animator;
    const auto before = settings;
    edit (settings);

    if (settings != before && actions.setAnimator)
        actions.setAnimator (settings, name);

    refresh();
}

void MorphPage::speedChanged()
{
    if (updatingSpeed)
        return;

    auto settings = actions.getLayer ? actions.getLayer().animator : shownLayer.animator;
    const auto before = settings;

    if (settings.sync)
        settings.bars = juce::roundToInt (speedSlider.getValue());
    else
        settings.hz = animator::quantisedHz (static_cast<float> (speedSlider.getValue()));

    if (draggingSpeed)
    {
        if (actions.previewAnimator)
            actions.previewAnimator (settings);   // heard at once; the drag becomes one undo step when it ends
    }
    else if (settings != before && actions.setAnimator)
    {
        actions.setAnimator (settings, "Animator speed");   // a key or the wheel
    }

    refresh();
}

void MorphPage::refresh()
{
    const auto layer = actions.getLayer ? actions.getLayer() : MacroLayer();
    const auto puck = puckNow();
    const float x = puck.first, y = puck.second;
    animating = actions.isAnimatorOn && actions.isAnimatorOn();
    const bool changed = layer != shownLayer || x != shownX || y != shownY || animating;

    shownLayer = layer;
    shownX = x;
    shownY = y;
    shownWeights = morph::weights (x, y);

    for (int m = 0; m < kNumMacros; ++m)
        columns[m]->update (layer, actions.isMorphed && actions.isMorphed (m), actions.getMacroValue ? actions.getMacroValue (m) : 0.0f);

    powerButton.refresh();
    allOnButton.refresh();
    allOffButton.refresh();
    clearButton.refresh();

    animatorButton.refresh();
    reverseButton.refresh();
    syncButton.refresh();

    for (auto& button : modeButtons)
        button.refresh();

    for (auto* button : pathButtons)
        button->setSelected (button->getPath() == layer.animator.path);

    // the speed slider is a trip length (steps) when synced and a rate (Hz) when it is not; while it is being dragged it is the one that leads
    if (! draggingSpeed)
    {
        const auto& a = layer.animator;
        updatingSpeed = true;

        if (a.sync != speedIsSynced || speedSlider.getMaximum() <= speedSlider.getMinimum() || speedSlider.getInterval() == 0.0)
        {
            speedIsSynced = a.sync;

            if (a.sync)
            {
                speedSlider.setSkewFactor (1.0);
                speedSlider.setRange (0.0, static_cast<double> (kNumTripLengths - 1), 1.0);
            }
            else
            {
                speedSlider.setRange (static_cast<double> (animator::kMinHz), static_cast<double> (animator::kMaxHz), 0.01);
                speedSlider.setSkewFactorFromMidPoint (0.3);
            }
        }

        speedSlider.setValue (a.sync ? static_cast<double> (a.bars) : static_cast<double> (a.hz), juce::dontSendNotification);
        updatingSpeed = false;
        speedLabel.setText (animator::speedText (a), juce::dontSendNotification);
    }
    else
    {
        auto a = layer.animator;
        speedLabel.setText (a.sync ? animator::tripText (juce::roundToInt (speedSlider.getValue()))
                                   : animator::hzText (animator::quantisedHz (static_cast<float> (speedSlider.getValue()))), juce::dontSendNotification);
    }

    // the shape: what the pad draws, and the dials, buttons and lock that go with it
    {
        const auto& a = layer.animator;

        if (! shapeMade || a != shapeFor)
        {
            shownShape = animator::makeShape (a);
            shapeFor = a;
            shapeMade = true;
        }

        if (actions.isEditingShape)
            editing = actions.isEditingShape();

        for (auto* dial : shapeDials)
            dial->update (a);

        editButton.refresh();
        lockButton.refresh();
        flipButton.refresh();
        resetShapeButton.refresh();
    }

    pad.setMouseCursor (animating ? juce::MouseCursor::NormalCursor : juce::MouseCursor::CrosshairCursor);

    // a smoother rate while something moves
    if (const int wantedHz = animating ? 30 : 15; wantedHz != timerHz)
    {
        timerHz = wantedHz;
        startTimerHz (timerHz);
    }

    readout.setText ((animating ? "Animator   X " : "Puck   X ") + juce::String (juce::roundToInt (x * 100.0f)) + " %    Y " + juce::String (juce::roundToInt (y * 100.0f)) + " %", juce::dontSendNotification);

    for (int c = 0; c < kNumCorners; ++c)
        weightLabels[static_cast<size_t> (c)].setText (juce::String (c + 1) + "     " + juce::String (juce::roundToInt (shownWeights[static_cast<size_t> (c)] * 100.0f)) + " %", juce::dontSendNotification);

    if (changed)
    {
        pad.repaint();
        repaint();
    }
}

void MorphPage::timerCallback()
{
    refresh();
}

CornerButton& MorphPage::getCornerButton (int corner, CornerButton::Kind kind)
{
    for (auto* button : cornerButtons)
        if (button->getCorner() == corner && button->getKind() == kind)
            return *button;

    jassertfalse;
    return *cornerButtons.getFirst();
}

StateButton& MorphPage::getMacroSwitch (int macro)   { return columns[macro]->getSwitch(); }
juce::Slider& MorphPage::getDial (int macro)         { return columns[macro]->getDial(); }
bool MorphPage::isDialShowingMorph (int macro) const { return columns[macro]->showsMorph(); }
juce::String MorphPage::getWeightText (int corner) const { return weightLabels[static_cast<size_t> (corner)].getText(); }
} // namespace ug

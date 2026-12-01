// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "ModuleTree.h"

#include "UltraGateLookAndFeel.h"

namespace ug
{
// ---------------------------------------------------------------------------
// LockButton
// ---------------------------------------------------------------------------
LockButton::LockButton() : juce::Button ({})
{
    setClickingTogglesState (false);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LockButton::setState (State newState)
{
    if (state == newState)
        return;

    state = newState;
    repaint();
}

void LockButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto bounds = getLocalBounds().toFloat().reduced (1.0f);
    const float size = std::min (bounds.getWidth(), bounds.getHeight());
    const auto box = juce::Rectangle<float> (size, size).withCentre (bounds.getCentre());

    const bool closed = state != State::unlocked;
    auto colour = state == State::unlocked ? ug::theme::textDim : ug::theme::accentSoft;
    if (over || down)
        colour = colour.brighter (0.3f);
    if (! isEnabled())
        colour = colour.withAlpha (0.35f);

    const auto body = juce::Rectangle<float> (box.getX() + box.getWidth() * 0.16f, box.getY() + box.getHeight() * 0.45f, box.getWidth() * 0.68f, box.getHeight() * 0.50f);

    // the shackle: closed it stands on the body; open it is lifted and swung to one side
    juce::Path shackle;
    const float r = box.getWidth() * 0.22f, cx = box.getCentreX() + (closed ? 0.0f : box.getWidth() * 0.16f);
    const float top = box.getY() + box.getHeight() * 0.08f, legBottom = body.getY() + (closed ? 1.0f : -box.getHeight() * 0.04f);
    shackle.startNewSubPath (cx - r, legBottom);
    shackle.lineTo (cx - r, top + r);
    shackle.addArc (cx - r, top, 2.0f * r, 2.0f * r, juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, false);
    shackle.lineTo (cx + r, closed ? legBottom : top + r + box.getHeight() * 0.10f);

    g.setColour (colour);
    g.strokePath (shackle, juce::PathStrokeType (1.6f));

    if (state == State::mixed)
    {
        g.drawRoundedRectangle (body, 1.5f, 1.4f);
        g.fillRoundedRectangle (body.withTrimmedRight (body.getWidth() * 0.5f), 1.5f);
    }
    else if (closed)
    {
        g.fillRoundedRectangle (body, 1.5f);
    }
    else
    {
        g.drawRoundedRectangle (body, 1.5f, 1.4f);
    }
}

// ---------------------------------------------------------------------------
// GroupButton
// ---------------------------------------------------------------------------
GroupButton::GroupButton (Glyph g, juce::Colour c) : juce::Button ({}), glyph (g), accent (c)
{
    setClickingTogglesState (false);
    setWantsKeyboardFocus (true);
}

void GroupButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);

    g.setColour (down ? accent.withAlpha (0.35f) : (over ? ug::theme::cellOff.brighter (0.15f) : ug::theme::cellOff));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (over || down || hasKeyboardFocus (false) ? accent : ug::theme::cellOffBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, over || down ? 1.6f : 1.0f);

    const auto box = r.reduced (r.getWidth() * 0.24f);
    const auto at = [&box] (float x, float y) { return juce::Point<float> (box.getX() + box.getWidth() * x, box.getY() + box.getHeight() * y); };
    g.setColour (isEnabled() ? ug::theme::textPrimary : ug::theme::textDim);

    switch (glyph)
    {
        case Glyph::gate:   // a gated pulse
        {
            juce::Path p;
            p.startNewSubPath (at (0.0f, 0.8f));
            p.lineTo (at (0.22f, 0.8f)); p.lineTo (at (0.22f, 0.2f)); p.lineTo (at (0.5f, 0.2f));
            p.lineTo (at (0.5f, 0.8f));  p.lineTo (at (0.72f, 0.8f)); p.lineTo (at (0.72f, 0.2f));
            p.lineTo (at (1.0f, 0.2f));
            g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::mitered));
            break;
        }

        case Glyph::pattern:   // two rows of steps
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < 4; ++i)
                {
                    const auto p = at (static_cast<float> (i) * 0.28f, row == 0 ? 0.08f : 0.56f);
                    g.fillRoundedRectangle (p.x, p.y, box.getWidth() * 0.2f, box.getHeight() * 0.34f, 1.2f);
                }
            break;

        case Glyph::channel:   // a knob
        {
            const auto c = box.getCentre();
            g.drawEllipse (box.reduced (1.0f), 2.0f);
            g.drawLine (c.x, c.y, c.x + box.getWidth() * 0.22f, c.y - box.getHeight() * 0.3f, 2.0f);
            break;
        }
    }
}

// ---------------------------------------------------------------------------
// SlotButton
// ---------------------------------------------------------------------------
SlotButton::SlotButton (const juce::String& n, juce::Colour c) : juce::Button ({}), number (n), accent (c)
{
    setClickingTogglesState (false);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void SlotButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    const auto c = isEnabled() ? accent : accent.withAlpha (0.4f);

    if (down)
    {
        g.setColour (c.withAlpha (0.55f));
        g.fillEllipse (r);
    }
    else if (over)
    {
        g.setColour (c.withAlpha (0.2f));
        g.fillEllipse (r);
    }

    g.setColour (c);
    g.drawEllipse (r, hasKeyboardFocus (false) ? 2.2f : 1.4f);
    g.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
    g.drawText (number, getLocalBounds(), juce::Justification::centred, false);
}

// ---------------------------------------------------------------------------
// ModuleSlot
// ---------------------------------------------------------------------------
ModuleSlot::ModuleSlot (const juce::String& number, juce::Colour c, int namesWidth) : accent (c), nameWidth (namesWidth), trigger (number, c)
{
    addAndMakeVisible (trigger);
    addAndMakeVisible (lock);
}

void ModuleSlot::setSummary (const ModuleSummary& s)
{
    if (s.name == summary.name && s.state == summary.state && s.active == summary.active)
        return;

    summary = s;
    repaint();
}

void ModuleSlot::setLocked (bool shouldBeLocked)
{
    lock.setState (shouldBeLocked ? LockButton::State::locked : LockButton::State::unlocked);
    repaint();
}

void ModuleSlot::setLockEnabled (bool enabled)
{
    lock.setEnabled (enabled);
    lock.repaint();
}

void ModuleSlot::setNames (const juce::String& triggerTitle, const juce::String& lockTitle, const juce::String& triggerTip, const juce::String& lockTip)
{
    trigger.setTitle (triggerTitle);
    trigger.setDescription (triggerTip);
    trigger.setTooltip (triggerTip);
    lock.setTitle (lockTitle);
    lock.setDescription (lockTip);
    lock.setTooltip (lockTip);
}

void ModuleSlot::resized()
{
    auto r = getLocalBounds();
    trigger.setBounds (r.removeFromLeft (kCircle).withSizeKeepingCentre (kCircle, kCircle));
    lock.setBounds (r.removeFromRight (kLockSize + 2).withSizeKeepingCentre (kLockSize, kLockSize));
}

void ModuleSlot::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    r.removeFromLeft (kCircle + 6);
    r.removeFromRight (kLockSize + 4);

    const bool locked = isLocked();
    const bool dim = ! summary.active;

    if (nameWidth > 0)
    {
        g.setFont (UltraGateLookAndFeel::captionFont());
        g.setColour (locked ? ug::theme::textDim : ug::theme::textSecondary);
        g.drawText (summary.name, r.removeFromLeft (nameWidth), juce::Justification::centredLeft, true);
    }

    g.setFont (UltraGateLookAndFeel::uiFont (10.0f, false));
    g.setColour (dim || locked ? ug::theme::textDim : accent);
    g.drawText (summary.state, r, juce::Justification::centredLeft, true);
}

// ---------------------------------------------------------------------------
// ModuleGroup
// ---------------------------------------------------------------------------
ModuleGroup::ModuleGroup (const juce::String& t, GroupButton::Glyph glyph, juce::Colour c, const std::vector<juce::String>& slotNumbers, int nameWidth)
    : title (t), accent (c), icon (glyph, c)
{
    addAndMakeVisible (icon);
    addAndMakeVisible (lock);

    for (const auto& number : slotNumbers)
        addAndMakeVisible (*slots.add (new ModuleSlot (number, c, nameWidth)));
}

void ModuleGroup::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (kTitleHeight);
    auto tree = area.removeFromRight (area.getWidth() - kTrunkWidth);
    const int treeHeight = slots.size() * ModuleSlot::kHeight;

    for (auto* slot : slots)
        slot->setBounds (tree.removeFromTop (ModuleSlot::kHeight));

    // the lock above the icon, both centred on the tree
    const int centreY = kTitleHeight + treeHeight / 2;
    icon.setBounds (juce::Rectangle<int> (kIconSize, kIconSize).withPosition (2, centreY - kIconSize / 2 + 8));
    lock.setBounds (juce::Rectangle<int> (16, 16).withCentre ({ 2 + kIconSize / 2, icon.getY() - 9 }));
}

void ModuleGroup::paint (juce::Graphics& g)
{
    g.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
    g.setColour (accent);
    g.drawText (title, 0, 0, getWidth(), kTitleHeight, juce::Justification::centredLeft, false);

    // the tree: from the icon to a trunk, and from the trunk to every circle
    if (slots.isEmpty())
        return;

    g.setColour (ug::theme::cellOffBorder.brighter (0.2f));
    const float trunkX = static_cast<float> (kTrunkWidth - 9);
    const float iconY = static_cast<float> (icon.getBounds().getCentreY());
    const float firstY = static_cast<float> (slots[0]->getBounds().getCentreY()), lastY = static_cast<float> (slots.getLast()->getBounds().getCentreY());

    g.drawLine (static_cast<float> (icon.getRight()), iconY, trunkX, iconY, 1.0f);
    g.drawLine (trunkX, std::min (firstY, iconY), trunkX, std::max (lastY, iconY), 1.0f);

    for (auto* slot : slots)
        g.drawLine (trunkX, static_cast<float> (slot->getBounds().getCentreY()), static_cast<float> (slot->getX()), static_cast<float> (slot->getBounds().getCentreY()), 1.0f);
}
} // namespace ug

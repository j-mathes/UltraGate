// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TestSupport.h"

namespace ugtest
{
namespace
{
// ---- the MORPH panel, in a real editor (0.42.0) -----------------------------------------------------------------------------------------
void testMorphPanel (const TestEnv&)
{
    const std::function<ug::MacroStrip* (juce::Component&)> findStrip = [&findStrip] (juce::Component& root) -> ug::MacroStrip*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* strip = dynamic_cast<ug::MacroStrip*> (child))
                return strip;
            if (auto* found = findStrip (*child))
                return found;
        }
        return nullptr;
    };
    const std::function<ug::MorphPage* (juce::Component&)> findPage = [&findPage] (juce::Component& root) -> ug::MorphPage*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* page = dynamic_cast<ug::MorphPage*> (child))
                return page;
            if (auto* found = findPage (*child))
                return found;
        }
        return nullptr;
    };

    UltraGateAudioProcessor host;
    host.prepareToPlay (kSampleRate, kBlock);
    const std::array<float, ug::kNumMacros> zero {};
    const auto undoCount = [&host] { return host.undoHistory.getUndoNames (1000).size(); };
    auto editor = openEditor (host);

    auto* strip = findStrip (*editor);
    CHECK (strip != nullptr && findPage (*editor) == nullptr);

    if (strip != nullptr)
    {
        // the MORPH button is at the end of the strip, clear of the eight dials, and it opens and closes the panel
        auto& button = strip->getMorphButton();
        CHECK (button.isVisible() && strip->getLocalBounds().contains (button.getBounds()) && ! button.isLitNow());
        CHECK (strip->getLocalArea (&strip->getDial (7), strip->getDial (7).getLocalBounds()).getRight() < button.getX());
        button.trigger();
        eventually ([&] { CHECK (findPage (*editor) != nullptr && button.isLitNow()); });
        auto* page = findPage (*editor);
        CHECK (page != nullptr && button.isLitNow());

        if (page != nullptr)
        {
            // everything that shows is inside the page, and nothing that can be clicked overlaps something else
            {
                std::vector<juce::Rectangle<int>> parts;
                bool inside = true;
                for (auto* child : page->getChildren())
                    if (child->isVisible())
                    {
                        inside = inside && page->getLocalBounds().contains (child->getBounds());
                        if (child != &page->getPad() && dynamic_cast<juce::Label*> (child) == nullptr)
                            parts.push_back (child->getBounds());
                    }
                bool apart = true;
                for (size_t i = 0; i < parts.size(); ++i)
                    for (size_t j = i + 1; j < parts.size(); ++j)
                        apart = apart && ! parts[i].intersects (parts[j]);
                CHECK (inside && apart && page->getPad().getBounds().getBottom() <= page->getCornerButton (2, ug::CornerButton::Kind::dice).getY());
            }

            // before anything is done: the puck is at the first corner and counts there alone, the morph is off, the dials are the macros'
            CHECK (page->getReadout() == "Puck   X 0 %    Y 0 %" && page->getWeightText (0) == "1     100 %" && page->getWeightText (3) == "4     0 %");
            CHECK (page->getPowerButton().getText() == "MORPH OFF" && ! page->getPowerButton().isLitNow() && ! page->isDialShowingMorph (0) && ! strip->isDialShowingMorph (0));
            CHECK (page->getMacroSwitch (0).isLitNow() && page->getMacroSwitch (7).isLitNow());   // every switch is on: the morph only waits to be switched on

            // the corner buttons: a dice and a store icon for every corner, and what they do
            CHECK (page->getCornerButton (1, ug::CornerButton::Kind::dice).getTitle() == "Random snapshot 2" && page->getCornerButton (3, ug::CornerButton::Kind::store).getTitle() == "Store snapshot 4");
            const auto steps = undoCount();
            page->getCornerButton (1, ug::CornerButton::Kind::dice).trigger();
            eventually ([&] { CHECK (host.getMacroLayer().morph.enabled && page->getPowerButton().isLitNow() && page->isDialShowingMorph (3) && strip->isDialShowingMorph (3)); });
            const auto morph1 = host.getMacroLayer().morph;
            CHECK (morph1.enabled && morph1.snapshot[1] != zero && morph1.snapshot[0] == zero
                   && undoCount() == steps + 1 && page->getPowerButton().isLitNow() && page->getPowerButton().getText() == "MORPH ON");
            CHECK (host.isMacroMorphed (3) && page->isDialShowingMorph (3) && strip->isDialShowingMorph (3));

            // the dial of a macro that the puck drives shows the value (it is not the macro's parameter) and is switched off; a macro that is switched off keeps its dial
            {
                setParam (host, ug::idx::puckX, 1.0f);
                eventually ([&]
                {
                    CHECK (std::abs (page->getDial (3).getValue() - morph1.snapshot[1][3]) < 1.0e-4 && std::abs (strip->getDial (3).getValue() - morph1.snapshot[1][3]) < 1.0e-4);
                    CHECK (! page->getDial (3).isEnabled() && ! strip->getDial (3).isEnabled() && getParam (host, ug::idx::macro (4)) == 0.0f);
                });

                page->getMacroSwitch (3).trigger();
                eventually ([&]
                {
                    CHECK (! host.isMacroMorphed (3));
                    CHECK (! page->getMacroSwitch (3).isLitNow());
                    CHECK (page->getDial (3).isEnabled());
                    CHECK (strip->getDial (3).isEnabled());
                    CHECK (page->getDial (3).getValue() == 0.0);
                    CHECK (host.getMacroLayer().morph.mask == 255u - 8u);
                });
                page->getMacroSwitch (3).trigger();
                eventually ([&]
                {
                    CHECK (host.isMacroMorphed (3) && page->getMacroSwitch (3).isLitNow());
                });
                setParam (host, ug::idx::puckX, 0.0f);
            }

            // the pad: a click puts the puck there (the first drag also switches the morph on when it is off), a drag moves it, and the whole drag is one undo step
            {
                CHECK (host.setMorphEnabled (false));
                pump (100);
                auto& pad = page->getPad();
                const auto area = pad.padArea();
                const auto at = [&area] (float x, float y) { return juce::Point<float> (area.getX() + x * area.getWidth(), area.getY() + y * area.getHeight()); };
                const auto event = [&pad] (juce::Point<float> p, int clicks = 1)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pad, &pad,
                                             juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), clicks, false);
                };

                const auto stepsBefore = undoCount();
                pad.mouseDown (event (at (0.25f, 0.5f)));
                CHECK (host.getMacroLayer().morph.enabled && std::abs (getParam (host, ug::idx::puckX) - 0.25f) < 1.0e-4f && std::abs (getParam (host, ug::idx::puckY) - 0.5f) < 1.0e-4f);
                pad.mouseDrag (event (at (0.5f, 0.75f)));
                pad.mouseDrag (event (at (0.8f, 0.2f)));
                pad.mouseUp (event (at (0.8f, 0.2f)));
                eventually ([&]
                {
                    CHECK (std::abs (getParam (host, ug::idx::puckX) - 0.8f) < 1.0e-4f && std::abs (getParam (host, ug::idx::puckY) - 0.2f) < 1.0e-4f);
                    CHECK (undoCount() == stepsBefore + 2 && host.undoHistory.getUndoNames()[0] == "Move the morph puck" && host.undoHistory.getUndoNames()[1] == "Morph on");
                    CHECK (page->getReadout() == "Puck   X 80 %    Y 20 %" && page->getWeightText (1) == "2     64 %");   // (1 - 0.2) * 0.8 = 0.64
                });
                CHECK (host.undoHistory.undo() && getParam (host, ug::idx::puckX) == 0.0f && getParam (host, ug::idx::puckY) == 0.0f && host.getMacroLayer().morph.enabled);
                CHECK (host.undoHistory.redo() && std::abs (getParam (host, ug::idx::puckX) - 0.8f) < 1.0e-4f);

                // a point outside the pad is limited to its edge
                pad.mouseDown (event (at (-0.5f, 1.7f)));
                pad.mouseUp (event (at (-0.5f, 1.7f)));
                CHECK (getParam (host, ug::idx::puckX) == 0.0f && getParam (host, ug::idx::puckY) == 1.0f);

                // the keys: the arrows move it a little (Shift: less), 1 to 4 put it on a corner, each one step
                const auto stepsKeys = undoCount();
                CHECK (pad.keyPressed (juce::KeyPress (juce::KeyPress::rightKey)) && std::abs (getParam (host, ug::idx::puckX) - 0.02f) < 1.0e-4f);
                CHECK (pad.keyPressed (juce::KeyPress (juce::KeyPress::upKey, juce::ModifierKeys::shiftModifier, 0)) && std::abs (getParam (host, ug::idx::puckY) - 0.995f) < 1.0e-4f);
                CHECK (pad.keyPressed (juce::KeyPress ('2', juce::ModifierKeys(), '2')) && getParam (host, ug::idx::puckX) == 1.0f && getParam (host, ug::idx::puckY) == 0.0f);
                CHECK (pad.keyPressed (juce::KeyPress ('3', juce::ModifierKeys(), '3')) && getParam (host, ug::idx::puckX) == 0.0f && getParam (host, ug::idx::puckY) == 1.0f);
                CHECK (! pad.keyPressed (juce::KeyPress ('x', juce::ModifierKeys(), 'x')));
                CHECK (undoCount() >= stepsKeys + 4);
                CHECK (pad.keyPressed (juce::KeyPress ('1', juce::ModifierKeys(), '1')) && getParam (host, ug::idx::puckX) == 0.0f && getParam (host, ug::idx::puckY) == 0.0f);
            }

            // store: the macros as they are now go into the corner (a macro the morph drives: the blend); the dials: the others
            {
                setParam (host, ug::idx::macro (1), 0.6f);   // macro 1 is driven by the puck: its dial does not count
                CHECK (host.setMorphSwitch (0, false));
                pump (100);
                page->getCornerButton (2, ug::CornerButton::Kind::store).trigger();
                pump (100);
                const auto morph2 = host.getMacroLayer().morph;
                CHECK (morph2.snapshot[2][0] == 0.6f && std::abs (morph2.snapshot[2][3] - host.getMacroValue (3)) < 1.0e-4f);
                CHECK (host.getMacroLayer().morph.enabled);
                setParam (host, ug::idx::macro (1), 0.0f);
                CHECK (host.setMorphSwitch (0, true));
            }

            // the buttons of the right-hand column
            {
                page->getAllOffButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().morph.mask == 0u && ! page->getMacroSwitch (0).isLitNow() && ! host.isMacroMorphed (5));
                });
                page->getAllOnButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().morph.mask == 255u && page->getMacroSwitch (5).isLitNow() && host.isMacroMorphed (5));
                });
                page->getPowerButton().trigger();
                eventually ([&]
                {
                    CHECK (! host.getMacroLayer().morph.enabled && page->getPowerButton().getText() == "MORPH OFF" && ! host.isMacroMorphed (5));
                });
                page->getPowerButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().morph.enabled);
                });
                page->getClearButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().morph.snapshot == ug::MorphSettings().snapshot && host.getMacroLayer().morph.enabled);
                });
            }

            // the animator: twelve paths, reverse, sync, the mode and the speed, each one undo step
            {
                auto& animatorButton = page->getAnimatorButton();
                CHECK (animatorButton.getText() == "ANIMATOR OFF" && ! animatorButton.isLitNow() && page->getPathButton (1).isSelected() && ! page->getPathButton (0).isSelected());
                CHECK (page->getSyncButton().isLitNow() && ! page->getReverseButton().isLitNow() && page->getModeButton (ug::AnimatorMode::follow).isLitNow()
                       && ! page->getModeButton (ug::AnimatorMode::retrigger).isLitNow() && page->getSpeedText() == "4 bars");

                const auto stepsA = undoCount();
                page->getPathButton (9).trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.path == 9 && page->getPathButton (9).isSelected() && ! page->getPathButton (1).isSelected());
                    CHECK (undoCount() == stepsA + 1 && host.undoHistory.getUndoNames()[0] == "Animator path");
                });

                page->getReverseButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.reverse && page->getReverseButton().isLitNow());
                });
                page->getModeButton (ug::AnimatorMode::retrigger).trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.mode == ug::AnimatorMode::retrigger && page->getModeButton (ug::AnimatorMode::retrigger).isLitNow() && ! page->getModeButton (ug::AnimatorMode::follow).isLitNow());
                });
                page->getModeButton (ug::AnimatorMode::freeze).trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.mode == ug::AnimatorMode::freeze && page->getModeButton (ug::AnimatorMode::freeze).isLitNow() && ! page->getModeButton (ug::AnimatorMode::retrigger).isLitNow());
                });
                page->getModeButton (ug::AnimatorMode::follow).trigger();
                page->getReverseButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.mode == ug::AnimatorMode::follow && ! host.getMacroLayer().animator.reverse);
                });

                // the speed: a trip length while synced; a drag is heard as it goes and is one step when it ends; a key or the wheel is a step each
                auto& speed = page->getSpeedSlider();
                CHECK (speed.getMinimum() == 0.0 && speed.getMaximum() == 7.0 && speed.getValue() == 4.0);
                speed.setValue (2.0, juce::sendNotificationSync);
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.bars == 2 && page->getSpeedText() == "1 bar");
                });

                const auto stepsSpeed = undoCount();
                speed.onDragStart();
                speed.setValue (5.0, juce::sendNotificationSync);
                speed.setValue (6.0, juce::sendNotificationSync);
                CHECK (host.getMacroLayer().animator.bars == 6 && undoCount() == stepsSpeed && page->getSpeedText() == "16 bars");
                speed.onDragEnd();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.bars == 6 && undoCount() == stepsSpeed + 1 && host.undoHistory.getUndoNames()[0] == "Animator speed");
                });
                CHECK (host.undoHistory.undo() && host.getMacroLayer().animator.bars == 2);
                eventually ([&]
                {
                    CHECK (speed.getValue() == 2.0 && page->getSpeedText() == "1 bar");
                });

                // not synced: a rate in Hz
                page->getSyncButton().trigger();
                eventually ([&]
                {
                    CHECK (! host.getMacroLayer().animator.sync && ! page->getSyncButton().isLitNow() && speed.getMinimum() < 0.05 && speed.getMaximum() == 5.0 && std::abs (speed.getValue() - 0.25) < 1.0e-6
                           && page->getSpeedText() == "0.25 Hz");
                });
                speed.setValue (2.0, juce::sendNotificationSync);
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.hz == 2.0f && page->getSpeedText() == "2.0 Hz");
                });
                page->getSyncButton().trigger();
                eventually ([&]
                {
                    CHECK (host.getMacroLayer().animator.sync && speed.getMaximum() == 7.0 && speed.getValue() == 2.0 && page->getSpeedText() == "1 bar");
                });

                // switching it on: the morph is on too, the puck is the animator's and the pad leaves it alone
                CHECK (host.setMorphEnabled (false));
                pump (100);
                animatorButton.trigger();
                eventually ([&]
                {
                    CHECK (host.isAnimatorEnabled() && host.getMacroLayer().morph.enabled && animatorButton.isLitNow() && animatorButton.getText() == "ANIMATOR ON");
                });

                juce::AudioBuffer<float> audio (2, kBlock);
                juce::MidiBuffer midiIn;
                audio.clear();
                for (int b = 0; b < 40; ++b)
                    host.processBlock (audio, midiIn);
                const auto live = host.getLivePuck();
                eventually ([&]
                {
                    CHECK (page->getReadout().startsWith ("Animator   X ") && page->getReadout().contains (juce::String (juce::roundToInt (live.first * 100.0f)) + " %"));
                    CHECK (host.isMacroMorphed (0) && std::abs (strip->getDial (0).getValue() - host.getMacroValue (0)) < 1.0e-3 && std::abs (page->getDial (0).getValue() - host.getMacroValue (0)) < 1.0e-3);   // the dials follow the animator
                });

                auto& pad = page->getPad();
                const auto area = pad.padArea();
                const auto event = [&pad] (juce::Point<float> p)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pad, &pad,
                                             juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false);
                };
                setParam (host, ug::idx::puckX, 0.0f);
                setParam (host, ug::idx::puckY, 0.0f);
                const auto stepsPad = undoCount();
                pad.mouseDown (event (area.getCentre()));
                pad.mouseUp (event (area.getCentre()));
                CHECK (getParam (host, ug::idx::puckX) == 0.0f && getParam (host, ug::idx::puckY) == 0.0f && ! pad.keyPressed (juce::KeyPress ('2', juce::ModifierKeys(), '2')) && undoCount() == stepsPad);

                animatorButton.trigger();
                eventually ([&]
                {
                    CHECK (! host.isAnimatorEnabled() && ! animatorButton.isLitNow() && animatorButton.getText() == "ANIMATOR OFF" && page->getReadout().startsWith ("Puck   X "));
                });
                pad.mouseDown (event (area.getCentre()));
                pad.mouseUp (event (area.getCentre()));
                CHECK (std::abs (getParam (host, ug::idx::puckX) - 0.5f) < 1.0e-3f);   // the pad is the puck's again
                setParam (host, ug::idx::puckX, 0.0f);
                setParam (host, ug::idx::puckY, 0.0f);
            }

            // the shape: six dials, FLIP and RESET, and EDIT SHAPE with the handles on the pad; the lock stops all of it
            {
                page->getPathButton (1).trigger();   // the circle
                pump (100);
                auto& pad = page->getPad();
                const auto area = pad.padArea();
                const auto at = [&area] (float x, float y) { return juce::Point<float> (area.getX() + x * area.getWidth(), area.getY() + y * area.getHeight()); };
                const auto event = [&pad] (juce::Point<float> p, juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
                {
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &pad, &pad,
                                             juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false);
                };
                const auto shapeNow = [&host] { return host.getMacroLayer().animator; };

                CHECK (page->getEditButton().getText() == "EDIT SHAPE" && ! page->isShapeEditing() && ! page->getEditButton().isLitNow() && page->getLockButton().getText() == "LOCK SHAPE");
                CHECK (page->getShapeDialLabel (0) == "SIZE" && page->getShapeDialLabel (1) == "STRETCH" && page->getShapeDialLabel (2) == "ROTATE" && page->getShapeDialLabel (3) == "MOVE X"
                       && page->getShapeDialLabel (4) == "MOVE Y" && page->getShapeDialLabel (5) == "START");
                CHECK (std::abs (page->getShapeDial (0).getValue() - 1.0) < 1.0e-6 && std::abs (page->getShapeDial (1).getValue()) < 1.0e-6 && std::abs (page->getShapeDial (2).getValue()) < 1.0e-6 && shapeNow().isPlainShape());

                // a dial is one step; a drag is heard as it goes and is one step when it ends
                const auto stepsDial = undoCount();
                page->getShapeDial (0).setValue (0.5, juce::sendNotificationSync);
                eventually ([&]
                {
                    CHECK (shapeNow().size == 0.5f && undoCount() == stepsDial + 1 && host.undoHistory.getUndoNames()[0] == "Animator size");
                });

                auto& rotateDial = page->getShapeDial (2);
                const auto stepsDrag = undoCount();
                rotateDial.onDragStart();
                rotateDial.setValue (20.0, juce::sendNotificationSync);
                rotateDial.setValue (45.0, juce::sendNotificationSync);
                CHECK (shapeNow().rotate == 45.0f && undoCount() == stepsDrag && page->getShapeDialLabel (2) == juce::String (juce::CharPointer_UTF8 ("45.0\xC2\xB0")));
                rotateDial.onDragEnd();
                eventually ([&]
                {
                    CHECK (shapeNow().rotate == 45.0f && undoCount() == stepsDrag + 1 && host.undoHistory.getUndoNames()[0] == "Animator rotation" && page->getShapeDialLabel (2) == "ROTATE");
                });
                CHECK (host.undoHistory.undo() && shapeNow().rotate == 0.0f && shapeNow().size == 0.5f);
                eventually ([&]
                {
                    CHECK (std::abs (rotateDial.getValue()) < 1.0e-6);
                });

                // FLIP and RESET
                page->getFlipButton().trigger();
                eventually ([&]
                {
                    CHECK (shapeNow().flip && page->getFlipButton().isLitNow());
                });
                page->getShapeDial (5).setValue (0.25, juce::sendNotificationSync);
                eventually ([&]
                {
                    CHECK (shapeNow().start == 0.25f);
                });
                page->getResetShapeButton().trigger();
                eventually ([&]
                {
                    CHECK (shapeNow().isPlainShape() && shapeNow().start == 0.0f && ! shapeNow().flip && shapeNow().path == 1 && std::abs (page->getShapeDial (0).getValue() - 1.0) < 1.0e-6);
                });

                // EDIT SHAPE: the pad changes the shape (not the puck), with its frame and handles
                page->getShapeDial (0).setValue (0.5, juce::sendNotificationSync);
                setParam (host, ug::idx::puckX, 0.0f);
                setParam (host, ug::idx::puckY, 0.0f);
                page->getEditButton().trigger();
                eventually ([&]
                {
                    CHECK (page->isShapeEditing() && page->getEditButton().isLitNow());
                });

                const auto stepsPad = undoCount();
                pad.mouseDown (event (at (0.5f, 0.5f)));          // the body: a move
                pad.mouseDrag (event (at (0.6f, 0.45f)));
                pad.mouseDrag (event (at (0.7f, 0.4f)));
                CHECK (undoCount() == stepsPad);                  // heard, but not a step yet
                pad.mouseUp (event (at (0.7f, 0.4f)));
                eventually ([&]
                {
                    CHECK (std::abs (shapeNow().moveX - 0.8f) < 0.02f && std::abs (shapeNow().moveY - 0.4f) < 0.02f && undoCount() == stepsPad + 1 && host.undoHistory.getUndoNames()[0] == "Animator shape");
                    CHECK (getParam (host, ug::idx::puckX) == 0.0f && getParam (host, ug::idx::puckY) == 0.0f);   // the puck is not touched
                });

                const auto turnHandle = pad.getHandles().rotate;
                CHECK (pad.dragAt (turnHandle) == ug::MorphPad::dragRotate && pad.dragAt (pad.getHandles().size) == ug::MorphPad::dragScale && pad.dragAt (at (0.7f, 0.4f)) == ug::MorphPad::dragMove);
                pad.mouseDown (event (turnHandle));                // the round handle: a turn, to the right of the shape's middle is 90 degrees
                pad.mouseDrag (event (at (0.9f, 0.4f)));
                pad.mouseUp (event (at (0.9f, 0.4f)));
                CHECK (std::abs (shapeNow().rotate - 90.0f) < 1.0f);
                pad.mouseDown (event (pad.getHandles().rotate));   // Shift: in steps of 15 degrees
                pad.mouseDrag (event (at (0.9f, 0.3f), juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier));
                pad.mouseUp (event (at (0.9f, 0.3f), juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier));
                CHECK (shapeNow().rotate == 60.0f);

                const auto sizeBefore = shapeNow().size;
                const auto sizeHandle = pad.getHandles().size, middle = at (0.7f, 0.4f);
                pad.mouseDown (event (sizeHandle));                // the square handle: nearer the middle is smaller
                pad.mouseDrag (event (middle + (sizeHandle - middle) * 0.5f));
                pad.mouseUp (event (middle + (sizeHandle - middle) * 0.5f));
                CHECK (shapeNow().size < sizeBefore * 0.7f && shapeNow().size >= ug::animator::kMinSize);

                juce::MouseWheelDetails wheel {};
                wheel.deltaY = 0.2f;
                const auto sizeSmall = shapeNow().size;
                pad.mouseWheelMove (event (at (0.5f, 0.5f)), wheel);   // the wheel sizes it
                eventually ([&]
                {
                    CHECK (shapeNow().size > sizeSmall);
                });

                pad.mouseDoubleClick (event (at (0.5f, 0.5f)));       // double-click puts it back
                eventually ([&]
                {
                    CHECK (shapeNow().isPlainShape() && shapeNow().start == 0.0f);
                });

                // the lock: nothing changes the shape, and the settings come back with the preset
                page->getShapeDial (0).setValue (0.5, juce::sendNotificationSync);
                pump (100);
                page->getLockButton().trigger();
                eventually ([&]
                {
                    CHECK (shapeNow().locked && page->getLockButton().isLitNow() && ! page->getShapeDial (0).isEnabled() && ! page->getShapeDial (5).isEnabled());
                });
                const auto lockedShape = shapeNow();
                const auto stepsLocked = undoCount();
                pad.mouseDown (event (at (0.5f, 0.5f)));
                pad.mouseDrag (event (at (0.7f, 0.3f)));
                pad.mouseUp (event (at (0.7f, 0.3f)));
                pad.mouseDown (event (pad.getHandles().rotate));
                pad.mouseDrag (event (at (0.9f, 0.5f)));
                pad.mouseUp (event (at (0.9f, 0.5f)));
                pad.mouseWheelMove (event (at (0.5f, 0.5f)), wheel);
                pad.mouseDoubleClick (event (at (0.5f, 0.5f)));
                page->getFlipButton().trigger();
                page->getResetShapeButton().trigger();
                eventually ([&]
                {
                    CHECK (shapeNow() == lockedShape && undoCount() == stepsLocked);
                });

                page->getLockButton().trigger();
                eventually ([&]
                {
                    CHECK (! shapeNow().locked && page->getShapeDial (0).isEnabled());
                });
                page->getResetShapeButton().trigger();
                eventually ([&]
                {
                    CHECK (shapeNow().isPlainShape());
                });

                // EDIT SHAPE off: the pad is the puck's again
                page->getEditButton().trigger();
                eventually ([&]
                {
                    CHECK (! page->isShapeEditing() && ! page->getEditButton().isLitNow());
                });
                pad.mouseDown (event (at (0.5f, 0.5f)));
                pad.mouseUp (event (at (0.5f, 0.5f)));
                CHECK (std::abs (getParam (host, ug::idx::puckX) - 0.5f) < 1.0e-3f);
                setParam (host, ug::idx::puckX, 0.0f);
                setParam (host, ug::idx::puckY, 0.0f);
            }

            // the button of the strip closes the panel again
            button.trigger();
            eventually ([&]
            {
                CHECK (findPage (*editor) == nullptr && ! button.isLitNow());
            });
        }
    }
}

// ---- the RANDOMIZER panel: the module tree, the two modes and the toolbar's RND / MUT button (0.39.0) -----------------------------------
void testRandomizerPanel (const TestEnv&)
{
    using namespace ug;

    RandomizerOptions saved;
    Settings::Generator gen;
    int saves = 0, genSaves = 0, runs = 0;
    RandomizerOptions lastRun;
    uint64_t last = 0;
    juce::String message;
    RandomizerValues values {};
    for (int i = 0; i < kNumParams; ++i)
        values[static_cast<size_t> (i)] = defaultValue (i);
    RandomizerContext ctx;

    RandomizerPage::Actions actions;
    actions.getOptions = [&] { return saved; };
    actions.setOptions = [&] (const RandomizerOptions& o) { saved = o; ++saves; };
    actions.getGenerator = [&] { return gen; };
    actions.setGenerator = [&] (const Settings::Generator& g) { gen = g; ++genSaves; };
    actions.run = [&] (const RandomizerOptions& o)
    {
        lastRun = o;
        ++runs;
        last = o.seed != 0 ? o.seed : 4242;
        message = "run " + juce::String (runs);
        return RandomizerPage::RunResult { last, message };
    };
    actions.lastSeed = [&] { return last; };
    actions.lastMessage = [&] { return message; };
    actions.currentValues = [&] { return values; };
    actions.context = [&] { return ctx; };
    actions.generateBank = [] {};
    int learnReads = 0;
    actions.learnedSummary = [&] { ++learnReads; return juce::String ("Learned from: Test 9."); };

    RandomizerPage page (actions);
    page.setSize (580 - 24, 532 - 24 - 22);   // what the side panel gives a page

    const std::function<juce::Component* (juce::Component&, const juce::String&, size_t&)> findAny =
        [&findAny] (juce::Component& root, const juce::String& title, size_t& skip) -> juce::Component*
    {
        for (auto* child : root.getChildren())
        {
            if ((dynamic_cast<juce::Button*> (child) != nullptr || dynamic_cast<StateButton*> (child) != nullptr) && child->getTitle() == title && skip-- == 0)
                return child;
            if (auto* found = findAny (*child, title, skip))
                return found;
        }
        return nullptr;
    };
    const auto control = [&] (const juce::String& title, size_t which = 0) -> juce::Component*
    {
        size_t skip = which;
        return findAny (page, title, skip);
    };
    const auto stateButton = [&] (const juce::String& title, size_t which = 0) { return dynamic_cast<StateButton*> (control (title, which)); };
    const auto click = [&] (const juce::String& title, size_t which = 0)
    {
        if (auto* c = control (title, which))
        {
            if (auto* s = dynamic_cast<StateButton*> (c))
                s->trigger();
            else if (auto* b = dynamic_cast<juce::Button*> (c))
            {
                if (b->onClick)
                    b->onClick();   // (triggerClick() is asynchronous)
            }
        }
        else
            CHECK (false);
    };
    const std::function<juce::Slider* (juce::Component&, const juce::String&)> findSlider = [&findSlider] (juce::Component& root, const juce::String& title) -> juce::Slider*
    {
        for (auto* child : root.getChildren())
        {
            if (auto* s = dynamic_cast<juce::Slider*> (child))
                if (s->getTitle() == title)
                    return s;
            if (auto* found = findSlider (*child, title))
                return found;
        }
        return nullptr;
    };
    const auto lockOf = [&] (int module) { return page.slotForModule (module)->isLocked(); };

    // everything that shows is inside the page, on both tabs, and the buttons and the groups do not overlap
    for (int tab : { RandomizerPage::modulesTab, RandomizerPage::optionsTab, RandomizerPage::modulesTab })
    {
        page.showTab (tab);
        bool inside = true, apart = true;
        const auto children = page.getChildren();
        for (auto* a : children)
        {
            if (! a->isVisible())
                continue;

            inside = inside && page.getLocalBounds().contains (a->getBounds());
            for (auto* b : children)
                if (a != b && b->isVisible() && (dynamic_cast<StateButton*> (a) != nullptr || dynamic_cast<ModuleGroup*> (a) != nullptr)
                    && (dynamic_cast<StateButton*> (b) != nullptr || dynamic_cast<ModuleGroup*> (b) != nullptr))
                    apart = apart && ! a->getBounds().intersects (b->getBounds());
        }
        CHECK (inside && apart);
    }

    // inside every group the lock, the icon and the slots (with their circle and lock) fit
    {
        bool fits = true;
        for (int g = 0; g < 4; ++g)
        {
            auto& group = *page.groupAt (g);
            fits = fits && group.getLocalBounds().contains (group.getIcon().getBounds()) && group.getLocalBounds().contains (group.getLock().getBounds())
                   && ! group.getIcon().getBounds().intersects (group.getLock().getBounds());
            for (int i = 0; i < group.getNumSlots(); ++i)
            {
                auto& slot = group.getSlot (i);
                fits = fits && group.getLocalBounds().contains (slot.getBounds()) && slot.getLocalBounds().contains (slot.getTrigger().getBounds())
                       && slot.getLocalBounds().contains (slot.getLock().getBounds()) && ! slot.getTrigger().getBounds().intersects (slot.getLock().getBounds())
                       && ! slot.getBounds().intersects (group.getIcon().getBounds());
            }
        }
        CHECK (fits);
    }

    // the defaults: RANDOMIZE, the usual modules unlocked (routing, timing and levels locked), the groups' locks show it
    CHECK (page.getOptions() == RandomizerOptions() && ! page.getGenerator().mutate && page.getTab() == RandomizerPage::modulesTab);
    CHECK (stateButton ("RANDOMIZE")->isLitNow() && ! stateButton ("MUTATE")->isLitNow() && stateButton ("RANDOMIZE ALL") != nullptr);
    CHECK (! lockOf (rmGate) && ! lockOf (rmPatternMode) && lockOf (rmRouting) && lockOf (rmTiming) && lockOf (rmLevels) && ! lockOf (randomModule (1, rcEq)));
    CHECK (page.groupAt (RandomizerPage::gateGroup)->getLock().getState() == LockButton::State::mixed
           && page.groupAt (RandomizerPage::patternGroup)->getLock().getState() == LockButton::State::unlocked
           && page.groupAt (RandomizerPage::channel1Group)->getLock().getState() == LockButton::State::unlocked);
    CHECK (page.getResultText().startsWith ("Nothing yet"));

    // a slot says what its module holds now, and follows the sound
    {
        const auto summary = [&] (int module) { return page.slotForModule (module)->getSummary(); };
        CHECK (summary (rmGate).name == "Envelope" && summary (rmGate).state == describeModule (values, rmGate).state);
        CHECK (summary (rmPatternMode).state == "Selected" && summary (rmRouting).state == "Normal" && summary (rmTiming).state.startsWith ("1/16"));
        CHECK (summary (randomModule (0, rcDelay)).active && summary (randomModule (0, rcFilter)).state == describeModule (values, randomModule (0, rcFilter)).state);
        CHECK (page.slotForPattern (1)->getSummary().state == describePattern (values, ctx, 1).state && page.slotForPattern (1)->getSummary().name == "Pattern 1");

        values[static_cast<size_t> (idx::fxOn (0, idx::fxDelay))] = 0.0f;
        values[static_cast<size_t> (idx::chain (0, idx::filterType))] = 0.25f;
        values[static_cast<size_t> (idx::fxOn (0, idx::fxFilter))] = 1.0f;
        values[static_cast<size_t> (idx::patternMode)] = 0.75f;
        eventually ([&]
        {
            CHECK (! summary (randomModule (0, rcDelay)).active && summary (randomModule (0, rcDelay)).state == "off");
            CHECK (summary (randomModule (0, rcFilter)).state == "Low-pass" && summary (rmPatternMode).state == describeModule (values, rmPatternMode).state
                   && summary (rmPatternMode).state != "Selected" && summary (rmPatternMode).state.contains ("4"));
        });
    }

    // locks: a module's own lock, a group's lock (unlocks all, or locks all when something could change), saved at once
    click ("Lock Routing");
    CHECK (saves == 1 && (saved.modules & moduleBit (rmRouting)) != 0u && ! lockOf (rmRouting));
    click ("Lock Routing");
    CHECK (saved.modules == kDefaultRandomModules && lockOf (rmRouting));

    click ("Lock Channel 1");   // something could change in it: all five are locked
    CHECK (page.groupAt (RandomizerPage::channel1Group)->getLock().getState() == LockButton::State::locked && (saved.modules & (0x1Fu << rmFirstChannel)) == 0u
           && lockOf (randomModule (0, rcDelay)) && ! lockOf (randomModule (1, rcDelay)));
    click ("Lock Channel 1");   // all locked: unlock all
    CHECK (page.groupAt (RandomizerPage::channel1Group)->getLock().getState() == LockButton::State::unlocked && (saved.modules & (0x1Fu << rmFirstChannel)) == (0x1Fu << rmFirstChannel));
    click ("Lock Gate");        // mixed: lock all
    CHECK (page.groupAt (RandomizerPage::gateGroup)->getLock().getState() == LockButton::State::locked && lockOf (rmGate));
    click ("Lock Gate");        // then all five are unlocked (routing, timing and levels as well)
    CHECK (page.groupAt (RandomizerPage::gateGroup)->getLock().getState() == LockButton::State::unlocked && ! lockOf (rmRouting) && ! lockOf (rmLevels));
    click ("Lock Routing");
    click ("Lock Timing");
    click ("Lock Levels");
    CHECK (saved.modules == kDefaultRandomModules);
    click ("Lock Pattern");     // the pattern group's lock is the PATTERN module
    CHECK ((saved.modules & moduleBit (rmPattern)) == 0u && page.groupAt (RandomizerPage::patternGroup)->getLock().getState() == LockButton::State::locked);
    click ("Lock Pattern");
    CHECK (saved.modules == kDefaultRandomModules);

    // the patterns: FOLLOW SELECTED (on) shows only the selected one unlocked and the locks are off; turned off, the locks are the patterns that change
    {
        CHECK (saved.selectedPatternOnly);
        CHECK (! page.slotForPattern (1)->isLocked() && page.slotForPattern (2)->isLocked() && page.slotForPattern (3)->isLocked());
        CHECK (! page.slotForPattern (1)->getLock().isEnabled() && ! page.slotForPattern (2)->getLock().isEnabled());

        ctx.selectedPattern = 3;
        eventually ([&]
        {
            CHECK (page.slotForPattern (1)->isLocked() && ! page.slotForPattern (3)->isLocked());   // it follows the grid
        });

        page.showTab (RandomizerPage::optionsTab);
        click ("FOLLOW SELECTED");
        CHECK (! saved.selectedPatternOnly && saved.patterns == 0b0100u);                        // what was changing keeps changing
        page.showTab (RandomizerPage::modulesTab);
        CHECK (page.slotForPattern (3)->getLock().isEnabled() && ! page.slotForPattern (3)->isLocked() && page.slotForPattern (1)->isLocked());
        click ("Lock pattern 1");
        CHECK (saved.patterns == 0b0101u && ! page.slotForPattern (1)->isLocked());
        click ("Lock pattern 3");
        click ("Lock pattern 1");
        CHECK (saved.patterns == 0u && page.slotForPattern (1)->isLocked() && page.slotForPattern (3)->isLocked());
        click ("Lock pattern 2");

        page.showTab (RandomizerPage::optionsTab);
        click ("FOLLOW SELECTED");
        CHECK (saved.selectedPatternOnly);
        page.showTab (RandomizerPage::modulesTab);
        ctx.selectedPattern = 1;
        pump (250);
    }

    // the modes: MUTATE has DIVERGENCE, its own big button, the source and the method; RANDOMIZE has the types, the reach and the pattern options
    {
        page.showTab (RandomizerPage::optionsTab);
        CHECK (stateButton ("CHANGE TYPES")->isEnabledNow() && stateButton ("EUCLIDEAN")->isEnabledNow() && ! stateButton ("SOURCE: LIBRARY")->isEnabledNow()
               && ! stateButton ("METHOD: SWAP")->isEnabledNow() && stateButton ("LEARN FROM MY LIBRARY")->isEnabledNow());

        // LEARN FROM MY LIBRARY: off by default (the note says so), on it asks for a style, then shows what the library offers
        {
            const auto note = [&] { return page.getLearnNote(); };
            const int readsBefore = learnReads;
            CHECK (! saved.learn && ! stateButton ("LEARN FROM MY LIBRARY")->isLitNow() && learnReads >= 1 && note().contains ("built-in"));
            click ("LEARN FROM MY LIBRARY");
            CHECK (saved.learn && stateButton ("LEARN FROM MY LIBRARY")->isLitNow() && learnReads == readsBefore + 1 && note().contains ("Choose a STYLE"));
            click ("BASS");
            CHECK (note() == "Learned from: Test 9.");
            click ("BASS");
            click ("LEARN FROM MY LIBRARY");
            CHECK (! saved.learn && note().contains ("built-in"));
        }

        click ("MUTATE");
        CHECK (gen.mutate && genSaves == 1 && stateButton ("MUTATE ALL") != nullptr && stateButton ("RANDOMIZE ALL") == nullptr && stateButton ("MUTATE")->isLitNow());
        CHECK (! stateButton ("CHANGE TYPES")->isEnabledNow() && ! stateButton ("REACH: TYPICAL")->isEnabledNow() && ! stateButton ("EUCLIDEAN")->isEnabledNow()
               && stateButton ("SOURCE: LIBRARY")->isEnabledNow() && stateButton ("METHOD: SWAP")->isEnabledNow() && stateButton ("GENERATE BANK...")->isEnabledNow()
               && ! stateButton ("LEARN FROM MY LIBRARY")->isEnabledNow() && page.getLearnNote().contains ("MUTATE"));
        auto* densitySlider = findSlider (page, "Density");
        CHECK (densitySlider != nullptr && ! densitySlider->isEnabled());

        click ("SOURCE: LIBRARY");
        CHECK (gen.scope == MutateScope::bank && stateButton ("SOURCE: THIS BANK") != nullptr);
        click ("METHOD: SWAP");
        CHECK (gen.method == MutateMethod::crossover && stateButton ("METHOD: CROSSOVER") != nullptr);
        click ("SOURCE: THIS BANK");
        click ("METHOD: CROSSOVER");
        CHECK (gen.scope == MutateScope::library && gen.method == MutateMethod::swap);

        click ("RANDOMIZE");
        CHECK (! gen.mutate && stateButton ("RANDOMIZE ALL") != nullptr && stateButton ("CHANGE TYPES")->isEnabledNow() && stateButton ("GENERATE BANK...")->isEnabledNow());
        page.showTab (RandomizerPage::modulesTab);
    }

    // the triggers: a circle changes that module even when it is locked, an icon the unlocked modules of its group (all of them when it is all locked), ALL the unlocked ones
    {
        click ("Lock Channel 2 Filter");   // locked now
        CHECK (lockOf (randomModule (1, rcFilter)));
        const int before = runs;
        click ("Trigger Channel 2 Filter");
        CHECK (runs == before + 1 && lastRun.modules == moduleBit (randomModule (1, rcFilter)) && lastRun.seed == 0u);
        click ("Trigger Routing");          // locked by default, and it is what was asked for
        CHECK (lastRun.modules == moduleBit (rmRouting));
        click ("Trigger Envelope");
        CHECK (lastRun.modules == moduleBit (rmGate));

        click ("Trigger pattern 3");
        CHECK (lastRun.modules == moduleBit (rmPattern) && ! lastRun.selectedPatternOnly && lastRun.patterns == 0b0100u);

        click ("Trigger Gate");             // routing, timing and levels are locked: they stay out
        CHECK (lastRun.modules == (moduleBit (rmGate) | moduleBit (rmPatternMode)));
        click ("Trigger Channel 2");        // the locked filter stays out of the group
        CHECK (lastRun.modules == ((0x1Fu << (rmFirstChannel + rcCount)) & ~moduleBit (randomModule (1, rcFilter))));
        click ("Lock Channel 1");
        click ("Trigger Channel 1");        // all five are locked, so all five
        CHECK (lastRun.modules == (0x1Fu << rmFirstChannel));
        click ("Lock Channel 1");
        click ("Lock Channel 2 Filter");
        click ("Trigger Pattern");          // follow selected: the selected pattern (1)
        CHECK (lastRun.modules == moduleBit (rmPattern) && lastRun.patterns == 0b0001u && ! lastRun.selectedPatternOnly);
        click ("Lock Pattern");
        click ("Trigger Pattern");          // the group is locked: all four
        CHECK (lastRun.patterns == 0b1111u);
        click ("Lock Pattern");

        // ALL changes what is not locked, with the options as they are; the seed typed is passed, the result is shown, USE LAST puts the last seed in the box
        page.runAll();
        CHECK (lastRun.modules == saved.modules && lastRun.modules == kDefaultRandomModules && lastRun.seed == 0u && page.getResultText() == message);
        page.setSeedText ("777");
        click ("RANDOMIZE ALL");
        CHECK (lastRun.seed == 777u && last == 777u);
        page.setSeedText ({});
        click ("USE LAST");
        CHECK (page.getSeedText() == "777");
        page.setSeedText ({});
    }

    // the options tab (the options of the first panel are all still there, saved at once)
    {
        page.showTab (RandomizerPage::optionsTab);
        click ("CHANGE TYPES");
        CHECK (saved.changeTypes && stateButton ("CHANGE TYPES")->isLitNow());
        click ("REACH: TYPICAL");
        CHECK (saved.reach == Reach::wide && stateButton ("REACH: WIDE") != nullptr);
        click ("EUCLIDEAN");
        CHECK (saved.euclidean);

        auto* combine = stateButton ("COMBINE: MIX");
        CHECK (combine != nullptr && ! combine->isEnabledNow());
        click ("BASS");
        click ("DRUMS");
        CHECK (saved.styles == ((1u << static_cast<int> (Style::bass)) | (1u << static_cast<int> (Style::drums))) && stateButton ("BASS")->isLitNow());
        CHECK (stateButton ("COMBINE: MIX")->isEnabledNow());
        click ("COMBINE: MIX");
        CHECK (saved.combine == Combine::pickOne && stateButton ("COMBINE: PICK ONE") != nullptr);
        click ("COMBINE: PICK ONE");
        CHECK (saved.combine == Combine::widen);
        click ("BASS");
        click ("DRUMS");
        CHECK (saved.styles == 0u && ! stateButton ("COMBINE: WIDEN")->isEnabledNow());

        auto* amount = findSlider (page, "Amount");
        auto* density = findSlider (page, "Density");
        auto* accent = findSlider (page, "Accent");
        auto* ties = findSlider (page, "Ties");
        CHECK (amount != nullptr && density != nullptr && accent != nullptr && ties != nullptr);
        if (amount != nullptr && density != nullptr && accent != nullptr && ties != nullptr)
        {
            amount->setValue (40.0, juce::sendNotificationSync);
            CHECK (std::abs (saved.amount - 0.4f) < 1.0e-6f);
            accent->setValue (80.0, juce::sendNotificationSync);
            CHECK (std::abs (saved.accent - 0.8f) < 1.0e-6f);

            CHECK (saved.density < 0.0f && saved.ties < 0.0f && stateButton ("AUTO", 0)->isLitNow() && stateButton ("AUTO", 1)->isLitNow());
            density->setValue (30.0, juce::sendNotificationSync);
            CHECK (std::abs (saved.density - 0.3f) < 1.0e-6f && ! stateButton ("AUTO", 0)->isLitNow() && stateButton ("AUTO", 1)->isLitNow());
            click ("AUTO", 0);
            CHECK (saved.density < 0.0f);
            ties->setValue (0.0, juce::sendNotificationSync);
            CHECK (saved.ties == 0.0f && ! stateButton ("AUTO", 1)->isLitNow());   // "no ties" is a value, not auto
            CHECK (density->keyPressed (juce::KeyPress (juce::KeyPress::upKey)) && std::abs (saved.density - 0.55f) < 1.0e-6f);   // the keyboard nudges
        }
        page.showTab (RandomizerPage::modulesTab);
    }

    // the toolbar's RND / MUT button, in a real editor: it fits, does not touch its neighbours, randomizes or mutates by the mode, and its arrow opens the panel
    {
        UltraGateAudioProcessor host;
        host.prepareToPlay (kSampleRate, kBlock);
        auto editor = openEditor (host);
        Settings::setGenerator ({});

        auto* rnd = findButton (*editor, "RND");
        auto* save = findButton (*editor, "SAVE");
        auto* undo = findButton (*editor, "UNDO");
        auto* redo = findButton (*editor, "REDO");
        auto* settings = findButton (*editor, "SETTINGS");
        CHECK (rnd != nullptr && save != nullptr && undo != nullptr && redo != nullptr && settings != nullptr);

        if (rnd != nullptr && save != nullptr && undo != nullptr && redo != nullptr && settings != nullptr)
        {
            namespace L = ug::layout;
            const auto bar = juce::Rectangle<int> (4, L::kToolbarY, L::kToolbarWidth, L::kToolbarHeight);
            CHECK (bar.contains (rnd->getBounds()) && bar.contains (settings->getBounds()));
            CHECK (save->getRight() <= undo->getX() && undo->getRight() <= redo->getX() && redo->getRight() <= rnd->getX() && rnd->getRight() <= settings->getX());

            const auto steps = host.undoHistory.getUndoNames().size();
            rnd->trigger();
            CHECK (host.undoHistory.getUndoNames().size() == steps + 1 && host.undoHistory.getUndoNames()[0] == "Randomize");
            CHECK (findButton (*editor, "RANDOMIZE ALL") == nullptr);      // the button itself does not open the panel

            rnd->openDropDown();                                           // its arrow does
            eventually ([&]
            {
                CHECK (findButton (*editor, "RANDOMIZE ALL") != nullptr && findButton (*editor, "MODULES") != nullptr);
            });

            if (auto* run = findButton (*editor, "RANDOMIZE ALL"))
            {
                run->trigger();                                            // the panel's button randomizes too, with the saved options
                CHECK (host.undoHistory.getUndoNames().size() == steps + 2);
            }

            // a circle in the real panel changes just that module
            const auto beforeValue = host.currentValues();
            if (auto* circle = findAnyButton (*editor, "Trigger Envelope"))
            {
                circle->onClick();
                CHECK (host.undoHistory.getUndoNames().size() == steps + 3 && host.undoHistory.getUndoNames()[0] == "Randomize sound");
                const auto afterValue = host.currentValues();
                bool onlyGate = true;
                for (int i = 0; i < kNumParams; ++i)
                    if (afterValue[static_cast<size_t> (i)] != beforeValue[static_cast<size_t> (i)])
                        onlyGate = onlyGate && (i == idx::attack || i == idx::decay || i == idx::shuffle);
                CHECK (onlyGate);
            }
            else
                CHECK (false);

            // MUTATE: the button reads MUT and mutates with modules of the library (the starter bank), as one undo step
            if (auto* mutate = findButton (*editor, "MUTATE"))
            {
                mutate->trigger();
                eventually ([&]
                {
                    CHECK (findButton (*editor, "MUT") != nullptr && findButton (*editor, "RND") == nullptr && findButton (*editor, "MUTATE ALL") != nullptr);
                });

                const auto count = host.undoHistory.getUndoNames().size();
                findButton (*editor, "MUT")->trigger();
                CHECK (host.undoHistory.getUndoNames().size() == count + 1 && host.undoHistory.getUndoNames()[0] == "Mutate");

                findButton (*editor, "MUTATE ALL")->trigger();
                CHECK (host.undoHistory.getUndoNames().size() == count + 2);

                if (auto* circle = findAnyButton (*editor, "Trigger Channel 1 Filter"))
                {
                    circle->onClick();
                    CHECK (host.undoHistory.getUndoNames().size() == count + 3 && host.undoHistory.getUndoNames()[0] == "Mutate effects");
                }

                findButton (*editor, "RANDOMIZE")->trigger();
                eventually ([&]
                {
                    CHECK (findButton (*editor, "RND") != nullptr && findButton (*editor, "MUT") == nullptr);
                });
            }
            else
                CHECK (false);
        }

        Settings::setGenerator ({});
    }
}

} // namespace

void runPanelTests (const TestEnv& env)
{
    testMorphPanel (env);
    testRandomizerPanel (env);
}
} // namespace ugtest

// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "UltraGateLookAndFeel.h"

using namespace ug::theme;

UltraGateLookAndFeel::UltraGateLookAndFeel()
{
    applyColours();
}

void UltraGateLookAndFeel::applyColours()
{
    setColour (juce::ResizableWindow::backgroundColourId, background);
    setColour (juce::Label::textColourId, textSecondary);
    setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, cardBorder);
    setColour (juce::Slider::thumbColourId, textPrimary);
    setColour (juce::TextEditor::backgroundColourId, background);
    setColour (juce::TextEditor::textColourId, textPrimary);
    setColour (juce::TextEditor::outlineColourId, cardBorder);
    setColour (juce::TextEditor::focusedOutlineColourId, accent);
    setColour (juce::CaretComponent::caretColourId, accent);
    setColour (juce::TooltipWindow::backgroundColourId, card);
    setColour (juce::TooltipWindow::textColourId, textPrimary);
    setColour (juce::TooltipWindow::outlineColourId, cardBorder);
    setColour (juce::PopupMenu::backgroundColourId, card);
    setColour (juce::PopupMenu::textColourId, textPrimary);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, textPrimary);
    setColour (juce::ScrollBar::thumbColourId, accent.withAlpha (0.7f));
}

namespace
{
    // The same layout is used to size the tooltip window and to draw it, so the text always fits.
    juce::TextLayout layoutTooltip (const juce::String& text, juce::Colour colour)
    {
        juce::AttributedString attributed;
        attributed.setJustification (juce::Justification::centred);
        attributed.setWordWrap (juce::AttributedString::byWord);
        attributed.append (text, UltraGateLookAndFeel::uiFont (12.5f), colour);

        juce::TextLayout layout;
        layout.createLayout (attributed, 400.0f);
        return layout;
    }
}

juce::Rectangle<int> UltraGateLookAndFeel::getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                                              juce::Rectangle<int> parentArea)
{
    const auto layout = layoutTooltip (tipText, juce::Colours::black);
    const int w = static_cast<int> (layout.getWidth() + 16.0f);
    const int h = static_cast<int> (layout.getHeight() + 8.0f);

    return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
                                 screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 6) : screenPos.y + 6,
                                 w, h)
        .constrainedWithin (parentArea);
}

void UltraGateLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    const auto bounds = juce::Rectangle<int> (width, height);

    g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
    g.fillRect (bounds);   // every pixel of the window, corners included

    g.setColour (findColour (juce::TooltipWindow::outlineColourId));
    g.drawRect (bounds, 1);

    layoutTooltip (text, findColour (juce::TooltipWindow::textColourId))
        .draw (g, bounds.toFloat().reduced (8.0f, 4.0f));
}

juce::Font UltraGateLookAndFeel::uiFont (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

namespace
{
    /** A minimise or close button of the window's title bar: a raised square with a thick white symbol (the close button turns red under the mouse). */
    class WindowButton : public juce::Button
    {
    public:
        WindowButton (const juce::String& name, bool isClose) : juce::Button (name), close (isClose)
        {
            setTitle (name == "close" ? "Close" : "Minimise");
        }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);

            g.setColour (close && (over || down) ? juce::Colour (0xffd8343c).withMultipliedBrightness (down ? 0.85f : 1.0f)
                                                 : ug::theme::cellOff.brighter (over || down ? 0.35f : 0.12f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (over || down ? ug::theme::textPrimary : ug::theme::cellOffBorder.brighter (0.5f));
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);

            const auto glyph = r.withSizeKeepingCentre (r.getWidth() * 0.5f, r.getHeight() * 0.5f);
            g.setColour (ug::theme::textPrimary);

            if (close)
            {
                g.drawLine (glyph.getX(), glyph.getY(), glyph.getRight(), glyph.getBottom(), 2.0f);
                g.drawLine (glyph.getRight(), glyph.getY(), glyph.getX(), glyph.getBottom(), 2.0f);
            }
            else
            {
                g.fillRect (glyph.getX(), glyph.getCentreY() - 1.0f, glyph.getWidth(), 2.0f);
            }
        }

    private:
        bool close;
    };
}

juce::Button* UltraGateLookAndFeel::createDocumentWindowButton (int buttonType)
{
    if (buttonType == juce::DocumentWindow::closeButton)
        return new WindowButton ("close", true);

    if (buttonType == juce::DocumentWindow::minimiseButton)
        return new WindowButton ("minimise", false);

    return juce::LookAndFeel_V4::createDocumentWindowButton (buttonType);
}

void UltraGateLookAndFeel::drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g, int w, int h, int titleSpaceX, int titleSpaceW,
                                                       const juce::Image*, bool drawTitleTextOnLeft)
{
    if (w * h == 0)
        return;

    g.setColour (card);
    g.fillAll();
    g.setColour (cardBorder);
    g.fillRect (0, h - 1, w, 1);

    const auto font = uiFont (static_cast<float> (h) * 0.5f, true);
    g.setFont (font);
    const int textWidth = juce::GlyphArrangement::getStringWidthInt (font, window.getName());
    int textX = drawTitleTextOnLeft ? titleSpaceX : juce::jmax (titleSpaceX, (w - textWidth) / 2);

    if (textX + textWidth > titleSpaceX + titleSpaceW)
        textX = titleSpaceX + titleSpaceW - textWidth;

    g.setColour (window.isActiveWindow() ? textPrimary : textSecondary);
    g.drawText (window.getName(), textX, 0, textWidth, h, juce::Justification::centredLeft, true);
}

void UltraGateLookAndFeel::drawCard (juce::Graphics& g, juce::Rectangle<float> bounds,
                                     const juce::String& title, juce::Colour tint)
{
    g.setColour (card);
    g.fillRoundedRectangle (bounds, 9.0f);
    g.setColour (cardBorder);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 9.0f, 1.0f);

    if (title.isNotEmpty())
    {
        g.setColour (tint);
        g.setFont (uiFont (10.5f, true));
        g.drawText (title, bounds.reduced (10.0f, 5.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
    }
}

void UltraGateLookAndFeel::drawPill (juce::Graphics& g, juce::Rectangle<float> r, bool lit, bool hover, bool down,
                                     bool enabled, juce::Colour tint, const juce::String& text, float fontHeight)
{
    const float radius = juce::jmin (7.0f, r.getHeight() * 0.5f);
    r = r.reduced (0.5f);

    if (lit && enabled)
    {
        // soft glow, then the lit fill
        g.setColour (tint.withAlpha (0.16f));
        g.fillRoundedRectangle (r.expanded (1.5f), radius + 1.5f);
        g.setGradientFill (juce::ColourGradient::vertical (tint.brighter (0.15f).withAlpha (down ? 0.75f : 0.95f), r.getY(),
                                                           tint.darker (0.25f).withAlpha (down ? 0.65f : 0.85f), r.getBottom()));
        g.fillRoundedRectangle (r, radius);
        g.setColour (tint.brighter (0.4f));
        g.drawRoundedRectangle (r, radius, 1.0f);
    }
    else
    {
        g.setColour (down ? cellOffBorder : (hover ? cellOff.brighter (0.12f) : cellOff));
        g.fillRoundedRectangle (r, radius);
        g.setColour (hover && enabled ? tint.withAlpha (0.7f) : cellOffBorder);
        g.drawRoundedRectangle (r, radius, 1.0f);
    }

    g.setColour (! enabled ? textDim.withAlpha (0.6f) : (lit ? juce::Colour (0xff10131a) : textSecondary));
    g.setFont (uiFont (fontHeight, true));
    g.drawFittedText (text, r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
}

void UltraGateLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<float> (static_cast<float> (x), static_cast<float> (y),
                                                static_cast<float> (width), static_cast<float> (height));
    const float diameter = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const float arcRadius = diameter * 0.5f - 3.0f;
    const float arcWidth = juce::jmax (2.5f, diameter * 0.075f);
    const float bodyRadius = arcRadius - arcWidth - 1.5f;
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const auto tint = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const bool active = slider.isMouseOverOrDragging();

    // track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (cardBorder);
    g.strokePath (track, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc
    if (sliderPos > 0.001f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        g.setColour (tint.withAlpha (active ? 1.0f : 0.88f));
        g.strokePath (value, juce::PathStrokeType (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // body
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2e3441), centre.x, centre.y - bodyRadius,
                                             juce::Colour (0xff1b1e26), centre.x, centre.y + bodyRadius, false));
    g.fillEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f);
    g.setColour (active ? tint.withAlpha (0.55f) : cellOffBorder);
    g.drawEllipse (centre.x - bodyRadius, centre.y - bodyRadius, bodyRadius * 2.0f, bodyRadius * 2.0f, 1.0f);

    // pointer tick on the rim of the body
    juce::Path tick;
    tick.addRoundedRectangle (-1.1f, -bodyRadius + 1.5f, 2.2f, bodyRadius * 0.3f, 1.0f);
    g.setColour (textPrimary);
    g.fillPath (tick, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));

    // keyboard focus ring (only shown when focus arrived by keyboard, see KnobSlider)
    if (slider.hasKeyboardFocus (false) && static_cast<bool> (slider.getProperties().getWithDefault ("focusRing", false)))
    {
        g.setColour (textPrimary);
        g.drawEllipse (centre.x - arcRadius - 2.0f, centre.y - arcRadius - 2.0f,
                       (arcRadius + 2.0f) * 2.0f, (arcRadius + 2.0f) * 2.0f, 1.5f);
    }

    // clean value readout (a knob with the property noReadout has none: its label shows the value while it is pointed at, see LabeledKnob)
    if (static_cast<bool> (slider.getProperties().getWithDefault ("noReadout", false)))
        return;

    const auto text = slider.getTextFromValue (slider.getValue());
    g.setColour (textPrimary.withAlpha (0.92f));
    g.setFont (uiFont (juce::jlimit (8.0f, 11.0f, diameter * 0.24f), true));
    g.drawFittedText (text,
                      juce::Rectangle<float> (centre.x - bodyRadius * 0.82f, centre.y - bodyRadius * 0.42f,
                                              bodyRadius * 1.64f, bodyRadius * 0.9f).toNearestInt(),
                      juce::Justification::centred, 1, 0.55f);
}

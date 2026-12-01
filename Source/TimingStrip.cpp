// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TimingStrip.h"

#include "MainLayout.h"
#include "Settings.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kWidth = 790;                                  // the open panel
    constexpr int kRow1 = 58, kRow2 = 90, kMessageY = 30, kDetailY = 118;

    const juce::String kDot { juce::CharPointer_UTF8 (" \xC2\xB7 ") };

    float valueOf (UltraGateAudioProcessor& proc, int index)
    {
        auto* parameter = proc.apvts.getParameter (paramId (index));
        return parameter != nullptr ? parameter->getValue() : 0.0f;
    }

    juce::String signatureText (int numerator, int denominator)
    {
        return juce::String (numerator) + "/" + juce::String (denominator);
    }

    juce::String tempoText (double bpm)
    {
        return juce::String (bpm, 1) + " BPM";
    }

    void label (juce::Graphics& g, const juce::String& text, int x, int y, int w, int h = 24)
    {
        g.setColour (theme::textDim);
        g.setFont (UltraGateLookAndFeel::uiFont (9.5f, true));
        g.drawText (text, x, y, w, h, juce::Justification::centredLeft, false);
    }
}

TimingStrip::TimingStrip (UltraGateAudioProcessor& processor, std::function<bool()> autoExpandAllowed)
    : proc (processor), canAutoExpand (std::move (autoExpandAllowed))
{
    userExpanded = Settings::timingExpanded();

    setTitle ("Timing");
    setWantsKeyboardFocus (false);
    setUpButtons();

    messageLabel.setFont (UltraGateLookAndFeel::uiFont (11.5f, true));
    messageLabel.setColour (juce::Label::textColourId, theme::notice);
    messageLabel.setJustificationType (juce::Justification::centredLeft);
    messageLabel.setMinimumHorizontalScale (0.8f);
    addChildComponent (messageLabel);

    applyExpanded();
    refresh();
}

void TimingStrip::setUpButtons()
{
    const auto add = [this] (StateButton& button, std::function<juce::String()> text, std::function<bool()> lit,
                             std::function<void()> click, const juce::String& tip, float font = 11.0f)
    {
        button.getText = std::move (text);
        button.isLit = std::move (lit);
        button.onClick = std::move (click);
        button.fontHeight = font;
        button.setDescription (tip);
        button.setTooltip (tip);
        addAndMakeVisible (button);
        button.refresh();
    };

    const auto isFree = [this] { return valueOf (proc, idx::lengthMode) > 0.5f; };

    add (toggleButton, [this] { return juce::String (isExpanded() ? "^" : "v"); }, [] { return false; },
         [this] { setExpanded (! isExpanded()); },
         "Shows or hides the timing panel: length, step size and feel, and what to do with the end of the bar. Escape closes it.");

    add (gotItButton, [] { return juce::String ("GOT IT"); }, [] { return false; },
         [this]
         {
             attention.acknowledge();
             attentionExpanded = false;
             applyExpanded();
             refresh();
         },
         "Dismisses the message", 10.5f);
    gotItButton.accent = theme::notice;

    add (autoButton, [] { return juce::String ("AUTO"); }, [isFree] { return ! isFree(); },
         [this] { UltraGateAudioProcessor::TimingChange c; c.freeLength = false; change (c); },
         "AUTO length: as many steps as fit the bar at the chosen step size; the pattern starts again at every bar line");
    add (freeButton, [] { return juce::String ("FREE"); }, isFree,
         [this] { UltraGateAudioProcessor::TimingChange c; c.freeLength = true; change (c); },
         "FREE length: the number of steps you choose; the pattern repeats every that many steps, counted from the start of the project");

    static const char* const sizeNames[5] = { "1/4", "1/8", "1/16", "1/32", "1/64" };
    static const char* const feelNames[3] = { "STRAIGHT", "TRIPLET", "DOTTED" };
    static const char* const fitNames[2]  = { "WHOLE STEPS", "CUT LAST STEP" };

    for (int i = 0; i < 5; ++i)
        add (sizeButtons[static_cast<size_t> (i)], [i] { return juce::String (sizeNames[i]); },
             [this, i] { return decodeStepSizeIndex (valueOf (proc, idx::stepSize)) == i; },
             [this, i] { UltraGateAudioProcessor::TimingChange c; c.size = static_cast<StepSize> (i); change (c); },
             juce::String ("Step size ") + sizeNames[i] + ": the length of one step. The steps keep their rhythm when it changes");

    for (int i = 0; i < 3; ++i)
        add (feelButtons[static_cast<size_t> (i)], [i] { return juce::String (feelNames[i]); },
             [this, i] { return static_cast<int> (decodeStepFeel (valueOf (proc, idx::stepFeel))) == i; },
             [this, i] { UltraGateAudioProcessor::TimingChange c; c.feel = static_cast<StepFeel> (i); change (c); },
             i == 0 ? "Straight steps" : (i == 1 ? "Triplet steps: two thirds of the straight length" : "Dotted steps: one and a half times the straight length"),
             10.5f);

    for (int i = 0; i < 2; ++i)
        add (fitButtons[static_cast<size_t> (i)], [i] { return juce::String (fitNames[i]); },
             [this, i] { return (valueOf (proc, idx::barFit) > 0.5f) == (i == 1); },
             [this, i] { UltraGateAudioProcessor::TimingChange c; c.shortenLast = i == 1; change (c); },
             i == 0 ? "When the bar is not a whole number of steps: the rest of the bar is silent"
                    : "When the bar is not a whole number of steps: the last step is cut at the bar line",
             10.5f);

    add (lengthMinus, [] { return juce::String ("-"); }, [] { return false; },
         [this] { UltraGateAudioProcessor::TimingChange c; c.length = juce::jmax (1, proc.currentLayout().steps - 1); change (c); },
         "One step shorter (sets FREE)", 13.0f);
    add (lengthPlus, [] { return juce::String ("+"); }, [] { return false; },
         [this] { UltraGateAudioProcessor::TimingChange c; c.length = juce::jmin (kMaxSteps, proc.currentLayout().steps + 1); change (c); },
         "One step longer (sets FREE)", 13.0f);
    add (lengthButton,
         [this, isFree]
         {
             const int steps = proc.currentLayout().steps;
             return juce::String (isFree() ? "FREE " : "AUTO ") + juce::String (steps);
         },
         [] { return false; }, [this] { showLengthMenu(); },
         "The length of the pattern in steps. Click to choose a length (sets FREE)");
}

void TimingStrip::change (const UltraGateAudioProcessor::TimingChange& c)
{
    proc.changePatternTiming (c);
    refresh();
}

void TimingStrip::showLengthMenu()
{
    const int current = proc.currentLayout().steps;
    const bool free = valueOf (proc, idx::lengthMode) > 0.5f;

    juce::PopupMenu menu;
    for (int n = 1; n <= kMaxSteps; ++n)
        menu.addItem (n, juce::String (n) + (n == 1 ? " step" : " steps"), true, free && n == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lengthButton).withMinimumNumColumns (4),
                        [safe = juce::Component::SafePointer<TimingStrip> (this)] (int choice)
    {
        if (safe != nullptr && choice > 0)
        {
            UltraGateAudioProcessor::TimingChange c;
            c.length = choice;
            safe->change (c);
        }
    });
}

TimingSnapshot TimingStrip::snapshot() const
{
    const auto shown = proc.getTimingDisplay();

    TimingSnapshot s;
    s.valid = shown.valid;
    s.fromClock = shown.fromClock;
    s.signatureKnown = shown.signatureKnown;
    s.numerator = shown.numerator;
    s.denominator = shown.denominator;
    s.layout = proc.currentLayout();
    s.legacyPreset = proc.isActivePresetLegacy();

    if (s.legacyPreset)
        s.presetId = proc.getActivePreset().name + "/" + proc.getActivePreset().bank;

    s.jumps = proc.getPositionJumps();
    return s;
}

juce::String TimingStrip::summaryText() const
{
    const auto shown = proc.getTimingDisplay();
    const auto layout = proc.currentLayout();

    const auto feel = decodeStepFeel (valueOf (proc, idx::stepFeel));
    const auto step = formatParameterValue (idx::stepSize, valueOf (proc, idx::stepSize))
                      + (feel == StepFeel::triplet ? "T" : (feel == StepFeel::dotted ? "." : ""));

    return signatureText (shown.numerator, shown.denominator) + kDot + tempoText (shown.tempo) + kDot + step + kDot
           + (layout.followsBar ? "AUTO " : "FREE ") + juce::String (layout.steps) + (layout.steps == 1 ? " step" : " steps");
}

juce::String TimingStrip::noteText() const
{
    if (attention.hasAttention())
    {
        auto text = attention.message();
        if (attention.othersPending() > 0)
            text << " (+" << attention.othersPending() << ")";
        return text;
    }

    if (attention.jumpNoted())
        return "The host looped or jumped: the current step plays again and a pattern chain starts over.";

    return {};
}

juce::String TimingStrip::sourceText() const
{
    const auto shown = proc.getTimingDisplay();
    const auto base = signatureText (shown.numerator, shown.denominator) + "  " + tempoText (shown.tempo);

    if (shown.fromClock)
        return "STANDALONE: " + base;

    return shown.signatureKnown || ! shown.valid ? "HOST: " + base : "HOST: no signature sent, 4/4 assumed  " + tempoText (shown.tempo);
}

juce::String TimingStrip::detailText() const
{
    const auto shown = proc.getTimingDisplay();
    const auto layout = proc.currentLayout();
    const auto size = formatParameterValue (idx::stepSize, valueOf (proc, idx::stepSize));

    juce::String text;
    if (layout.followsBar)
    {
        text = "A bar of " + signatureText (shown.numerator, shown.denominator) + " holds " + juce::String (layout.steps) + " steps of " + size
               + "; the pattern starts again at every bar line.";
        if (layout.remainder && ! layout.capped)
            text << " The rest of the bar is silent.";
        else if (layout.lastStepShortened)
            text << " The last step is cut at the bar line.";
    }
    else
    {
        text = "The pattern repeats every " + juce::String (layout.steps) + " steps of " + size + ", counted from the start of the project.";
    }

    return text + "  Steps past the length stay stored and come back with it.";
}

void TimingStrip::refresh()
{
    attention.update (snapshot());

    if (attention.takeExpandRequest())
        expandPending = true;

    if (! attention.hasAttention())
        expandPending = false;

    if (expandPending && ! isExpanded() && (! canAutoExpand || canAutoExpand()))
    {
        attentionExpanded = true;
        expandPending = false;
        applyExpanded();
    }

    for (auto* b : std::initializer_list<StateButton*> { &toggleButton, &gotItButton, &autoButton, &freeButton, &lengthMinus, &lengthButton, &lengthPlus })
        b->refresh();
    for (auto& b : sizeButtons) b.refresh();
    for (auto& b : feelButtons) b.refresh();
    for (auto& b : fitButtons)  b.refresh();

    const auto note = noteText();
    const auto summary = summaryText();
    const auto shown = proc.getTimingDisplay();
    const int step = proc.currentStep.load (std::memory_order_relaxed);
    const juce::String position = shown.bar > 0 ? "bar " + juce::String (shown.bar) + kDot + (step > 0 ? "step " + juce::String (step) : juce::String ("rest")) : juce::String();

    // the message bar of the open panel is a label, so that a screen reader reads it (and is told when it changes)
    const bool showMessage = isExpanded() && attention.hasAttention();
    if (showMessage != messageLabel.isVisible())
        messageLabel.setVisible (showMessage);
    if (showMessage != gotItButton.isVisible())
        gotItButton.setVisible (showMessage);

    if (attention.hasAttention() && note != announced)
    {
        announced = note;
        messageLabel.setText (note, juce::dontSendNotification);
        messageLabel.setTitle (note);

        if (auto* handler = messageLabel.getAccessibilityHandler())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::titleChanged);
    }
    else if (! attention.hasAttention())
    {
        announced = {};
    }

    if (summary != lastSummary || note != lastNote || position != lastPosition)
    {
        lastSummary = summary;
        lastNote = note;
        lastPosition = position;
        setDescription (note.isNotEmpty() ? summary + ". " + note : summary);
        repaint();
    }

    if (isExpanded())
        repaint();   // the readouts and the glow follow the host
}

void TimingStrip::setExpanded (bool open)
{
    userExpanded = open;

    if (! open)
    {
        attentionExpanded = false;
        expandPending = false;
        attention.acknowledge();
    }

    Settings::setTimingExpanded (open);
    applyExpanded();
    refresh();
}

bool TimingStrip::closeIfOpen()
{
    if (! isExpanded())
        return false;

    setExpanded (false);
    return true;
}

bool TimingStrip::keyPressed (const juce::KeyPress& key)
{
    return key == juce::KeyPress::escapeKey && closeIfOpen();
}

juce::Rectangle<int> TimingStrip::stripArea() const
{
    // collapsed, the whole component; open, the same place on the page as when collapsed
    return isExpanded() ? layout::timingStrip (extra).translated (-getX(), -getY()) : getLocalBounds();
}

juce::Rectangle<int> TimingStrip::bodyArea() const
{
    // the panel proper starts at the top of channel 1
    const int top = layout::kChainBands[0].y + extra - getY();
    return isExpanded() ? juce::Rectangle<int> (0, top, getWidth(), getHeight() - top) : juce::Rectangle<int>();
}

void TimingStrip::setExtra (int newExtra)
{
    if (newExtra == extra)
        return;

    extra = newExtra;
    applyExpanded();
}

bool TimingStrip::hitTest (int x, int y)
{
    // the open panel takes clicks on the line and on its body only: the step card's pattern strips beside the line stay usable
    return stripArea().contains (x, y) || bodyArea().contains (x, y);
}

void TimingStrip::applyExpanded()
{
    const bool open = isExpanded();
    const auto bounds = open ? layout::timingPanel (extra) : layout::timingStrip (extra);

    if (getBounds() != bounds)
        setBounds (bounds);

    for (auto* c : std::initializer_list<juce::Component*> { &gotItButton, &autoButton, &freeButton, &lengthMinus, &lengthButton, &lengthPlus })
        c->setVisible (open);
    for (auto& b : sizeButtons) b.setVisible (open);
    for (auto& b : feelButtons) b.setVisible (open);
    for (auto& b : fitButtons)  b.setVisible (open);

    gotItButton.setVisible (open && attention.hasAttention());
    messageLabel.setVisible (open && attention.hasAttention());
    resized();
    repaint();
}

void TimingStrip::resized()
{
    toggleButton.setBounds (stripArea().getRight() - 32, stripArea().getY() + 1, 28, kHeaderHeight - 2);

    // row 1: the mode, the step size and the feel
    constexpr int row1 = kRow1, row2 = kRow2, h = 24;
    autoButton.setBounds (54, row1, 68, h);
    freeButton.setBounds (126, row1, 68, h);

    int x = 246;
    for (auto& b : sizeButtons)
    {
        b.setBounds (x, row1, 44, h);
        x += 48;
    }

    x = 540;
    feelButtons[0].setBounds (x, row1, 82, h);
    feelButtons[1].setBounds (x + 86, row1, 72, h);
    feelButtons[2].setBounds (x + 162, row1, 72, h);

    // row 2: the length and what to do with the end of the bar
    lengthMinus.setBounds (66, row2, 26, h);
    lengthButton.setBounds (96, row2, 84, h);
    lengthPlus.setBounds (184, row2, 26, h);
    fitButtons[0].setBounds (338, row2, 92, h);
    fitButtons[1].setBounds (434, row2, 104, h);

    // the message bar
    messageLabel.setBounds (40, kMessageY, 640, 22);
    gotItButton.setBounds (kWidth - 94, kMessageY + 1, 84, 20);
}

juce::Rectangle<int> TimingStrip::groupBounds (std::initializer_list<const juce::Component*> parts) const
{
    juce::Rectangle<int> r;
    for (const auto* c : parts)
        r = r.isEmpty() ? c->getBounds() : r.getUnion (c->getBounds());
    return r.expanded (4);
}

void TimingStrip::drawGlow (juce::Graphics& g, juce::Rectangle<int> r) const
{
    const auto area = r.toFloat();
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (theme::notice.withAlpha (0.16f * static_cast<float> (4 - i)));
        g.drawRoundedRectangle (area.expanded (static_cast<float> (i)), 6.0f + static_cast<float> (i), 1.0f);
    }

    g.setColour (theme::notice);
    g.drawRoundedRectangle (area, 6.0f, theme::isHighContrast() ? 2.5f : 1.5f);
}

void TimingStrip::paint (juce::Graphics& g)
{
    using namespace ug::theme;

    const bool open = isExpanded();
    const bool attentionLook = isShowingAttention();
    const auto strip = stripArea();
    const auto outline = attentionLook ? notice : cardBorder;
    const float outlineWidth = attentionLook ? (isHighContrast() ? 3.0f : 1.6f) : 1.0f;

    // the slim line, in the step card; the open panel leaves it where it is
    {
        const auto line = strip.toFloat().reduced (1.0f);
        g.setColour (card.darker (0.1f));
        g.fillRoundedRectangle (line, 7.0f);
        g.setColour (outline);
        g.drawRoundedRectangle (line, 7.0f, outlineWidth);

        const juce::Graphics::ScopedSaveState state (g);
        g.setOrigin (strip.getPosition());

        // a badge and the reason when something needs attention (the open panel says it below), otherwise the summary and where the transport is
        const int right = toggleButton.getX() - strip.getX() - 6;
        int x = 8;

        if (attentionLook)
        {
            const auto badge = juce::Rectangle<float> (6.0f, 3.0f, 14.0f, 14.0f);
            g.setColour (notice);
            g.fillEllipse (badge);
            g.setColour (juce::Colour (0xff1a1d24));
            g.setFont (UltraGateLookAndFeel::labelFont());
            g.drawText ("!", badge.toNearestInt(), juce::Justification::centred, false);
            x = 26;
        }

        const auto font = UltraGateLookAndFeel::uiFont (10.5f, true);
        g.setFont (font);

        if (attentionLook && ! open)
        {
            g.setColour (notice);
            g.drawText (attention.hasAttention() ? attention.shortMessage() : "Loop or jump: the pattern starts over", x, 0, right - x,
                        kHeaderHeight, juce::Justification::centredLeft, true);
        }
        else
        {
            const auto summary = summaryText();
            const int used = juce::GlyphArrangement::getStringWidthInt (font, summary);
            g.setColour (accent);
            g.drawText (summary, x, 0, right - x, kHeaderHeight, juce::Justification::centredLeft, true);

            if (lastPosition.isNotEmpty() && right - x - used > 80)
            {
                g.setColour (textDim);
                g.setFont (UltraGateLookAndFeel::uiFont (10.0f));
                g.drawText (lastPosition, x + used, 0, right - x - used, kHeaderHeight, juce::Justification::centredRight, false);
            }
        }
    }

    if (! open)
        return;

    // the panel: over the top of channel 1
    const auto body = bodyArea().toFloat().reduced (1.0f);
    g.setColour (card);
    g.fillRoundedRectangle (body, 7.0f);
    g.setColour (outline);
    g.drawRoundedRectangle (body, 7.0f, outlineWidth);

    // the message bar
    if (attention.hasAttention())
    {
        const auto bar = juce::Rectangle<float> (10.0f, static_cast<float> (kMessageY - 1), static_cast<float> (kWidth) - 20.0f, 24.0f);
        g.setColour (notice.withAlpha (0.18f));
        g.fillRoundedRectangle (bar, 5.0f);
        g.setColour (notice.withAlpha (0.8f));
        g.drawRoundedRectangle (bar, 5.0f, isHighContrast() ? 2.0f : 1.0f);

        const auto badge = juce::Rectangle<float> (16.0f, static_cast<float> (kMessageY + 3), 16.0f, 16.0f);
        g.setColour (notice);
        g.fillEllipse (badge);
        g.setColour (juce::Colour (0xff1a1d24));
        g.setFont (UltraGateLookAndFeel::uiFont (12.0f, true));
        g.drawText ("!", badge.toNearestInt(), juce::Justification::centred, false);
    }

    // captions
    label (g, "MODE", 12, kRow1, 40);
    label (g, "STEP", 208, kRow1, 36);
    label (g, "FEEL", 500, kRow1, 36);
    label (g, "LENGTH", 12, kRow2, 50);
    label (g, "BAR FIT", 280, kRow2, 56);

    // the source of the timing, as a read-only readout
    const auto source = juce::Rectangle<int> (kWidth - 232, kRow2, 222, 24);
    g.setColour (cellOff);
    g.fillRoundedRectangle (source.toFloat(), 6.0f);
    g.setColour (cellOffBorder);
    g.drawRoundedRectangle (source.toFloat().reduced (0.5f), 6.0f, 1.0f);
    g.setColour (accent);
    g.setFont (UltraGateLookAndFeel::uiFont (10.5f, true));
    g.drawText (sourceText(), source.reduced (8, 0), juce::Justification::centredLeft, true);

    // "(was N)" after a host signature change
    if (attention.stepsBefore() > 0)
    {
        g.setColour (notice);
        g.setFont (UltraGateLookAndFeel::uiFont (10.0f));
        g.drawText ("(was " + juce::String (attention.stepsBefore()) + ")", lengthPlus.getRight() + 6, kRow2, 56, 24, juce::Justification::centredLeft, false);
    }

    g.setColour (textDim);
    g.setFont (UltraGateLookAndFeel::uiFont (10.0f));
    g.drawText (detailText(), 12, kDetailY, kWidth - 24, 24, juce::Justification::centredLeft, true);

    // the controls an attention is about
    const int targets = attention.targets();
    if ((targets & targetLength) != 0)
        drawGlow (g, groupBounds ({ &lengthMinus, &lengthButton, &lengthPlus }));
    if ((targets & targetStepSize) != 0)
        drawGlow (g, groupBounds ({ &sizeButtons[0], &sizeButtons[4] }));
    if ((targets & targetBarFit) != 0)
        drawGlow (g, groupBounds ({ &fitButtons[0], &fitButtons[1] }));
    if ((targets & targetSource) != 0)
        drawGlow (g, source.expanded (0));
}
} // namespace ug

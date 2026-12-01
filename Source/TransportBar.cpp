// SPDX-License-Identifier: AGPL-3.0-or-later
// Copyright (C) 2026 Jared Mathes
#include "TransportBar.h"

#include "Settings.h"
#include "UltraGateLookAndFeel.h"

namespace ug
{
namespace
{
    constexpr int kPlayWidth = 52, kTempoWidth = 94, kTapWidth = 40, kSigButtonWidth = 38, kGap = 6;

    juce::String tempoText (double bpm)
    {
        return juce::String (bpm, 1) + " BPM";
    }
}

TransportBar::TransportBar (UltraGateAudioProcessor& processor, std::function<void (const juce::String&)> showStatus)
    : proc (processor), status (std::move (showStatus))
{
    auto& clock = proc.getTransportClock();

    playButton.isLit = [&clock] { return clock.isPlaying(); };
    playButton.getText = [&clock] { return clock.isPlaying() ? juce::String ("STOP") : juce::String ("PLAY"); };
    playButton.onClick = [&clock] { clock.setPlaying (! clock.isPlaying()); };
    playButton.accessibleToggle = true;
    playButton.setDescription ("Starts and stops the Standalone's own transport. While it is stopped the gate stands open");
    playButton.setTooltip ("Start / stop the Standalone transport. Stopped, the gate stands open and the pattern waits at its start.");
    addAndMakeVisible (playButton);

    // The same tempo control as SETTINGS | TRANSPORT: a straight slider that drags by whole BPM, tenths from the keys or by typing.
    tempoSlider.setSliderStyle (juce::Slider::LinearBar);
    tempoSlider.setRange (kMinTempo, kMaxTempo, 0.1);
    tempoSlider.setDoubleClickReturnValue (false, kDefaultTempo);
    tempoSlider.setTextBoxIsEditable (true);
    tempoSlider.setWantsKeyboardFocus (true);
    tempoSlider.setMouseDragSensitivity (450);   // fewer than one BPM a pixel, so every whole BPM can be reached
    tempoSlider.step = 0.1;
    tempoSlider.fineStep = 1.0;
    tempoSlider.pageStep = 10.0;
    tempoSlider.setColour (juce::Slider::trackColourId, theme::accent.withAlpha (0.35f));
    tempoSlider.setColour (juce::Slider::backgroundColourId, theme::cellOff);
    tempoSlider.setColour (juce::Slider::textBoxTextColourId, theme::textPrimary);
    tempoSlider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    tempoSlider.textFromValueFunction = [] (double value) { return tempoText (value); };
    tempoSlider.valueFromTextFunction = [] (const juce::String& text)
    {
        return juce::jlimit (kMinTempo, kMaxTempo, text.retainCharacters ("0123456789.,").replaceCharacter (',', '.').getDoubleValue());
    };
    tempoSlider.setTitle ("Tempo");
    tempoSlider.setDescription ("The tempo of the Standalone transport in beats per minute");
    tempoSlider.setTooltip ("Tempo (20 to 400 BPM). Drag for whole BPM; the arrow keys move 0.1 (Shift: 1, Page Up / Down: 10), the mouse wheel 1 (Shift: 0.1). "
                            "Double-click to type a value (tenths are fine).");
    tempoSlider.setValue (proc.getTransportClock().getTempo(), juce::dontSendNotification);
    tempoSlider.onValueChange = [this]
    {
        proc.setClockTempo (tempoSlider.getValue(), ! tempoSlider.isMouseButtonDown());   // saved when released
        status ("Tempo " + tempoText (tempoSlider.getValue()));
    };
    tempoSlider.onDragEnd = [this] { proc.setClockTempo (tempoSlider.getValue(), true); };
    addAndMakeVisible (tempoSlider);

    tapButton.getText = [] { return juce::String ("TAP"); };
    tapButton.onClick = [this] { tap (juce::Time::getMillisecondCounterHiRes() / 1000.0); };
    tapButton.setDescription ("Tap tempo: tap at least twice to set the Standalone tempo from the time between taps");
    tapButton.setTooltip ("Tap tempo: tap in time; the tempo is the average of the last few taps.");
    addAndMakeVisible (tapButton);

    numeratorButton.getText = [this] { return juce::String (proc.getTransportClock().getNumerator()); };
    numeratorButton.onClick = [this] { showNumeratorMenu(); };
    numeratorButton.setDescription ("Time signature: beats per bar (1 to 32)");
    numeratorButton.setTooltip ("Time signature: the number of beats in a bar. Click to choose.");
    addAndMakeVisible (numeratorButton);

    denominatorButton.getText = [this] { return juce::String (proc.getTransportClock().getDenominator()); };
    denominatorButton.onClick = [this] { showDenominatorMenu(); };
    denominatorButton.setDescription ("Time signature: the note value of a beat (1, 2, 4, 8, 16 or 32)");
    denominatorButton.setTooltip ("Time signature: the note value of a beat (4 = a quarter note). Click to choose.");
    addAndMakeVisible (denominatorButton);

    updateWidgets();
}

bool TransportBar::tap (double seconds)
{
    tapTempo.setTaps (Settings::tapTaps());
    const double bpm = tapTempo.tap (seconds);
    if (bpm <= 0.0)
        return false;

    proc.setClockTempo (bpm);
    tempoSlider.setValue (proc.getTransportClock().getTempo(), juce::dontSendNotification);
    status ("Tempo " + tempoText (bpm) + " (tapped)");
    return true;
}

void TransportBar::showNumeratorMenu()
{
    juce::PopupMenu menu;
    const int current = proc.getTransportClock().getNumerator();
    for (int n = 1; n <= kMaxNumerator; ++n)
        menu.addItem (n, juce::String (n) + (n == 1 ? " beat per bar" : " beats per bar"), true, n == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&numeratorButton).withMinimumNumColumns (4),
                        [safe = juce::Component::SafePointer<TransportBar> (this)] (int choice)
    {
        if (safe != nullptr && choice > 0)
        {
            safe->proc.setClockSignature (choice, safe->proc.getTransportClock().getDenominator());
            safe->updateWidgets();
        }
    });
}

void TransportBar::showDenominatorMenu()
{
    juce::PopupMenu menu;
    const int current = proc.getTransportClock().getDenominator();
    for (int d = 1; d <= kMaxDenominator; d *= 2)
        menu.addItem (d, "1/" + juce::String (d) + " note per beat", true, d == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&denominatorButton),
                        [safe = juce::Component::SafePointer<TransportBar> (this)] (int choice)
    {
        if (safe != nullptr && choice > 0)
        {
            safe->proc.setClockSignature (safe->proc.getTransportClock().getNumerator(), choice);
            safe->updateWidgets();
        }
    });
}

void TransportBar::updateWidgets()
{
    const bool host = hostMode();
    for (auto* c : std::initializer_list<juce::Component*> { &playButton, &tempoSlider, &tapButton, &numeratorButton, &denominatorButton })
        c->setVisible (! host);

    shownHostMode = host;
    shownTiming = proc.getTimingDisplay();

    playButton.refresh();
    tapButton.refresh();
    numeratorButton.refresh();
    denominatorButton.refresh();
    repaint();
}

void TransportBar::refresh()
{
    const auto timing = proc.getTimingDisplay();
    const bool changed = hostMode() != shownHostMode
                       || timing.tempo != shownTiming.tempo || timing.numerator != shownTiming.numerator
                       || timing.denominator != shownTiming.denominator || timing.signatureKnown != shownTiming.signatureKnown;

    playButton.refresh();
    tapButton.refresh();
    numeratorButton.refresh();
    denominatorButton.refresh();

    if (! hostMode() && ! tempoSlider.isMouseButtonDown() && ! tempoSlider.hasKeyboardFocus (true))
        tempoSlider.setValue (proc.getTransportClock().getTempo(), juce::dontSendNotification);

    if (changed)
        updateWidgets();
}

void TransportBar::resized()
{
    auto area = getLocalBounds();
    playButton.setBounds (area.removeFromLeft (kPlayWidth));
    area.removeFromLeft (kGap);
    tempoSlider.setBounds (area.removeFromLeft (kTempoWidth));
    area.removeFromLeft (kGap);
    tapButton.setBounds (area.removeFromLeft (kTapWidth));
    area.removeFromLeft (kGap + 50);   // the "TIME SIG" caption
    numeratorButton.setBounds (area.removeFromLeft (kSigButtonWidth));
    area.removeFromLeft (12);          // the slash
    denominatorButton.setBounds (area.removeFromLeft (kSigButtonWidth));
}

void TransportBar::paint (juce::Graphics& g)
{
    g.setFont (UltraGateLookAndFeel::captionFont());

    if (shownHostMode)
    {
        const auto t = shownTiming;
        g.setColour (theme::textDim);
        g.drawText ("HOST", getLocalBounds().removeFromLeft (40), juce::Justification::centredLeft, false);

        g.setColour (theme::textPrimary);
        juce::String text = tempoText (t.tempo) + "     " + juce::String (t.numerator) + "/" + juce::String (t.denominator);
        if (! t.signatureKnown)
            text << "   (no time signature sent: 4/4 assumed)";
        g.drawText (text, getLocalBounds().withTrimmedLeft (44), juce::Justification::centredLeft, false);
        return;
    }

    g.setColour (theme::textDim);
    g.drawText ("TIME SIG", tapButton.getRight() + kGap, 0, 44, getHeight(), juce::Justification::centredRight, false);
    g.setColour (theme::textPrimary);
    g.drawText ("/", numeratorButton.getRight(), 0, 12, getHeight(), juce::Justification::centred, false);
}
} // namespace ug

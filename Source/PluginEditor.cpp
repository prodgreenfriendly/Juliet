#include "PluginEditor.h"

namespace
{
    const juce::Colour background { 0xff14161b };
    const juce::Colour panel { 0xff1e2129 };
    const juce::Colour accent { 0xff4fd6c4 };

    constexpr int editorWidth = 760;
    constexpr int editorHeight = 540;

    const juce::Rectangle<int> oscAPanel { 12, 56, 362, 220 };
    const juce::Rectangle<int> oscBPanel { 386, 56, 362, 220 };
    const juce::Rectangle<int> envPanel { 12, 288, 544, 140 };
    const juce::Rectangle<int> masterPanel { 568, 288, 180, 140 };
}

JulietAudioProcessorEditor::JulietAudioProcessorEditor (JulietAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      keyboard (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    lookAndFeel.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lookAndFeel.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    lookAndFeel.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setLookAndFeel (&lookAndFeel);

    addKnob ("osc1_pos", "Morph");
    addKnob ("osc1_oct", "Octave");
    addKnob ("osc1_semi", "Semi");
    addKnob ("osc1_level", "Level");
    addKnob ("osc2_pos", "Morph");
    addKnob ("osc2_oct", "Octave");
    addKnob ("osc2_semi", "Semi");
    addKnob ("osc2_level", "Level");
    addKnob ("amp_attack", "Attack");
    addKnob ("amp_decay", "Decay");
    addKnob ("amp_sustain", "Sustain");
    addKnob ("amp_release", "Release");
    addKnob ("master_gain", "Master dB");

    keyboard.setLowestVisibleKey (36);
    addAndMakeVisible (keyboard);

    setSize (editorWidth, editorHeight);
    startTimerHz (30);
}

JulietAudioProcessorEditor::~JulietAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void JulietAudioProcessorEditor::addKnob (const juce::String& paramID, const juce::String& text)
{
    auto* knob = knobs.add (new Knob());

    knob->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
    addAndMakeVisible (knob->slider);

    knob->label.setText (text, juce::dontSendNotification);
    knob->label.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (knob->label);

    knob->attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.getState(), paramID, knob->slider);

    knob->slider.setNumDecimalPlacesToDisplay (2);
    knob->slider.updateText();
}

void JulietAudioProcessorEditor::resized()
{
    auto place = [this] (int first, int count, juce::Rectangle<int> area)
    {
        const int width = area.getWidth() / count;

        for (int i = first; i < first + count; ++i)
        {
            auto cell = area.removeFromLeft (width);
            knobs[i]->label.setBounds (cell.removeFromTop (18));
            knobs[i]->slider.setBounds (cell);
        }
    };

    place (0, 4, oscAPanel.withTrimmedTop (118).reduced (6, 4));
    place (4, 4, oscBPanel.withTrimmedTop (118).reduced (6, 4));
    place (8, 4, envPanel.withTrimmedTop (28).reduced (6, 4));
    place (12, 1, masterPanel.withTrimmedTop (28).reduced (6, 4));

    keyboard.setBounds (12, 440, editorWidth - 24, 88);
}

void JulietAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);

    g.setColour (accent);
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.drawText ("JULIET", 16, 12, 200, 32, juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));

    auto drawPanel = [&g] (juce::Rectangle<int> area, const juce::String& title)
    {
        g.setColour (panel);
        g.fillRoundedRectangle (area.toFloat(), 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.8f));
        g.drawText (title, area.reduced (10, 6).removeFromTop (18), juce::Justification::centredLeft);
    };

    drawPanel (oscAPanel, "OSC A");
    drawPanel (oscBPanel, "OSC B");
    drawPanel (envPanel, "AMP ENVELOPE");
    drawPanel (masterPanel, "MASTER");

    drawWaveform (g, oscAPanel.withTrimmedTop (30).withHeight (80).reduced (10, 0).toFloat(), shownPosition1);
    drawWaveform (g, oscBPanel.withTrimmedTop (30).withHeight (80).reduced (10, 0).toFloat(), shownPosition2);
}

void JulietAudioProcessorEditor::drawWaveform (juce::Graphics& g, juce::Rectangle<float> area, float position) const
{
    g.setColour (background);
    g.fillRoundedRectangle (area, 4.0f);

    const auto inner = area.reduced (6.0f);
    const int points = juce::jmax (2, (int) inner.getWidth());
    juce::Path path;

    for (int i = 0; i < points; ++i)
    {
        const double phase = (double) i / points;
        const float sample = processor.getWavetable().getSample (phase, position, 3);
        const float x = inner.getX() + (float) i;
        const float y = inner.getCentreY() - sample * inner.getHeight() * 0.48f;

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    g.setColour (accent);
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

void JulietAudioProcessorEditor::timerCallback()
{
    const float p1 = processor.getState().getRawParameterValue ("osc1_pos")->load();
    const float p2 = processor.getState().getRawParameterValue ("osc2_pos")->load();

    if (! juce::approximatelyEqual (p1, shownPosition1) || ! juce::approximatelyEqual (p2, shownPosition2))
    {
        shownPosition1 = p1;
        shownPosition2 = p2;
        repaint();
    }
}

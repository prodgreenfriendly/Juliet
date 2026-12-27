#pragma once

#include "PluginProcessor.h"

/** Interfaz provisional de la Fase 1: knobs básicos, visor de onda y teclado. */
class JulietAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit JulietAudioProcessorEditor (JulietAudioProcessor&);
    ~JulietAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    void timerCallback() override;
    void addKnob (const juce::String& paramID, const juce::String& text);
    void drawWaveform (juce::Graphics&, juce::Rectangle<float> area, float position) const;

    JulietAudioProcessor& processor;
    juce::LookAndFeel_V4 lookAndFeel;
    juce::OwnedArray<Knob> knobs;
    juce::MidiKeyboardComponent keyboard;
    float shownPosition1 = -1.0f, shownPosition2 = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JulietAudioProcessorEditor)
};

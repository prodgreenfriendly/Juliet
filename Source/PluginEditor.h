#pragma once
#include "PluginProcessor.h"

class Page;
class WaveEditor;

/** Barra de presets, pestañas (sintetizador, filtro, modulación, efectos, wavetable) y teclado. */
class JulietAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::ChangeListener
{
public:
    explicit JulietAudioProcessorEditor (JulietAudioProcessor&);
    ~JulietAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void refreshPresetList();
    void step (int delta);
    void chooseFile (bool saving);

    JulietAudioProcessor& processor;
    juce::LookAndFeel_V4 lookAndFeel;
    juce::ComboBox categoryBox, presetBox;
    juce::TextButton previous { "<" }, next { ">" }, save { "Guardar" }, load { "Cargar" };
    juce::OwnedArray<Page> pages;
    std::unique_ptr<WaveEditor> waveEditor;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JulietAudioProcessorEditor)
};

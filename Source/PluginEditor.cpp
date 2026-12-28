#include "PluginEditor.h"

using namespace juliet;

namespace
{
const juce::Colour background { 0xff14161b }, panel { 0xff1e2129 }, accent { 0xff4fd6c4 };

void drawWave (juce::Graphics& g, juce::Rectangle<float> area, const Wavetable::Frames& frames, float position)
{
    g.setColour (background);
    g.fillRoundedRectangle (area, 4.0f);

    const auto inner = area.reduced (6.0f);
    const float framePos = position * (Wavetable::numFrames - 1);
    const int a = juce::jmin ((int) framePos, Wavetable::numFrames - 2);
    const float mix = framePos - (float) a;
    juce::Path path;

    for (int i = 0; i < Wavetable::numPoints; ++i)
    {
        const float s = frames[(size_t) a][(size_t) i] * (1.0f - mix) + frames[(size_t) a + 1][(size_t) i] * mix;
        const float x = inner.getX() + inner.getWidth() * (float) i / (Wavetable::numPoints - 1);
        const float y = inner.getCentreY() - s * inner.getHeight() * 0.48f;

        if (i == 0) path.startNewSubPath (x, y);
        else        path.lineTo (x, y);
    }

    g.setColour (accent);
    g.strokePath (path, juce::PathStrokeType (1.8f));
}

/** Knob que con clic derecho abre el menú del host (en FL Studio: crear clip de automatización). */
struct HostSlider : juce::Slider
{
    juce::RangedAudioParameter* param = nullptr;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
                if (auto* context = editor->getHostContext())
                    if (auto menu = context->getContextMenuForParameter (param))
                        menu->showNativeMenu (editor->getMouseXYRelative());
            return;
        }

        juce::Slider::mouseDown (e);
    }
};

struct Control : juce::Component
{
    Control (JulietAudioProcessor& p, int index)
    {
        const auto& def = paramDefs[(size_t) index];
        auto& state = p.getState();
        const juce::String choices (def.choices);
        auto* param = state.getParameter (def.id);

        // Quita el prefijo de sección ("A Level" -> "Level").
        juce::String text (def.name);
        for (const auto* prefix : { "A ", "B ", "Sub ", "Noise ", "Amp ", "Env 2 ", "LFO 1 ", "LFO 2 ",
                                    "Mod 1 ", "Mod 2 ", "Mod 3 ", "Mod 4 ", "Arp ", "Delay ", "Chorus ", "Reverb " })
            if (text.startsWith (prefix))
            {
                text = text.substring ((int) juce::String (prefix).length());
                break;
            }

        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (label);

        if (choices.isNotEmpty() && choices != "int")
        {
            box.addItemList (juce::StringArray::fromTokens (choices, "|", ""), 1);
            addAndMakeVisible (box);
            boxLink = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, def.id, box);
            return;
        }

        slider.param = param;
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
        addAndMakeVisible (slider);
        sliderLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, def.id, slider);
        slider.textFromValueFunction = [integer = choices == "int"] (double v)
        {
            return integer ? juce::String (juce::roundToInt (v)) : juce::String (v, std::abs (v) >= 100.0 ? 0 : std::abs (v) > 0.0 && std::abs (v) < 0.1 ? 3 : 2);
        };
        slider.setDoubleClickReturnValue (true, def.def);
        slider.updateText();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        label.setBounds (area.removeFromTop (16));
        slider.setBounds (area);
        box.setBounds (area.withSizeKeepingCentre (area.getWidth() - 8, 26));
    }

    juce::Label label;
    HostSlider slider;
    juce::ComboBox box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderLink;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> boxLink;
};
} // namespace

/** Pestaña formada por secciones con título y una rejilla de controles. */
class Page : public juce::Component,
             private juce::Timer
{
public:
    explicit Page (JulietAudioProcessor& p) : processor (p) { startTimerHz (15); }

    void add (const juce::String& title, juce::Rectangle<int> area, std::initializer_list<int> params,
              int columns, int scopeOsc = -1)
    {
        sections.push_back ({ title, area, scopeOsc });
        const auto grid = area.reduced (6).withTrimmedTop (20);
        const int rows = ((int) params.size() + (scopeOsc >= 0 ? 1 : 0) + columns - 1) / columns;
        const int w = grid.getWidth() / columns, h = juce::jmin (100, grid.getHeight() / rows);
        int i = 0;

        for (int index : params)
        {
            auto* control = controls.add (new Control (processor, index));
            control->setBounds (grid.getX() + (i % columns) * w, grid.getY() + (i / columns) * h, w, h);
            addAndMakeVisible (control);
            ++i;
        }

        if (scopeOsc >= 0)
            sections.back().scope = { grid.getX() + (i % columns) * w, grid.getY() + (i / columns) * h, w, h };
    }

    void paint (juce::Graphics& g) override
    {
        for (const auto& s : sections)
        {
            g.setColour (panel);
            g.fillRoundedRectangle (s.area.reduced (3).toFloat(), 8.0f);
            g.setColour (accent);
            g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
            g.drawText (s.title, s.area.reduced (12, 8).removeFromTop (18), juce::Justification::centredLeft);

            if (s.osc >= 0)
            {
                const auto id = s.osc == 0 ? osc1_pos : osc2_pos;
                drawWave (g, s.scope.reduced (4).toFloat(), processor.getFrames (s.osc),
                          processor.getState().getRawParameterValue (paramDefs[(size_t) id].id)->load());
            }
        }
    }

private:
    void timerCallback() override
    {
        for (const auto& s : sections)
            if (s.osc >= 0 && isShowing())
                repaint (s.scope);
    }

    struct Section { juce::String title; juce::Rectangle<int> area; int osc; juce::Rectangle<int> scope {}; };

    JulietAudioProcessor& processor;
    std::vector<Section> sections;
    juce::OwnedArray<Control> controls;
};

/** Dibuja con el ratón cualquiera de los 4 frames de cada oscilador. */
class WaveEditor : public juce::Component
{
public:
    explicit WaveEditor (JulietAudioProcessor& p) : processor (p)
    {
        oscBox.addItemList ({ "Oscilador A", "Oscilador B" }, 1);
        frameBox.addItemList ({ "Frame 1 (Morph 0.00)", "Frame 2 (Morph 0.33)",
                                "Frame 3 (Morph 0.66)", "Frame 4 (Morph 1.00)" }, 1);

        for (auto* box : { &oscBox, &frameBox })
        {
            box->setSelectedId (1, juce::dontSendNotification);
            box->onChange = [this] { repaint(); };
            addAndMakeVisible (box);
        }

        const juce::StringArray names { "Seno", "Triangulo", "Sierra", "Cuadrada", "Suavizar", "Normalizar", "WAV..." };

        for (int i = 0; i < names.size(); ++i)
        {
            auto* button = buttons.add (new juce::TextButton (names[i]));
            button->onClick = [this, i] { apply (i); };
            addAndMakeVisible (button);
        }
    }

    void resized() override
    {
        oscBox.setBounds (10, 10, 150, 28);
        frameBox.setBounds (170, 10, 190, 28);

        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (368 + i * 75, 10, 71, 28);
    }

    void paint (juce::Graphics& g) override
    {
        const auto frames = processor.getFrames (osc());
        const float position = (float) frame() / (Wavetable::numFrames - 1);
        drawWave (g, canvas().toFloat(), frames, position);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawText ("Arrastra para dibujar. Mueve Morph para recorrer los 4 frames.",
                    0, getHeight() - 24, getWidth(), 20, juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent& e) override { lastPoint = -1; draw (e); }
    void mouseDrag (const juce::MouseEvent& e) override { draw (e); }

private:
    int osc() const   { return oscBox.getSelectedId() - 1; }
    int frame() const { return frameBox.getSelectedId() - 1; }
    juce::Rectangle<int> canvas() const { return getLocalBounds().reduced (10).withTrimmedTop (40).withTrimmedBottom (20); }

    void draw (const juce::MouseEvent& e)
    {
        const auto inner = canvas().reduced (6).toFloat();
        const int point = juce::jlimit (0, Wavetable::numPoints - 1,
                                        (int) ((e.position.x - inner.getX()) / inner.getWidth() * Wavetable::numPoints));
        const float value = juce::jlimit (-1.0f, 1.0f, (inner.getCentreY() - e.position.y) / (inner.getHeight() * 0.48f));
        auto frames = processor.getFrames (osc());
        auto& data = frames[(size_t) frame()];
        const int from = lastPoint < 0 ? point : lastPoint;
        const float fromValue = lastPoint < 0 ? value : lastValue;

        // Une con el punto anterior para no dejar huecos al arrastrar rápido.
        for (int i = juce::jmin (from, point); i <= juce::jmax (from, point); ++i)
            data[(size_t) i] = point == from ? value
                                             : fromValue + (value - fromValue) * (float) (i - from) / (float) (point - from);

        lastPoint = point;
        lastValue = value;
        processor.setFrames (osc(), frames);
        repaint();
    }

    void apply (int action)
    {
        if (action == 6)
        {
            chooser = std::make_unique<juce::FileChooser> ("Importar wavetable (WAV de Serum)", juce::File(), "*.wav");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                  [this, target = osc()] (const juce::FileChooser& fc)
            {
                if (fc.getResult().existsAsFile())
                    processor.importWavetable (target, fc.getResult());
                repaint();
            });
            return;
        }

        auto frames = processor.getFrames (osc());
        auto& data = frames[(size_t) frame()];
        const auto old = data;
        constexpr int n = Wavetable::numPoints;
        float peak = 0.0f;

        for (auto s : old)
            peak = juce::jmax (peak, std::abs (s));

        for (int i = 0; i < n; ++i)
        {
            if (action < 4)
                data[(size_t) i] = Wavetable::shapeSample (action, (float) i / n);
            else if (action == 4)
            {
                float sum = 0.0f;
                for (int k = -6; k <= 6; ++k)
                    sum += old[(size_t) ((i + k + n) % n)];
                data[(size_t) i] = sum / 13.0f;
            }
            else if (peak > 0.001f)
                data[(size_t) i] = old[(size_t) i] / peak;
        }

        processor.setFrames (osc(), frames);
        repaint();
    }

    JulietAudioProcessor& processor;
    juce::ComboBox oscBox, frameBox;
    juce::OwnedArray<juce::TextButton> buttons;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastPoint = -1;
    float lastValue = 0.0f;
};

JulietAudioProcessorEditor::JulietAudioProcessorEditor (JulietAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      waveEditor (std::make_unique<WaveEditor> (p)),
      keyboard (p.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    lookAndFeel.setColour (juce::Slider::rotarySliderFillColourId, accent);
    lookAndFeel.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    lookAndFeel.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setLookAndFeel (&lookAndFeel);

    auto* synth = pages.add (new Page (p));
    synth->add ("OSC A", { 0, 0, 450, 270 }, { osc1_pos, osc1_level, osc1_oct, osc1_semi, osc1_uni, osc1_detune, osc1_pan }, 4, 0);
    synth->add ("OSC B", { 450, 0, 450, 270 }, { osc2_pos, osc2_level, osc2_oct, osc2_semi, osc2_uni, osc2_detune, osc2_pan }, 4, 1);
    synth->add ("SUB", { 0, 270, 250, 150 }, { sub_wave, sub_level }, 2);
    synth->add ("NOISE / TRANSIENT", { 250, 270, 250, 150 }, { noise_level, noise_decay }, 2);
    synth->add ("FM", { 500, 270, 200, 150 }, { fm_amount }, 1);
    synth->add ("MASTER", { 700, 270, 200, 150 }, { master_gain }, 1);

    auto* filter = pages.add (new Page (p));
    filter->add ("FILTER", { 0, 0, 900, 150 }, { filt_type, filt_cutoff, filt_res, filt_drive }, 4);
    filter->add ("AMP ENVELOPE", { 0, 150, 450, 150 }, { amp_attack, amp_decay, amp_sustain, amp_release }, 4);
    filter->add ("ENVELOPE 2 (MODULACION)", { 450, 150, 450, 150 }, { mod_attack, mod_decay, mod_sustain, mod_release }, 4);

    auto* mod = pages.add (new Page (p));
    mod->add ("MOD 1", { 0, 0, 450, 130 }, { m1_src, m1_dst, m1_amt }, 3);
    mod->add ("MOD 2", { 450, 0, 450, 130 }, { m2_src, m2_dst, m2_amt }, 3);
    mod->add ("MOD 3", { 0, 130, 450, 130 }, { m3_src, m3_dst, m3_amt }, 3);
    mod->add ("MOD 4", { 450, 130, 450, 130 }, { m4_src, m4_dst, m4_amt }, 3);
    mod->add ("LFO 1", { 0, 260, 450, 150 }, { lfo1_rate, lfo1_sync, lfo1_shape }, 3);
    mod->add ("LFO 2", { 450, 260, 450, 150 }, { lfo2_rate, lfo2_sync, lfo2_shape }, 3);

    auto* fx = pages.add (new Page (p));
    fx->add ("DISTORTION", { 0, 0, 300, 150 }, { dist_amount }, 1);
    fx->add ("CHORUS", { 300, 0, 300, 150 }, { chorus_mix }, 1);
    fx->add ("REVERB", { 600, 0, 300, 150 }, { reverb_size, reverb_mix }, 2);
    fx->add ("DELAY", { 0, 150, 900, 150 }, { delay_sync, delay_time, delay_fb, delay_mix }, 4);

    auto* arpPage = pages.add (new Page (p));
    arpPage->add ("ARPEGIADOR (sigue el tempo de FL)", { 0, 0, 900, 160 }, { arp_mode, arp_rate, arp_pattern, arp_oct, arp_gate }, 5);

    const juce::StringArray titles { "SINTE", "FILTRO Y ENV", "MODULACION", "EFECTOS", "ARP" };

    for (int i = 0; i < titles.size(); ++i)
        tabs.addTab (titles[i], background, pages[i], false);

    tabs.addTab ("WAVETABLE", background, waveEditor.get(), false);
    addAndMakeVisible (tabs);

    categoryBox.addItemList (categories, 1);
    categoryBox.onChange = [this] { refreshPresetList(); };
    presetBox.setTextWhenNothingSelected ("Elige un preset");
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            processor.loadPreset (categoryBox.getText(), presetBox.getText());
    };
    previous.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    save.onClick = [this] { chooseFile (true); };
    load.onClick = [this] { chooseFile (false); };

    for (auto* c : std::initializer_list<juce::Component*> { &categoryBox, &presetBox, &previous, &next, &save, &load, &keyboard })
        addAndMakeVisible (c);

    keyboard.setLowestVisibleKey (36);
    processor.addChangeListener (this);
    changeListenerCallback (nullptr);
    setSize (900, 600);
}

JulietAudioProcessorEditor::~JulietAudioProcessorEditor()
{
    processor.removeChangeListener (this);
    tabs.clearTabs();
    setLookAndFeel (nullptr);
}

void JulietAudioProcessorEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (const auto notes = processor.takeImportNotes(); notes.isNotEmpty())
        juce::NativeMessageBox::showAsync (juce::MessageBoxOptions().withTitle ("Juliet").withMessage (notes)
                                               .withButton ("Vale").withAssociatedComponent (this), nullptr);

    categoryBox.setText (processor.currentCategory(), juce::dontSendNotification);
    refreshPresetList();
    repaint();
    waveEditor->repaint();
}

void JulietAudioProcessorEditor::refreshPresetList()
{
    const auto names = processor.presetNames (categoryBox.getText());
    presetBox.clear (juce::dontSendNotification);
    presetBox.addItemList (names, 1);

    if (categoryBox.getText() == processor.currentCategory())
        presetBox.setSelectedId (names.indexOf (processor.currentPreset()) + 1, juce::dontSendNotification);
}

void JulietAudioProcessorEditor::step (int delta)
{
    const int count = presetBox.getNumItems();

    if (count > 0)
    {
        const int current = presetBox.getSelectedItemIndex();
        presetBox.setSelectedItemIndex (current < 0 ? 0 : (current + delta + count) % count);
    }
}

void JulietAudioProcessorEditor::chooseFile (bool saving)
{
    const auto folder = JulietAudioProcessor::presetFolder().getChildFile (categoryBox.getText());
    folder.createDirectory();
    chooser = std::make_unique<juce::FileChooser> (saving ? "Guardar preset" : "Cargar preset",
                                                   saving ? folder.getChildFile ("Mi preset.juliet") : folder,
                                                   saving ? "*.juliet" : "*.juliet;*.vital");
    const int mode = juce::FileBrowserComponent::canSelectFiles
                        | (saving ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                                  : juce::FileBrowserComponent::openMode);

    chooser->launchAsync (mode, [safe = juce::Component::SafePointer<JulietAudioProcessorEditor> (this), saving]
                                 (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();

        if (safe == nullptr || file == juce::File())
            return;

        if (! (saving ? safe->processor.savePresetFile (file.withFileExtension ("juliet"))
                      : safe->processor.loadPresetFile (file)))
            juce::NativeMessageBox::showAsync (juce::MessageBoxOptions()
                                                   .withTitle ("Juliet")
                                                   .withMessage ("No se ha podido abrir o guardar el preset.")
                                                   .withButton ("Vale")
                                                   .withAssociatedComponent (safe.getComponent()), nullptr);
    });
}

void JulietAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (background);
    g.setColour (accent);
    g.setFont (juce::Font (juce::FontOptions (26.0f, juce::Font::bold)));
    g.drawText ("JULIET", 14, 8, 120, 36, juce::Justification::centredLeft);
}

void JulietAudioProcessorEditor::resized()
{
    categoryBox.setBounds (140, 12, 160, 28);
    previous.setBounds (310, 12, 32, 28);
    presetBox.setBounds (346, 12, 270, 28);
    next.setBounds (620, 12, 32, 28);
    save.setBounds (690, 12, 95, 28);
    load.setBounds (791, 12, 95, 28);
    tabs.setBounds (0, 52, 900, 458);
    keyboard.setBounds (8, 514, 884, 80);
}

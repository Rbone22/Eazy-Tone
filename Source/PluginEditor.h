#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "EazyLookAndFeel.h"

/** Cuatro puntos de color para elegir el tema (compartido con Eazy Keys). */
class ThemeSelector : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onChange;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    int indexAt (juce::Point<float>) const;
    juce::Rectangle<float> dot (int index) const;
    int hover = -1;
};

/** Perilla grande de anillo (RETUNE, HUMANIZE y MIX): degradado de color, valor y estado en el centro. */
class RingKnob : public juce::Slider
{
public:
    explicit RingKnob (int mode);   // 0 = RETUNE, 1 = HUMANIZE, 2 = MIX
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { hover = true; Slider::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { hover = false; Slider::mouseExit (e); repaint(); }
    float pulse = 0.0f;   // brillo animado (lo pone el panel)

private:
    int mode;
    bool hover = false;
};

/** Contenido de la interfaz a tamaño base (720x440); el editor lo escala. */
class EazyTunePanel : public juce::Component, private juce::Timer
{
public:
    explicit EazyTunePanel (EazyTuneProcessor&);
    ~EazyTunePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 720, baseHeight = 530;
    /** Avanza la animación un fotograma (lo usa la herramienta de vídeo de demostración). */
    void tick() { timerCallback(); }

private:
    void timerCallback() override;
    void updateButtons();

    void drawBody (juce::Graphics&);
    void drawHero (juce::Graphics&, juce::Rectangle<float>);
    void drawOrb (juce::Graphics&, juce::Point<float> centre, float radius);
    void drawTrail (juce::Graphics&, juce::Rectangle<float>);
    void drawSourceBar (juce::Graphics&, juce::Rectangle<float>);
    void drawKnobRow (juce::Graphics&, juce::Rectangle<float>);
    void showPresetMenu();
    void showVoiceMenu();
    void drawSidePanel (juce::Graphics&, juce::Rectangle<float>);
    void drawSideBackground (juce::Graphics&, juce::Rectangle<float>);
    void drawPiano (juce::Graphics&, juce::Rectangle<float>);
    static void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, const juce::Font&,
                          juce::Justification = juce::Justification::centred);

    EazyTuneProcessor& processor;
    EazyLookAndFeel lnf;

    RingKnob retuneKnob { 0 }, humanizeKnob { 1 }, mixKnob { 2 };
    juce::ToggleButton activeButton;
    juce::TextButton prevKey { "<" }, nextKey { ">" }, majorButton { "MAJ" }, minorButton { "MIN" }, chromButton { "CHR" };
    juce::TextButton linkButton { "LINK A" }, prevPreset { "<" }, nextPreset { ">" }, presetButton { "PRESET" },
                     prevVoice { "<" }, nextVoice { ">" }, voiceButton { "Alto/Tenor" };
    ThemeSelector themeSelector;
    juce::TextButton lowLatButton { "LOW LATENCY" };

    juce::AudioProcessorValueTreeState::SliderAttachment retuneAttachment, humanizeAttachment, mixAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment activeAttachment;

    EazyTuneProcessor::KeyState keyState;
    PitchCorrector::Meter meter;
    std::vector<float> histIn, histOut;
    float shownIn = -1.0f, shownOut = -1.0f, shownTarget = -1.0f;
    float graphCentre = 60.0f;
    // Piano animado: notas de la escala (fundido al cambiar), brillo de la nota cantada y desplazamiento
    std::array<float, 12> scaleLevel {}, tonicLevel {};
    std::array<float, 128> keyGlow {};
    float pianoStart = 48.0f;
    // Mapa de calor: cuánto tiempo has cantado cada nota (se enfría poco a poco)
    std::array<float, 128> heat {};
    // Orbe: nivel de voz suavizado, fase de animación, giro de las partículas, "en el tono" (0..1)
    float level = 0.0f, time = 0.0f, spin = 0.0f, inTune = 0.0f, voicedAmt = 0.0f;
    int frame = 0;
    juce::Image bgCache, heroBg, heroCache;
    int bgTheme = -1, heroTheme = -1, heroFrame = -100;
    float bgScale = 0.0f, heroScale = 0.0f;
    juce::String lastStateKey;

    const juce::Rectangle<float> body     { 0.0f, 0.0f, 720.0f, 530.0f };
    const juce::Rectangle<float> side     { 544.0f, 0.0f, 176.0f, 530.0f };
    const juce::Rectangle<float> sourceBar{ 30.0f, 16.0f, 496.0f, 30.0f };
    const juce::Rectangle<float> hero     { 30.0f, 58.0f, 496.0f, 236.0f };
    const juce::Rectangle<float> knobRow  { 30.0f, 306.0f, 496.0f, 116.0f };
    const juce::Rectangle<float> pianoC   { 30.0f, 432.0f, 496.0f, 84.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyTunePanel)
};

class EazyTuneEditor : public juce::AudioProcessorEditor
{
public:
    explicit EazyTuneEditor (EazyTuneProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (theme().bodyBottom); }

private:
    EazyTunePanel panel;
    EazyTrial::Overlay trialOverlay;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyTuneEditor)
};

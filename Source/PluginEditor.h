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

/** Perilla grande de MIX: anillo con degradado ORIGINAL -> AFINADA y el porcentaje en el centro. */
class MixKnob : public juce::Slider
{
public:
    MixKnob();
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent& e) override { hover = true; Slider::mouseEnter (e); repaint(); }
    void mouseExit (const juce::MouseEvent& e) override { hover = false; Slider::mouseExit (e); repaint(); }

private:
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

private:
    void timerCallback() override;
    void updateButtons();

    void drawBody (juce::Graphics&);
    void drawScreen (juce::Graphics&, juce::Rectangle<float>);
    void drawNoteHalf (juce::Graphics&, juce::Rectangle<float>);
    void drawGraphHalf (juce::Graphics&, juce::Rectangle<float>);
    void drawSourceBar (juce::Graphics&, juce::Rectangle<float>);
    void drawKeyCard (juce::Graphics&, juce::Rectangle<float>);
    void drawTuneCard (juce::Graphics&, juce::Rectangle<float>);
    void showPresetMenu();
    void showVoiceMenu();
    void drawSidePanel (juce::Graphics&, juce::Rectangle<float>);
    void drawMiniKeyboard (juce::Graphics&, juce::Rectangle<float>);
    void drawPiano (juce::Graphics&, juce::Rectangle<float>);
    static void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, const juce::Font&,
                          juce::Justification = juce::Justification::centred);

    EazyTuneProcessor& processor;
    EazyLookAndFeel lnf;

    juce::Slider retuneKnob, humanizeKnob;
    MixKnob mixKnob;
    juce::ToggleButton activeButton;
    juce::TextButton prevKey { "<" }, nextKey { ">" }, majorButton { "MAJOR" }, minorButton { "MINOR" }, chromButton { "CHROM" };
    juce::TextButton linkButton { "LINK A" }, prevPreset { "<" }, nextPreset { ">" }, presetButton { "PRESET" },
                     prevVoice { "<" }, nextVoice { ">" }, voiceButton { "Alto/Tenor" };
    ThemeSelector themeSelector;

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
    int frame = 0;

    const juce::Rectangle<float> body     { 0.0f, 0.0f, 720.0f, 530.0f };
    const juce::Rectangle<float> side     { 544.0f, 0.0f, 176.0f, 530.0f };
    const juce::Rectangle<float> screen   { 38.0f, 28.0f, 482.0f, 170.0f };
    const juce::Rectangle<float> sourceBar{ 38.0f, 214.0f, 482.0f, 30.0f };
    const juce::Rectangle<float> keyC     { 38.0f, 258.0f, 160.0f, 156.0f };
    const juce::Rectangle<float> tuneC    { 210.0f, 258.0f, 310.0f, 156.0f };
    const juce::Rectangle<float> pianoC   { 38.0f, 428.0f, 482.0f, 84.0f };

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
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyTuneEditor)
};

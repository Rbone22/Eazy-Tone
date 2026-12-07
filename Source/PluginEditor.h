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

/** Contenido de la interfaz a tamaño base (720x440); el editor lo escala. */
class EazyTunePanel : public juce::Component, private juce::Timer
{
public:
    explicit EazyTunePanel (EazyTuneProcessor&);
    ~EazyTunePanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 720, baseHeight = 440;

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
    void drawOutputCard (juce::Graphics&, juce::Rectangle<float>);
    void drawSidePanel (juce::Graphics&, juce::Rectangle<float>);
    void drawMiniKeyboard (juce::Graphics&, juce::Rectangle<float>);
    static void drawText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Colour, const juce::Font&,
                          juce::Justification = juce::Justification::centred);

    EazyTuneProcessor& processor;
    EazyLookAndFeel lnf;

    juce::Slider retuneKnob, mixKnob;
    juce::ToggleButton activeButton;
    juce::TextButton prevKey { "<" }, nextKey { ">" }, majorButton { "MAJOR" }, minorButton { "MINOR" }, chromButton { "CHROM" };
    juce::TextButton linkButton { "LINK A" };
    ThemeSelector themeSelector;

    juce::AudioProcessorValueTreeState::SliderAttachment retuneAttachment, mixAttachment;
    juce::AudioProcessorValueTreeState::ButtonAttachment activeAttachment;

    EazyTuneProcessor::KeyState keyState;
    PitchCorrector::Meter meter;
    std::vector<float> histIn, histOut;
    float shownIn = -1.0f, shownOut = -1.0f, shownTarget = -1.0f;
    float graphCentre = 60.0f;
    int frame = 0;

    const juce::Rectangle<float> body     { 0.0f, 0.0f, 720.0f, 440.0f };
    const juce::Rectangle<float> side     { 544.0f, 0.0f, 176.0f, 440.0f };
    const juce::Rectangle<float> screen   { 38.0f, 28.0f, 482.0f, 170.0f };
    const juce::Rectangle<float> sourceBar{ 38.0f, 214.0f, 482.0f, 30.0f };
    const juce::Rectangle<float> keyC     { 38.0f, 258.0f, 160.0f, 156.0f };
    const juce::Rectangle<float> tuneC    { 210.0f, 258.0f, 178.0f, 156.0f };
    const juce::Rectangle<float> outC     { 400.0f, 258.0f, 120.0f, 156.0f };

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

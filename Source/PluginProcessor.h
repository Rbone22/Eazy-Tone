#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PitchCorrector.h"
#include "EazyLink.h"
#include "EazyTrial.h"

class EazyTuneProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    EazyTuneProcessor();
    ~EazyTuneProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Presets de estilo de voz (también accesibles como "programas" desde el DAW)
    struct Preset { const char* name; const char* description; float retune, humanize, mix; };
    static const std::vector<Preset>& getPresets();
    void applyPreset (int index);
    /** Preset elegido (-1 = ninguno) y si los controles siguen igual que en el preset. */
    int getPresetIndex() const noexcept { return presetIndex.load(); }
    bool isPresetModified() const;

    int getNumPrograms() override { return (int) getPresets().size(); }
    int getCurrentProgram() override { return juce::jmax (0, presetIndex.load()); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override
    {
        return juce::isPositiveAndBelow (index, (int) getPresets().size()) ? juce::String (getPresets()[(size_t) index].name) : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    enum class LinkStatus { off, waiting, linked };

    struct KeyState
    {
        int tonic = 0;
        int scale = 0;            // 0 = mayor, 1 = menor, 2 = cromática
        bool linked = false;
        LinkStatus status = LinkStatus::off;
        int channel = 0;          // 0 = off, 1..4 = A..D
        float referenceHz = 440.0f;
        float linkedBpm = 0.0f;
    };

    KeyState getKeyState() const;
    PitchCorrector::Meter getMeter() const noexcept { return corrector.getMeter(); }
    int getHistory (float* in, float* out, int n) const { return corrector.getHistory (in, out, n); }
    double getLatencyMs() const noexcept { return corrector.getLatencyMs(); }
    /** Pico reciente de la entrada (0..1), para animar la interfaz. */
    float getInputLevel() const noexcept { return inputLevel.load(); }

    static std::array<bool, 12> scaleMask (int tonic, int scale);

private:
    void timerCallback() override;   // lee el enlace con Eazy Keys

    PitchCorrector corrector;
    EazyLink::Connection link;
    bool trialLocked = false;

    std::atomic<int> linkedTonic { 0 }, linkedMinor { 0 };
    std::atomic<float> linkedTuning { 0.0f }, linkedBpm { 0.0f };
    std::atomic<int> linkStatus { 0 };

    std::atomic<float>* activeParam = nullptr;
    std::atomic<float>* retuneParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* humanizeParam = nullptr;
    std::atomic<float>* voiceParam = nullptr;
    std::atomic<float>* lowLatParam = nullptr;
    std::atomic<int> presetIndex { 1 };
    std::atomic<float>* keyParam = nullptr;
    std::atomic<float>* scaleParam = nullptr;
    std::atomic<float>* linkParam = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EazyTuneProcessor)
    std::atomic<float> inputLevel { 0.0f };
};

#include "PluginProcessor.h"
#include "PluginEditor.h"

EazyTuneProcessor::EazyTuneProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "EazyTune", createLayout())
{
    activeParam = apvts.getRawParameterValue ("active");
    retuneParam = apvts.getRawParameterValue ("retune");
    mixParam    = apvts.getRawParameterValue ("mix");
    humanizeParam = apvts.getRawParameterValue ("humanize");
    voiceParam  = apvts.getRawParameterValue ("voice");
    lowLatParam = apvts.getRawParameterValue ("lowlat");
    keyParam    = apvts.getRawParameterValue ("key");
    scaleParam  = apvts.getRawParameterValue ("scale");
    linkParam   = apvts.getRawParameterValue ("link");
    trialLocked = EazyTrial::isLocked ("eazytune"); // versión de prueba: se lee una vez, fuera del hilo de audio

    startTimerHz (10);
}

EazyTuneProcessor::~EazyTuneProcessor()
{
    stopTimer();
}

juce::AudioProcessorValueTreeState::ParameterLayout EazyTuneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "active", 1 }, "Tune On", true));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "retune", 1 }, "Retune Speed",
        NormalisableRange<float> (0.0f, 400.0f, 1.0f, 0.4f), 5.0f,
        AudioParameterFloatAttributes().withLabel ("ms")
            .withStringFromValueFunction ([] (float v, int) { return String ((int) v) + " ms"; })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return String ((int) v) + " %"; })));

    layout.add (std::make_unique<AudioParameterFloat> (
        ParameterID { "humanize", 1 }, "Humanize",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 15.0f,
        AudioParameterFloatAttributes().withLabel ("%")
            .withStringFromValueFunction ([] (float v, int) { return String ((int) v) + " %"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "lowlat", 1 }, "Low Latency", false));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "voice", 1 }, "Voice Type",
        StringArray { "Soprano", "Alto/Tenor", "Low Male", "Instrument" }, 1));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "key", 1 }, "Key",
        StringArray { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "scale", 1 }, "Scale",
        StringArray { "Major", "Minor", "Chromatic" }, 0));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "link", 1 }, "Link",
        StringArray { "Off", "A", "B", "C", "D" }, 1));

    return layout;
}

const std::vector<EazyTuneProcessor::Preset>& EazyTuneProcessor::getPresets()
{
    static const std::vector<Preset> presets {
        { "Natural",       "Transparent correction for ballads and live vocals",       35.0f, 45.0f, 100.0f },
        { "Pop Vocal",     "Modern, tight and polished pop tuning",                     5.0f, 15.0f, 100.0f },
        { "Hard Tune",     "Classic robotic hard-tune effect (2000s R&B / hip-hop)",    0.0f,  0.0f, 100.0f },
        { "Melodic Trap",  "Fast, glassy tuning for melodic rap and trap",              3.0f, 10.0f, 100.0f },
        { "R&B Smooth",    "Smooth runs: fast on short notes, natural on long ones",   15.0f, 40.0f, 100.0f },
        { "Robot Lite",    "Robot effect at 60 %: hard-tune but softer",               0.0f,  0.0f,  60.0f },
        { "Subtle Fix",    "Barely noticeable, only catches off notes",                80.0f, 60.0f, 100.0f },
    };
    return presets;
}

void EazyTuneProcessor::applyPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) getPresets().size()))
        return;
    const auto& p = getPresets()[(size_t) index];
    auto set = [this] (const char* id, float v)
    {
        if (auto* param = apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 (v));
            param->endChangeGesture();
        }
    };
    set ("retune", p.retune);
    set ("humanize", p.humanize);
    set ("mix", p.mix);
    presetIndex = index;
    apvts.state.setProperty ("preset", index, nullptr);
}

bool EazyTuneProcessor::isPresetModified() const
{
    const int i = presetIndex.load();
    if (! juce::isPositiveAndBelow (i, (int) getPresets().size()))
        return false;
    const auto& p = getPresets()[(size_t) i];
    return std::abs (retuneParam->load() - p.retune) > 0.5f
        || std::abs (humanizeParam->load() - p.humanize) > 0.5f
        || std::abs (mixParam->load() - p.mix) > 0.5f;
}

bool EazyTuneProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

std::array<bool, 12> EazyTuneProcessor::scaleMask (int tonic, int scale)
{
    std::array<bool, 12> m {};
    if (scale == 2) { m.fill (true); return m; }
    static const int major[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int minor[7] = { 0, 2, 3, 5, 7, 8, 10 };
    for (int i = 0; i < 7; ++i)
        m[(size_t) ((tonic + (scale == 1 ? minor[i] : major[i])) % 12)] = true;
    return m;
}

EazyTuneProcessor::KeyState EazyTuneProcessor::getKeyState() const
{
    KeyState k;
    k.channel = (int) linkParam->load();
    k.status = (LinkStatus) linkStatus.load();

    if (k.channel > 0 && k.status == LinkStatus::linked)
    {
        k.linked = true;
        k.tonic = linkedTonic.load();
        k.scale = linkedMinor.load() ? 1 : 0;
        k.referenceHz = 440.0f * std::pow (2.0f, linkedTuning.load() / 1200.0f);
        k.linkedBpm = linkedBpm.load();
    }
    else
    {
        k.tonic = (int) keyParam->load();
        k.scale = (int) scaleParam->load();
    }
    return k;
}

void EazyTuneProcessor::timerCallback()
{
    const int channel = (int) linkParam->load();
    if (channel <= 0)
    {
        linkStatus = (int) LinkStatus::off;
        return;
    }

    EazyLink::Data d;
    const bool fresh = link.read (channel, d) && juce::Time::currentTimeMillis() - d.timeMs < 3000;
    if (fresh && d.valid)
    {
        linkedTonic = d.tonic;
        linkedMinor = d.minor ? 1 : 0;
        linkedTuning = d.tuningCents;
        linkedBpm = d.bpm;
        linkStatus = (int) LinkStatus::linked;
    }
    else
    {
        linkStatus = (int) LinkStatus::waiting;
    }
}

void EazyTuneProcessor::prepareToPlay (double sampleRate, int)
{
    corrector.setVoiceType ((int) voiceParam->load());
    corrector.setLowLatency (lowLatParam->load() > 0.5f);
    corrector.prepare (sampleRate, juce::jmax (1, getTotalNumInputChannels()));
    setLatencySamples (corrector.getLatencySamples());
}

void EazyTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());
    if (numIn == 0)
        return;

    const auto k = getKeyState();
    const bool active = activeParam->load() > 0.5f && ! trialLocked; // prueba terminada: solo audio original

    corrector.setScale (scaleMask (k.tonic, k.scale));
    corrector.setReferenceHz (k.referenceHz);
    corrector.setRetuneMs (retuneParam->load());
    corrector.setHumanize (humanizeParam->load() / 100.0f);
    corrector.setEnabled (active);
    // Apagado: solo audio original retrasado (la latencia no cambia)
    corrector.setMix (active ? mixParam->load() / 100.0f : 0.0f);

    corrector.setVoiceType ((int) voiceParam->load());
    corrector.setLowLatency (lowLatParam->load() > 0.5f);
    // Nivel de la voz de entrada (para la animación de la interfaz)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numIn; ++ch)
            peak = juce::jmax (peak, buffer.getMagnitude (ch, 0, buffer.getNumSamples()));
        const float prev = inputLevel.load();
        inputLevel.store (peak > prev ? peak : prev * 0.9f + peak * 0.1f);
    }

    corrector.process (buffer.getArrayOfWritePointers(), numIn, buffer.getNumSamples());

    // El tipo de voz cambia la latencia: se informa al DAW para que la compense
    if (corrector.getLatencySamples() != getLatencySamples())
        setLatencySamples (corrector.getLatencySamples());
}

void EazyTuneProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    apvts.state.setProperty ("preset", presetIndex.load(), nullptr);
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void EazyTuneProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presetIndex = (int) apvts.state.getProperty ("preset", -1);
        }
}

juce::AudioProcessorEditor* EazyTuneProcessor::createEditor()
{
    return new EazyTuneEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EazyTuneProcessor();
}

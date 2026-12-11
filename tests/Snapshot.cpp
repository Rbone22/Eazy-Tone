// Genera una captura PNG de la interfaz (herramienta de desarrollo).
// Uso: Snapshot out.png [tema] [link]
#include <cstdio>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"
#include "EazyLink.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String mode = argc > 3 ? juce::String (argv[3]) : juce::String();
    const bool link = mode == "link";      // escribe una tonalidad falsa en LINK A
    const bool listen = mode == "listen";  // solo escucha LINK A (p. ej. lo que envía Eazy Keys)

    if (link)
    {
        EazyLink::Connection c;
        EazyLink::Data d;
        d.valid = 1; d.tonic = 9; d.minor = 1; d.confidence = 0.9f; d.tuningCents = 2.0f; d.bpm = 128.0f;
        d.timeMs = juce::Time::currentTimeMillis();
        c.write (1, d);
    }

   #if EAZY_TRIAL
    // Prueba de la versión trial: TRIAL_AGE_DAYS=N simula que la prueba empezó hace N días
    if (auto* age = std::getenv ("TRIAL_AGE_DAYS"))
    {
        const auto start = juce::Time::currentTimeMillis() - (juce::int64) (std::atof (age) * 86400000.0);
        for (auto& f : EazyTrial::detail::files ("eazytune"))
            EazyTrial::detail::write (f, "eazytune", start, start);
    }
   #endif
    EazyTuneProcessor proc;
    proc.prepareToPlay (48000.0, 512);
    if (! link && ! listen)
        if (auto* p = proc.apvts.getParameter ("link")) p->setValueNotifyingHost (0.0f);
    proc.applyPreset (argc > 4 ? juce::String (argv[4]).getIntValue() : 1);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    if (argc > 2) setTheme (juce::String (argv[2]).getIntValue());

    // Voz sintética desafinada que se desliza lentamente, con vibrato
    juce::AudioBuffer<float> buf (2, 512);
    juce::MidiBuffer midi;
    double phase = 0;
    long n = 0;
    const double sr = 48000.0;
    for (int block = 0; block < (int) (sr * 3.0 / 512); ++block)
    {
        for (int i = 0; i < 512; ++i, ++n)
        {
            const double t = n / sr;
            const double midiNote = 57.3 + 2.6 * std::sin (t * 1.3) + 0.25 * std::sin (t * 2 * juce::MathConstants<double>::pi * 5.5);
            phase += 440.0 * std::pow (2.0, (midiNote - 69.0) / 12.0) / sr;
            float s = 0;
            for (int h = 1; h <= 12; ++h)
            {
                const double f = h * 440.0 * std::pow (2.0, (midiNote - 69.0) / 12.0);
                const double formant = std::exp (-std::pow ((f - 700) / 300, 2)) + 0.6 * std::exp (-std::pow ((f - 1200) / 400, 2)) + 0.15;
                s += (float) (0.15 * formant / h * std::sin (juce::MathConstants<double>::twoPi * phase * h));
            }
            buf.setSample (0, i, s); buf.setSample (1, i, s);
        }
        proc.processBlock (buf, midi);
        if (block % 4 == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil (1);
    }

    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    juce::File out (argc > 1 ? argv[1] : "snapshot.png");
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
    return 0;
}

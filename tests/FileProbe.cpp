// Herramienta de desarrollo: pasa un archivo de voz por el detector de Eazy Tune y lista la nota detectada.
// Uso: FileProbe voz.wav tipoDeVoz [salida.wav retuneMs humanize% tonica escala] > notas.txt   (columnas: tiempo, midi detectado o -1)
#include <cstdio>
#include "PitchCorrector.h"
#include <juce_audio_formats/juce_audio_formats.h>

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (juce::String (argv[1]))));
    if (r == nullptr) return 1;
    juce::AudioBuffer<float> buf ((int) r->numChannels, (int) r->lengthInSamples);
    r->read (&buf, 0, (int) r->lengthInSamples, 0, true, true);

    PitchCorrector pc;
    pc.setVoiceType (argc > 2 ? std::atoi (argv[2]) : 1);
    pc.prepare (r->sampleRate, 1);
    std::array<bool, 12> sc; sc.fill (true);
    if (argc > 7 && std::atoi (argv[7]) < 2)   // tónica (0-11) y escala (0 mayor, 1 menor, 2 cromática)
    {
        static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
        sc.fill (false);
        for (int i = 0; i < 7; ++i) sc[(size_t) ((std::atoi (argv[6]) + (std::atoi (argv[7]) == 1 ? mnr[i] : maj[i])) % 12)] = true;
    }
    pc.setScale (sc);
    pc.setRetuneMs (argc > 4 ? (float) std::atof (argv[4]) : 0.0f);
    pc.setHumanize (argc > 5 ? (float) std::atof (argv[5]) / 100.0f : 0.0f);
    pc.setMix (1.0f);
    juce::AudioBuffer<float> outBuf (1, buf.getNumSamples());
    outBuf.clear();
    std::vector<float> block (256);
    const int lat = pc.getLatencySamples();
    for (int pos = 0; pos + 256 <= buf.getNumSamples(); pos += 256)
    {
        for (int i = 0; i < 256; ++i) block[(size_t) i] = buf.getSample (0, pos + i);
        float* ch[1] = { block.data() };
        pc.process (ch, 1, 256);
        if (pos + 256 - lat >= 0)
            for (int i = 0; i < 256; ++i)
                if (pos + i - lat >= 0) outBuf.setSample (0, pos + i - lat, block[(size_t) i]);
        const double t = (pos + 256 - lat) / r->sampleRate;   // la medida corresponde a la salida retrasada
        if (t >= 0) std::printf ("%.4f %.3f\n", t, pc.getMeter().inputMidi);
    }
    if (argc > 3)
    {
        const juce::File out { juce::String (argv[3]) };
        out.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (out), r->sampleRate, 1, 16, {}, 0));
        w->writeFromAudioSampleBuffer (outBuf, 0, outBuf.getNumSamples());
    }
    return 0;
}

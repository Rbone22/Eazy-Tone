// Vídeo de demostración de la interfaz: una voz sintética canta una melodía (con vibrato, notas
// desafinadas y pausas) y se guarda un PNG por fotograma.
// Uso: Demo <carpeta> <tema> <segundos> <fps> [preset] [wavSalida]
#include <cstdio>
#include <cstdlib>
#include <random>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "EazyLookAndFeel.h"
#include "EazyLink.h"

namespace
{
    struct Note { double midi, len, vib; };   // midi < 0 = silencio

    // Melodía en Do mayor, zona media (Sol3 - Mi5), desafinada a propósito
    const Note melody[] = {
        { -1, 0.6, 0 },
        { 59.7, 0.45, 10 }, { 60.3, 0.35, 0 }, { 62.4, 0.5, 15 }, { 64.35, 1.1, 35 }, { -1, 0.35, 0 },
        { 64.2, 0.3, 0 }, { 62.3, 0.3, 0 }, { 60.4, 0.35, 0 }, { 62.2, 0.4, 10 }, { 59.4, 1.2, 40 }, { -1, 0.5, 0 },
        { 55.3, 0.4, 0 }, { 57.4, 0.4, 10 }, { 59.3, 0.4, 0 }, { 60.45, 0.5, 20 }, { 64.4, 0.45, 0 }, { 67.3, 1.3, 40 }, { -1, 0.45, 0 },
        { 65.4, 0.35, 0 }, { 64.3, 0.35, 0 }, { 62.4, 0.35, 0 }, { 64.2, 0.4, 10 }, { 60.35, 1.6, 35 }, { -1, 1.0, 0 },
    };
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 5) { std::printf ("uso: Demo <carpeta> <tema> <segundos> <fps> [preset] [wav]\n"); return 1; }
    const juce::File dir { juce::String (argv[1]) };
    dir.createDirectory();
    const int themeIdx = juce::String (argv[2]).getIntValue();
    const double seconds = juce::String (argv[3]).getDoubleValue();
    const int fps = juce::String (argv[4]).getIntValue();
    const int preset = argc > 5 ? juce::String (argv[5]).getIntValue() : 1;

    const double sr = 48000.0;
    const int block = 480;   // 10 ms
    EazyTuneProcessor proc;
    proc.prepareToPlay (sr, block);
    if (auto* p = proc.apvts.getParameter ("link")) p->setValueNotifyingHost (0.0f);
    proc.applyPreset (preset);
    if (std::getenv ("LL"))
        if (auto* p = proc.apvts.getParameter ("lowlat")) p->setValueNotifyingHost (1.0f);

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    setTheme (themeIdx);
    EazyTunePanel* panel = nullptr;
    for (auto* c : ed->getChildren())
        if (auto* pp = dynamic_cast<EazyTunePanel*> (c)) panel = pp;
    if (panel == nullptr) { std::printf ("no panel\n"); return 1; }

    // Voz: fuente con armónicos y formantes, vibrato, jitter, ataque y final suaves
    std::mt19937 rng (5);
    std::normal_distribution<double> nrm (0.0, 1.0);
    std::vector<float> voice;
    // VOICE_DELAY=s: la voz empieza tras s segundos de silencio
    if (auto* vd = std::getenv ("VOICE_DELAY"))
        voice.resize ((size_t) (std::atof (vd) * sr), 0.0f);
    double phase = 0, vibPh = 0, prev = 60.0, jit = 0;
    double t0 = 0;
    for (int loop = 0; t0 < seconds + 1.0; ++loop)
        for (auto& nt : melody)
        {
            const int n = (int) (nt.len * sr);
            for (int i = 0; i < n; ++i)
            {
                if (nt.midi < 0) { voice.push_back ((float) (0.002 * nrm (rng))); continue; }
                const double tt = i / sr;
                const double glide = juce::jlimit (0.0, 1.0, tt / 0.06);
                const double g = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * glide);
                vibPh += 2.0 * juce::MathConstants<double>::pi * 5.4 / sr;
                jit = 0.995 * jit + 0.005 * nrm (rng);
                const double vib = nt.vib / 100.0 * juce::jlimit (0.0, 1.0, (tt - 0.15) / 0.3) * std::sin (vibPh);
                const double midi = prev + (nt.midi - prev) * g + vib + jit * 0.08;
                const double f = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
                phase += 2.0 * juce::MathConstants<double>::pi * f / sr;
                double v = 0;
                for (int h = 1; h <= 30 && h * f < 0.45 * sr; ++h)
                {
                    const double fh = f * h;
                    v += std::pow ((double) h, -1.1) * (0.3 + std::exp (-std::pow ((fh - 650.0) / 160.0, 2)) + 0.7 * std::exp (-std::pow ((fh - 1100.0) / 200.0, 2)))
                         * std::sin (phase * h + 0.3 * h);
                }
                const double env = juce::jmin (1.0, tt / 0.03) * juce::jmin (1.0, (nt.len - tt) / 0.05) * (0.75 + 0.25 * std::sin (tt * 3.0));
                voice.push_back ((float) (0.22 * v * env + 0.006 * nrm (rng)));
            }
            if (nt.midi > 0) prev = nt.midi;
            t0 += nt.len;
        }

    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midiBuf;
    std::vector<float> outL;
    size_t pos = 0;
    const int frames = (int) (seconds * fps);
    const double blocksPerFrame = sr / block / fps;
    double blockAcc = 0;
    const double ticksPerFrame = 30.0 / fps;
    double tickAcc = 0;
    const bool bench = std::getenv ("BENCH") != nullptr;
    juce::int64 dspTicks = 0, paintTicks[2] = { 0, 0 };
    int dspBlocks = 0, paints = 0;
    // LINKKEY="tónica,menor,segundo": simula Eazy Keys enviando el tono por LINK A a partir de ese segundo
    // BYPASS_UNTIL=s: TUNE apagado hasta ese segundo (para el antes / después)
    int linkTonic = -1, linkMinor = 0; double linkAt = 0;
    if (auto* lk = std::getenv ("LINKKEY"))
    {
        auto parts = juce::StringArray::fromTokens (lk, ",", "");
        linkTonic = parts[0].getIntValue(); linkMinor = parts[1].getIntValue(); linkAt = parts[2].getDoubleValue();
        if (auto* p = proc.apvts.getParameter ("link")) p->setValueNotifyingHost (p->convertTo0to1 (1.0f));
    }
    const double bypassUntil = std::getenv ("BYPASS_UNTIL") ? std::atof (std::getenv ("BYPASS_UNTIL")) : -1.0;
    EazyLink::Connection linkSender;
    for (int f = 0; f < frames; ++f)
    {
        const double now = (double) f / fps;
        if (linkTonic >= 0)
        {
            EazyLink::Data d;
            d.valid = now >= linkAt;
            d.tonic = linkTonic; d.minor = linkMinor != 0; d.confidence = 0.95f; d.bpm = 128.0f;
            d.timeMs = juce::Time::currentTimeMillis();
            linkSender.write (1, d);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
        }
        if (bypassUntil > 0)
            if (auto* p = proc.apvts.getParameter ("active")) p->setValueNotifyingHost (now >= bypassUntil ? 1.0f : 0.0f);
        blockAcc += blocksPerFrame;
        while (blockAcc >= 1.0)
        {
            for (int i = 0; i < block; ++i, ++pos)
            {
                const float s = pos < voice.size() ? voice[pos] : 0.0f;
                buf.setSample (0, i, s);
                buf.setSample (1, i, s);
            }
            const auto tA = juce::Time::getHighResolutionTicks();
            proc.processBlock (buf, midiBuf);
            dspTicks += juce::Time::getHighResolutionTicks() - tA;
            ++dspBlocks;
            for (int i = 0; i < block; ++i) outL.push_back (buf.getSample (0, i));
            blockAcc -= 1.0;
        }
        tickAcc += ticksPerFrame;
        while (tickAcc >= 1.0) { panel->tick(); tickAcc -= 1.0; }

        if (bench)
        {
            for (float sc : { (float) std::atof (std::getenv ("BENCH")) })
            {
                juce::Image im (juce::Image::ARGB, (int) (720 * sc), (int) (530 * sc), true);
                juce::Graphics gg (im);
                gg.addTransform (juce::AffineTransform::scale (sc));
                if (std::getenv ("PARTIAL"))
                {
                    // Igual que el plugin: solo las zonas que se mueven (pantalla, piano, barra LINK, halo TUNE, perillas)
                    juce::RectangleList<int> rl;
                    rl.add ({ 26, 12, 504, 38 });
                    rl.add ({ 22, 50, 512, 252 });
                    rl.add ({ 30, 432, 496, 84 });
                    rl.add ({ 572, 73, 120, 110 });
                    for (auto* c : panel->getChildren())
                        if (dynamic_cast<juce::Slider*> (c) != nullptr) rl.add (c->getBounds());
                    gg.reduceClipRegion (rl);
                }
                const auto tA = juce::Time::getHighResolutionTicks();
                panel->paintEntireComponent (gg, true);
                paintTicks[sc > 1.5f ? 1 : 0] += juce::Time::getHighResolutionTicks() - tA;
            }
            ++paints;
            continue;
        }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::File out = dir.getChildFile (juce::String::formatted ("f%05d.png", f));
        out.deleteFile();
        juce::FileOutputStream os (out);
        juce::PNGImageFormat().writeImageToStream (img, os);
    }

    if (argc > 6)
    {
        juce::File wf { juce::String (argv[6]) };
        wf.deleteFile();
        juce::WavAudioFormat wav;
        if (auto os = wf.createOutputStream())
            if (std::unique_ptr<juce::AudioFormatWriter> w { wav.createWriterFor (os.release(), sr, 1, 24, {}, 0) })
            {
                const float* chans[1] = { outL.data() };
                w->writeFromFloatArrays (chans, 1, (int) outL.size());
            }
        // y la voz original, para comparar
        juce::File wf2 = wf.getSiblingFile (wf.getFileNameWithoutExtension() + "-original.wav");
        wf2.deleteFile();
        if (auto os = wf2.createOutputStream())
            if (std::unique_ptr<juce::AudioFormatWriter> w { wav.createWriterFor (os.release(), sr, 1, 24, {}, 0) })
            {
                const float* chans[1] = { voice.data() };
                w->writeFromFloatArrays (chans, 1, (int) juce::jmin (voice.size(), outL.size()));
            }
    }
    std::printf ("%d frames\n", frames);
    if (bench)
    {
        const double tps = (double) juce::Time::getHighResolutionTicksPerSecond();
        const double dspMs = dspTicks / tps * 1000.0 / dspBlocks;
        std::printf ("DSP: %.4f ms por bloque de 10 ms  ->  %.2f %% de un nucleo\n", dspMs, dspMs / 10.0 * 100.0);
        for (int i = 0; i < 2; ++i)
        {
            const double pm = paintTicks[i] / tps * 1000.0 / paints;
            std::printf ("UI %dx: %.2f ms por fotograma  ->  a 30 fps = %.1f %% de un nucleo\n", i + 1, pm, pm * 30.0 / 10.0);
        }
    }
    return 0;
}

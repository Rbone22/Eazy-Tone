// Banco de pruebas de la zona media de la voz (C3-C5): voz sintética realista (vibrato, jitter, shimmer,
// aire, deslizamientos entre notas) -> mide precisión, temblor y "parpadeo" de notas en la salida.
#include "PitchCorrector.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>
#include <random>

namespace
{
    const double pi2 = 2.0 * juce::MathConstants<double>::pi;

    struct Note { double midi, seconds, vibCents; };

    // Voz: fuente glotal (armónicos con caída) + formantes de vocal "a"/"e" + aire + jitter/shimmer
    std::vector<float> makeVoice (double sr, const std::vector<Note>& notes, std::vector<double>& truth, unsigned seed)
    {
        std::vector<float> out;
        std::mt19937 rng (seed);
        std::normal_distribution<double> nrm (0.0, 1.0);
        double phase = 0.0, prevMidi = notes.front().midi, jit = 0.0, shim = 0.0, vibPh = 0.0;
        for (size_t k = 0; k < notes.size(); ++k)
        {
            const auto& nt = notes[k];
            const int n = (int) (nt.seconds * sr);
            const int glide = (int) (0.06 * sr);  // 60 ms de deslizamiento al cambiar de nota
            const double vibRate = 5.0 + 1.2 * (double) (k % 3) / 2.0;
            for (int i = 0; i < n; ++i)
            {
                const double g = i < glide ? 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * i / glide) : 1.0;
                // el vibrato entra poco a poco
                const double vibAmt = nt.vibCents * juce::jlimit (0.0, 1.0, (i / sr - 0.15) / 0.3);
                vibPh += pi2 * vibRate / sr;
                jit = 0.995 * jit + 0.005 * nrm (rng) * 0.9;     // deriva lenta (~ +-10 c)
                shim = 0.999 * shim + 0.001 * nrm (rng) * 3.0;
                const double midi = prevMidi + (nt.midi - prevMidi) * g + vibAmt / 100.0 * std::sin (vibPh) + jit * 0.1;
                truth.push_back (midi);
                const double f = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
                phase += pi2 * f / sr;
                double v = 0.0;
                for (int h = 1; h * f < 0.45 * sr && h <= 40; ++h)
                {
                    const double fh = f * h;
                    const double env = std::pow ((double) h, -1.1)
                                     * (0.3 + 1.0 * std::exp (-std::pow ((fh - 650.0) / 160.0, 2))
                                            + 0.7 * std::exp (-std::pow ((fh - 1100.0) / 200.0, 2))
                                            + 0.4 * std::exp (-std::pow ((fh - 2600.0) / 300.0, 2)));
                    v += env * std::sin (phase * h + 0.3 * h);
                }
                out.push_back ((float) (0.25 * v * (1.0 + 0.08 * shim)) + (float) (0.01 * nrm (rng)));
            }
            prevMidi = nt.midi;
        }
        return out;
    }

    std::vector<float> run (const std::vector<float>& in, double sr, const std::array<bool, 12>& scale, float retuneMs, float humanize, int& latency)
    {
        PitchCorrector pc;
        pc.setVoiceType (std::getenv ("VOICE") ? std::atoi (std::getenv ("VOICE")) : 1);
        pc.setLowLatency (std::getenv ("LL") != nullptr);
        pc.prepare (sr, 1);
        pc.setScale (scale);
        pc.setRetuneMs (retuneMs);
        pc.setHumanize (humanize);
        pc.setMix (1.0f);
        if (auto* e = std::getenv ("TAU"))  pc.stabTau = (float) std::atof (e);
        if (auto* e = std::getenv ("JUMP")) pc.stabJump = (float) std::atof (e);
        if (auto* e = std::getenv ("FOL"))  pc.anchorFollow = (float) std::atof (e);
        if (auto* e = std::getenv ("ANC"))  pc.anchorMove = (float) std::atof (e);
        if (auto* e = std::getenv ("HYS"))  pc.hyster = (float) std::atof (e);
        latency = pc.getLatencySamples();
        std::vector<float> buf = in;
        buf.resize (in.size() + (size_t) latency, 0.0f);
        for (size_t pos = 0; pos < buf.size(); pos += 256)
        {
            float* ch[1] = { buf.data() + pos };
            pc.process (ch, 1, (int) std::min<size_t> (256, buf.size() - pos));
        }
        buf.erase (buf.begin(), buf.begin() + latency);
        return buf;
    }

    int nearestInScale (double midi, const std::array<bool, 12>& scale)
    {
        int best = 0; double bd = 1e9;
        for (int n = (int) midi - 3; n <= (int) midi + 3; ++n)
            if (scale[(size_t) (((n % 12) + 12) % 12)] && std::abs (n - midi) < bd) { bd = std::abs (n - midi); best = n; }
        return best;
    }
}

int main (int argc, char** argv)
{
    const double sr = 48000.0;
    std::array<bool, 12> cMajor {};
    for (int n : { 0, 2, 4, 5, 7, 9, 11 }) cMajor[(size_t) n] = true;

    // Melodía en la zona media: notas desafinadas (+-40 c) y algunas casi a medio camino entre dos notas
    std::vector<Note> melody;
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> det (-0.4, 0.4);
    const int scaleNotes[] = { 48, 50, 52, 53, 55, 57, 59, 60, 62, 64, 65, 67, 69, 71, 72 };
    for (int rep = 0; rep < 3; ++rep)
        for (int i = 0; i < 15; ++i)
        {
            const int n = scaleNotes[(rep % 2 == 0) ? i : 14 - i];
            const bool between = (i % 5) == 3;    // "en medio": +0.45 st, el caso difícil
            melody.push_back ({ n + (between ? 0.45 : det (rng)), 0.55 + 0.1 * (i % 3), between ? 45.0 : 30.0 });
        }

    if (std::getenv ("FAST"))
    {
        melody.clear();
        for (int i = 0; i < 40; ++i)
        {
            const int n = (i % 4 == 0) ? 52 : (i % 4 == 1) ? 53 : (i % 4 == 2) ? 55 : 53;
            melody.push_back ({ n + det (rng) * 0.5, 0.3, 0.0 });
        }
    }
    std::vector<double> truth;
    const auto voice = makeVoice (sr, melody, truth, 3);

    struct Cfg { const char* name; float retune, humanize; } cfgs[] = { { "hard-tune 0 ms", 0.0f, 0.0f }, { "pop 5 ms", 5.0f, 0.15f }, { "natural 35 ms", 35.0f, 0.45f } };
    for (auto& c : cfgs)
    {
        int latency = 0;
        const auto out = run (voice, sr, cMajor, c.retune, c.humanize, latency);

        // Recorre las notas: en la zona estable (de 150 ms tras el inicio hasta 50 ms antes del final)
        double sumErr2 = 0.0; int nErr = 0, lagWrong = 0, lagTotal = 0, flicker = 0, octave = 0, nNotes = 0;
        double sumSpread = 0.0, sumSlope = 0.0; int nSlope = 0;
        int pos = 0;
        for (auto& nt : melody)
        {
            const int len = (int) (nt.seconds * sr);
            const int a = pos + (int) (0.15 * sr), b = pos + len - (int) (0.05 * sr);
            // nota objetivo: la de la escala más cercana al centro de la nota cantada
            int target = nearestInScale (nt.midi, cMajor);
            {
                // Notas ambiguas (a medio camino entre dos notas de la escala): vale cualquiera de las dos
                // si el corrector se queda en ella; lo que se penaliza es el salto (flicker) y el temblor.
                std::vector<double> ms;
                for (int p = a; p + 1024 < b; p += 512)
                    if (const float hz = PitchCorrector::detectPitch (out.data() + p, 1024, sr, 70.0f, 1000.0f, 0.15f); hz > 0)
                        ms.push_back (69.0 + 12.0 * std::log2 (hz / 440.0));
                if (! ms.empty())
                {
                    std::sort (ms.begin(), ms.end());
                    const int alt = nearestInScale (ms[ms.size() / 2], cMajor);
                    if (std::abs (alt - nt.midi) < 0.62) target = alt;
                }
            }
            int lastNote = -1, changes = 0;
            std::vector<double> cents;
            for (int p = a; p + 1024 < b; p += 128)
            {
                const float hz = PitchCorrector::detectPitch (out.data() + p, 1024, sr, 70.0f, 1000.0f, 0.15f);
                if (hz <= 0) continue;
                const double m = 69.0 + 12.0 * std::log2 (hz / 440.0);
                if (std::abs (m - target) > 6.0) { ++octave; continue; }
                const int rn = (int) std::lround (m);
                if (lastNote >= 0 && rn != lastNote) ++changes;
                lastNote = rn;
                cents.push_back ((m - target) * 100.0);
            }
            flicker += changes;
            // Brusquedad de la transición: velocidad máxima del tono de salida (semitonos/s) al entrar en la nota
            {
                double prev = -1, mx = 0;
                for (int p = pos - (int) (0.03 * sr); p + 1024 < pos + (int) (0.2 * sr); p += 96)
                {
                    if (p < 0) continue;
                    const float hz = PitchCorrector::detectPitch (out.data() + p, 1024, sr, 70.0f, 1000.0f, 0.15f);
                    if (hz <= 0) { prev = -1; continue; }
                    const double m = 69.0 + 12.0 * std::log2 (hz / 440.0);
                    if (prev > 0 && std::abs (m - prev) < 3.0) mx = std::max (mx, std::abs (m - prev) * sr / 96.0);
                    prev = m;
                }
                sumSlope += mx; ++nSlope;
            }
            for (int p = pos + (int) (0.07 * sr); p + 1024 < pos + (int) (0.15 * sr); p += 128)
            {
                const float hz = PitchCorrector::detectPitch (out.data() + p, 1024, sr, 70.0f, 1000.0f, 0.15f);
                ++lagTotal;
                if (hz > 0 && std::lround (69.0 + 12.0 * std::log2 (hz / 440.0)) != target) ++lagWrong;
            }
            if (std::getenv ("VERBOSE") && c.retune == 0.0f && ! cents.empty())
            {
                double mn = 0; for (auto v : cents) mn += v; mn /= (double) cents.size();
                std::printf ("   note %6.2f -> target %d  mean %+6.1f c  changes %d  n %zu\n", nt.midi, target, mn, changes, cents.size());
            }
            if (! cents.empty())
            {
                double mean = 0; for (auto v : cents) mean += v; mean /= (double) cents.size();
                double sp = 0; for (auto v : cents) { sp += (v - mean) * (v - mean); sumErr2 += v * v; ++nErr; }
                sumSpread += std::sqrt (sp / (double) cents.size());
                ++nNotes;
            }
            pos += len;
        }
        std::printf ("%-15s  rms error %5.1f c   avg spread %5.1f c   note flicker %3d   octave/glitch frames %3d   late notes %4.1f %%   jump speed %5.0f st/s   latency %.1f ms\n",
                     c.name, std::sqrt (sumErr2 / juce::jmax (1, nErr)), sumSpread / juce::jmax (1, nNotes), flicker, octave, 100.0 * lagWrong / juce::jmax (1, lagTotal), sumSlope / juce::jmax (1, nSlope), latency * 1000.0 / sr);

        if (argc > 1 && (int) (&c - cfgs) == (std::getenv ("WAVCFG") ? std::atoi (std::getenv ("WAVCFG")) : 0))
        {
            juce::WavAudioFormat wav;
            juce::File f { juce::String (argv[1]) };
            f.deleteFile();
            if (auto os = f.createOutputStream())
                if (auto w = std::unique_ptr<juce::AudioFormatWriter> (wav.createWriterFor (os.release(), sr, 1, 24, {}, 0)))
                {
                    const float* chans[1] = { out.data() };
                    w->writeFromFloatArrays (chans, 1, (int) out.size());
                }
        }
    }
    return 0;
}

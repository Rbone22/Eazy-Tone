// Prueba offline del corrector: voz sintética desafinada -> se mide el tono de salida.
#include "PitchCorrector.h"
#include "EazyLink.h"
#include <cstdio>
#include <random>

static std::vector<float> makeVoice (double sr, const std::vector<std::pair<double, double>>& segments /* (seconds, midiStart->midi) */,
                                     const std::vector<double>& midiEnd, double vibratoCents)
{
    std::vector<float> out;
    double phase = 0.0;
    std::mt19937 rng (1);
    std::normal_distribution<float> breath (0.0f, 0.004f);
    for (size_t s = 0; s < segments.size(); ++s)
    {
        const int n = (int) (segments[s].first * sr);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / sr;
            const double midi = segments[s].second + (midiEnd[s] - segments[s].second) * i / n
                              + vibratoCents / 100.0 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.5 * t);
            const double f = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
            phase += 2.0 * juce::MathConstants<double>::pi * f / sr;
            double v = 0.0;
            for (int h = 1; h <= 12; ++h)
            {
                // Envolvente tipo vocal "a": formantes ~700 Hz y ~1200 Hz
                const double fh = f * h;
                const double env = 1.0 / h + 0.6 * std::exp (-std::pow ((fh - 700.0) / 250.0, 2)) + 0.4 * std::exp (-std::pow ((fh - 1200.0) / 300.0, 2));
                v += env * std::sin (phase * h);
            }
            out.push_back ((float) (0.15 * v) + breath (rng));
        }
    }
    return out;
}

static float measureMidi (const std::vector<float>& x, double sr, int start, int len)
{
    std::vector<float> vals;
    for (int p = start; p + 2048 < start + len; p += 512)
    {
        const float hz = PitchCorrector::detectPitch (x.data() + p, 2048, sr, 70.0f, 1000.0f, 0.15f);
        if (hz > 0) vals.push_back (69.0f + 12.0f * std::log2 (hz / 440.0f));
    }
    if (vals.empty()) return -1.0f;
    std::sort (vals.begin(), vals.end());
    return vals[vals.size() / 2];
}

static std::vector<float> run (const std::vector<float>& in, double sr, const std::array<bool, 12>& scale, float retuneMs, int& latency, float humanize = 0.0f, int voiceType = 1, bool lowLatency = false, float mix = 1.0f)
{
    PitchCorrector pc;
    pc.setVoiceType (voiceType);
    pc.setLowLatency (lowLatency);
    pc.prepare (sr, 1);
    pc.setScale (scale);
    pc.setRetuneMs (retuneMs);
    pc.setHumanize (humanize);
    pc.setMix (mix);
    latency = pc.getLatencySamples();

    std::vector<float> buf = in;
    buf.resize (in.size() + (size_t) latency, 0.0f);
    for (size_t pos = 0; pos < buf.size(); pos += 256)
    {
        float* ch[1] = { buf.data() + pos };
        pc.process (ch, 1, (int) std::min<size_t> (256, buf.size() - pos));
    }
    buf.erase (buf.begin(), buf.begin() + latency); // compensa la latencia
    return buf;
}

// Desviación típica del tono (cents) en una zona: mide cuánto vibrato sobrevive
static float pitchSpreadCents (const std::vector<float>& x, double sr, int start, int len)
{
    std::vector<float> vals;
    for (int p = start; p + 1024 < start + len; p += 128)
    {
        const float hz = PitchCorrector::detectPitch (x.data() + p, 1024, sr, 70.0f, 1000.0f, 0.15f);
        if (hz > 0) vals.push_back (1200.0f * std::log2 (hz / 440.0f));
    }
    if (vals.size() < 2) return -1.0f;
    double m = 0; for (auto v : vals) m += v; m /= (double) vals.size();
    double var = 0; for (auto v : vals) var += (v - m) * (v - m);
    return (float) std::sqrt (var / (double) vals.size());
}

int main()
{
    int failures = 0;
    std::array<bool, 12> cMajor {};
    for (int n : { 0, 2, 4, 5, 7, 9, 11 }) cMajor[(size_t) n] = true;
    std::array<bool, 12> chromatic; chromatic.fill (true);

    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        // Segmentos: A3 +35c con vibrato, C4 -40c, E4 +45c (todos en Do mayor)
        const auto voice = makeVoice (sr, { { 2.0, 57.35 }, { 2.0, 59.60 }, { 2.0, 64.45 } }, { 57.35, 59.60, 64.45 }, 12.0);
        int latency = 0;
        const auto out = run (voice, sr, cMajor, 0.0f, latency);

        const int seg = (int) (2.0 * sr);
        const double expected[3] = { 57.0, 60.0, 64.0 };
        for (int s = 0; s < 3; ++s)
        {
            const float inM  = measureMidi (voice, sr, s * seg + seg / 4, seg / 2);
            const float outM = measureMidi (out,   sr, s * seg + seg / 4, seg / 2);
            const float err = (outM - (float) expected[s]) * 100.0f;
            const bool ok = std::abs (err) < 12.0f;
            failures += ok ? 0 : 1;
            std::printf ("%s sr %6.0f seg %d: in %6.2f -> out %6.2f (target %.0f, error %+5.1f c)  latency %.1f ms\n",
                         ok ? "ok  " : "FAIL", sr, s, inM, outM, expected[s], err, latency * 1000.0 / sr);
        }

        // Nivel: la salida debe tener un volumen parecido a la entrada
        double ein = 0, eout = 0;
        for (int i = seg / 4; i < 3 * seg - seg / 4; ++i) { ein += voice[(size_t) i] * voice[(size_t) i]; eout += out[(size_t) i] * out[(size_t) i]; }
        const double ratioDb = 10.0 * std::log10 (eout / ein);
        const bool levelOk = std::abs (ratioDb) < 2.0;
        failures += levelOk ? 0 : 1;
        std::printf ("%s level change %+.2f dB\n", levelOk ? "ok  " : "FAIL", ratioDb);

        // Cromático: A3 +35c -> A3
        const auto out2 = run (voice, sr, chromatic, 0.0f, latency);
        const float m = measureMidi (out2, sr, seg / 4, seg / 2);
        const bool okC = std::abs (m - 57.0f) * 100.0f < 12.0f;
        failures += okC ? 0 : 1;
        std::printf ("%s chromatic: out %.2f (target 57)\n", okC ? "ok  " : "FAIL", m);
    }

    // Voz aguda (soprano): C5 +35c, E5 +30c, A5 +40c, con vibrato -> error y estabilidad
    for (double sr : { 44100.0, 48000.0 })
    {
        const auto voice = makeVoice (sr, { { 1.5, 72.35 }, { 1.5, 76.30 }, { 1.5, 81.40 } }, { 72.35, 76.30, 81.40 }, 10.0);
        int latency = 0;
        const auto out = run (voice, sr, cMajor, 0.0f, latency, 0.0f, 0); // Soprano
        const int seg = (int) (1.5 * sr);
        const double expected[3] = { 72.0, 76.0, 81.0 };
        for (int s = 0; s < 3; ++s)
        {
            const float outM = measureMidi (out, sr, s * seg + seg / 4, seg / 2);
            const float spread = pitchSpreadCents (out, sr, s * seg + seg / 4, seg / 2);
            const float err = (outM - (float) expected[s]) * 100.0f;
            const bool ok = std::abs (err) < 6.0f && spread < 6.0f;
            failures += ok ? 0 : 1;
            std::printf ("%s soprano sr %6.0f: out %6.2f (target %.0f, error %+5.1f c, wobble %.1f c)  latency %.1f ms\n",
                         ok ? "ok  " : "FAIL", sr, outM, expected[s], err, spread, latency * 1000.0 / sr);
        }
    }

    // Voz grave (Low Male): E2 +30c, G2 +40c, A2 +35c  (82-110 Hz)
    for (double sr : { 44100.0, 48000.0 })
    {
        const auto voice = makeVoice (sr, { { 1.5, 40.30 }, { 1.5, 43.40 }, { 1.5, 45.35 } }, { 40.30, 43.40, 45.35 }, 10.0);
        int latency = 0;
        const auto out = run (voice, sr, cMajor, 0.0f, latency, 0.0f, 2);
        const int seg = (int) (1.5 * sr);
        const double expected[3] = { 40.0, 43.0, 45.0 };
        for (int s = 0; s < 3; ++s)
        {
            const float outM = measureMidi (out, sr, s * seg + seg / 4, seg / 2);
            const float err = (outM - (float) expected[s]) * 100.0f;
            const bool ok = std::abs (err) < 8.0f;
            failures += ok ? 0 : 1;
            std::printf ("%s low male sr %6.0f: out %6.2f (target %.0f, error %+5.1f c)  latency %.1f ms\n",
                         ok ? "ok  " : "FAIL", sr, outM, expected[s], err, latency * 1000.0 / sr);
        }
    }

    // Salto real de octava (A3 -> A2 -> A3): la protección contra "voz rota" no debe impedirlo
    {
        const double sr = 48000.0;
        const auto voice = makeVoice (sr, { { 0.8, 57.2 }, { 0.8, 45.2 }, { 0.8, 57.2 } }, { 57.2, 45.2, 57.2 }, 0.0);
        int latency = 0;
        const auto out = run (voice, sr, cMajor, 0.0f, latency);
        const int seg = (int) (0.8 * sr);
        for (int s = 0; s < 3; ++s)
        {
            const float exp = s == 1 ? 45.0f : 57.0f;
            const float m = measureMidi (out, sr, s * seg + (int) (0.2 * sr), (int) (0.5 * sr));
            const bool ok = std::abs (m - exp) * 100.0f < 10.0f;
            failures += ok ? 0 : 1;
            std::printf ("%s octave leap seg %d: out %.2f (target %.0f)\n", ok ? "ok  " : "FAIL", s, m, exp);
        }
    }

    // Sin escala (todo false): no corrige
    {
        const double sr = 44100.0;
        const auto voice = makeVoice (sr, { { 2.0, 57.35 } }, { 57.35 }, 0.0);
        int latency = 0;
        const auto out = run (voice, sr, {}, 0.0f, latency);
        const float m = measureMidi (out, sr, (int) (0.5 * sr), (int) sr);
        const bool ok = std::abs (m - 57.35f) * 100.0f < 6.0f;
        failures += ok ? 0 : 1;
        std::printf ("%s no-scale passthrough: out %.2f (input 57.35)\n", ok ? "ok  " : "FAIL", m);
    }

    // Humanize: en una nota larga con vibrato fuerte, el vibrato debe sobrevivir con humanize
    // y quedar aplanado sin él; las notas cortas desafinadas se siguen corrigiendo.
    {
        const double sr = 44100.0;
        std::array<bool, 12> cMaj {};
        for (int n : { 0, 2, 4, 5, 7, 9, 11 }) cMaj[(size_t) n] = true;
        const auto voice = makeVoice (sr, { { 2.5, 57.25 } }, { 57.25 }, 40.0);  // A3 +25c con vibrato fuerte
        int latency = 0;
        const auto hard = run (voice, sr, cMaj, 0.0f, latency, 0.0f);
        const auto human = run (voice, sr, cMaj, 0.0f, latency, 1.0f);
        const int a = (int) (0.8 * sr), len = (int) (1.4 * sr);
        const float sIn = pitchSpreadCents (voice, sr, a, len);
        const float sHard = pitchSpreadCents (hard, sr, a, len);
        const float sHuman = pitchSpreadCents (human, sr, a, len);
        const float centreHuman = (measureMidi (human, sr, a, len) - 57.0f) * 100.0f;
        const bool ok = sHard < 0.5f * sIn && sHuman > 0.6f * sIn && std::abs (centreHuman) < 6.0f;
        failures += ok ? 0 : 1;
        std::printf ("%s humanize long note: vibrato input %.1f c, hard-tune %.1f c, humanize %.1f c; humanize note centre %+.1f c (input +25 c)\n",
                     ok ? "ok  " : "FAIL", sIn, sHard, sHuman, centreHuman);

        // Notas cortas (0.3 s) desafinadas +40 c: con humanize 100 % se corrigen igual
        std::vector<std::pair<double, double>> segs;
        std::vector<double> ends;
        const double notes[] = { 60.40, 62.40, 64.40, 65.40, 67.40, 69.40 };
        for (auto n : notes) { segs.push_back ({ 0.3, n }); ends.push_back (n); }
        const auto shortVoice = makeVoice (sr, segs, ends, 0.0);
        const auto shortOut = run (shortVoice, sr, cMaj, 0.0f, latency, 1.0f);
        float worst = 0.0f;
        for (int i = 0; i < 6; ++i)
        {
            const int st = (int) ((0.3 * i + 0.12) * sr);
            const float m = measureMidi (shortOut, sr, st, (int) (0.17 * sr) + 2048);
            worst = std::max (worst, std::abs (m - (float) std::round (notes[i])) * 100.0f);
        }
        const bool okShort = worst < 15.0f;
        failures += okShort ? 0 : 1;
        std::printf ("%s humanize short notes: worst error %.1f c\n", okShort ? "ok  " : "FAIL", worst);
    }

    // Baja latencia: voces medias (G3 a E5) a 44.1/48/96 kHz, latencia ~8 ms
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        const auto voice = makeVoice (sr, { { 1.5, 55.35 }, { 1.5, 59.60 }, { 1.5, 64.45 }, { 1.5, 76.3 } }, { 55.35, 59.60, 64.45, 76.3 }, 12.0);
        int latency = 0;
        const auto out = run (voice, sr, cMajor, 0.0f, latency, 0.0f, 1, true);
        const int seg = (int) (1.5 * sr);
        const double expected[4] = { 55.0, 60.0, 64.0, 76.0 };
        for (int s = 0; s < 4; ++s)
        {
            const float outM = measureMidi (out, sr, s * seg + seg / 4, seg / 2);
            const float err = (outM - (float) expected[s]) * 100.0f;
            const bool ok = std::abs (err) < 12.0f && latency * 1000.0 / sr < 10.0;
            failures += ok ? 0 : 1;
            std::printf ("%s low latency sr %6.0f seg %d: out %6.2f (target %.0f, error %+5.1f c)  latency %.1f ms\n",
                         ok ? "ok  " : "FAIL", sr, s, outM, expected[s], err, latency * 1000.0 / sr);
        }
    }

    // MIX parcial: corrige una parte del camino y suena UNA sola voz (sin efecto doblado)
    {
        const double sr = 48000.0;
        const auto voice = makeVoice (sr, { { 2.0, 57.40 } }, { 57.40 }, 0.0);   // A3 +40 c
        for (float mix : { 0.5f, 0.25f })
        {
            int latency = 0;
            const auto out = run (voice, sr, cMajor, 0.0f, latency, 0.0f, 1, false, mix);
            const float m = measureMidi (out, sr, (int) (0.5 * sr), (int) (1.0 * sr));
            const float expected = 57.40f - 0.40f * mix;
            // Una sola voz: el tono se mantiene estable (dos voces mezcladas harían batir el detector)
            const float spread = pitchSpreadCents (out, sr, (int) (0.5 * sr), (int) (1.0 * sr));
            const bool ok = std::abs (m - expected) * 100.0f < 4.0f && spread < 3.0f;
            failures += ok ? 0 : 1;
            std::printf ("%s mix %.0f%%: out %.3f (expected %.3f), pitch spread %.1f c\n", ok ? "ok  " : "FAIL", mix * 100.0f, m, expected, spread);
        }
    }

    // Enlace: escribir y leer un canal
    {
        EazyLink::Connection writer, reader;
        EazyLink::Data d; d.valid = true; d.tonic = 9; d.minor = true; d.tuningCents = 4.5f; d.bpm = 128.0f;
        writer.write (3, d);
        EazyLink::Data r;
        const bool ok = reader.read (3, r) && r.valid && r.tonic == 9 && r.minor && std::abs (r.bpm - 128.0f) < 0.01f;
        failures += ok ? 0 : 1;
        std::printf ("%s link channel C: %s\n", ok ? "ok  " : "FAIL", EazyLink::linkFile().getFullPathName().toRawUTF8());
    }

    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL PASSED" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}

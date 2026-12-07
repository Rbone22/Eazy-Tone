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

static std::vector<float> run (const std::vector<float>& in, double sr, const std::array<bool, 12>& scale, float retuneMs, int& latency)
{
    PitchCorrector pc;
    pc.prepare (sr, 1);
    pc.setScale (scale);
    pc.setRetuneMs (retuneMs);
    pc.setMix (1.0f);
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

#include "PitchCorrector.h"
#include <cmath>

namespace
{
    float hzToMidi (float hz, float ref) { return 69.0f + 12.0f * std::log2 (hz / ref); }
}

void PitchCorrector::prepare (double sampleRate, int numChannels)
{
    sr = sampleRate > 0 ? sampleRate : 44100.0;
    numCh = juce::jlimit (1, 2, numChannels);
    wetStep = (float) (1.0 - std::exp (-1.0 / (0.01 * sr)));   // ~10 ms

    // Búferes de análisis dimensionados para el rango más grave (55 Hz); cada tipo de voz usa una parte
    const int compare = juce::jmax (512, (int) std::lround (512.0 * sr / 48000.0));
    const int maxWindow = (int) std::ceil (sr / 55.0) + compare + 2;
    hop = sr <= 50000.0 ? 128 : (sr <= 100000.0 ? 256 : 512);

    fftOrder = 1;
    while ((1 << fftOrder) < 2 * maxWindow) ++fftOrder;
    fftSize = 1 << fftOrder;
    fft = std::make_unique<juce::dsp::FFT> (fftOrder);

    frame.assign ((size_t) maxWindow, 0.0f);
    spec.assign ((size_t) fftSize * 2, 0.0f);
    spec2.assign ((size_t) fftSize * 2, 0.0f);
    diff.assign ((size_t) maxWindow + 2, 0.0f);
    energy.assign ((size_t) maxWindow + 1, 0.0f);

    inMono.assign (bufSize, 0.0f);
    acc.assign (bufSize, 0.0f);
    for (auto& d : dry) d.assign (bufSize, 0.0f);
    track.assign (trackSize, 0.0f);
    markPos.assign (markSize, 0);
    markPeriod.assign (markSize, (float) defaultPeriod);

    for (auto& h : histIn) h.store (-1.0f);
    for (auto& h : histOut) h.store (-1.0f);

    lowLatency = pendingLowLatency.load();
    applyVoiceType (pendingVoiceType.load());
}

juce::Range<float> PitchCorrector::voiceRangeHz (int type)
{
    switch (type)
    {
        case 0:  return { 150.0f, 1200.0f };  // Soprano
        case 2:  return { 60.0f, 500.0f };    // Low Male
        case 3:  return { 58.0f, 1200.0f };   // Instrument
        default: return { 85.0f, 900.0f };    // Alto / Tenor
    }
}

void PitchCorrector::applyVoiceType (int type)
{
    voiceType = type;
    const auto range = voiceRangeHz (type);
    const int compare = juce::jmax (512, (int) std::lround (512.0 * sr / 48000.0));
    maxPeriod = (int) std::ceil (sr / range.getStart());
    minPeriod = juce::jmax (8, (int) (sr / range.getEnd()));
    window = maxPeriod + compare;
    defaultPeriod = (int) (sr / std::sqrt (range.getStart() * range.getEnd()));
    latency = window / 2 + 2 * maxPeriod;
    if (lowLatency)
    {
        // Grano limitado a +-llHalf: con el solape trapezoidal cubre periodos de hasta 2*llHalf
        // (Alto/Tenor: >= 125 Hz). Latencia fija = 2 * llHalf.
        const float minHz = type == 0 ? 150.0f : type == 2 ? 80.0f : type == 3 ? 110.0f : 125.0f;
        llHalf = juce::jmax (16, (int) std::ceil (sr / (2.0 * minHz)));
        latency = 2 * llHalf + 2;
    }
    reset();
}

void PitchCorrector::reset()
{
    std::fill (inMono.begin(), inMono.end(), 0.0f);
    std::fill (acc.begin(), acc.end(), 0.0f);
    for (auto& d : dry) std::fill (d.begin(), d.end(), 0.0f);
    std::fill (track.begin(), track.end(), 0.0f);
    now = 0;
    latestTrackIndex = -1;
    marksWritten = markSearch = 0;
    nextAnalysisMark = 0.0;
    nextSynthMark = (double) maxPeriod;
    shift = 0.0f;
    lastHistIndex = -1;
    currentTarget = -1000;
    lastF0 = 0.0f;
    octaveHold = 0;
    recentF0.fill (0.0f);
    stableMidi = 0.0f;
    meterIn = meterTarget = meterOut = -1.0f;
    wetGain = mix > 0.001f ? 1.0f : 0.0f;
}

//==============================================================================
float PitchCorrector::detectPitch (const float* x, int n, double sampleRate, float minHz, float maxHz, float threshold)
{
    // Versión directa (sin FFT) para pruebas y uso offline
    const int tauMax = juce::jmin (n / 2, (int) (sampleRate / minHz));
    const int tauMin = juce::jmax (2, (int) (sampleRate / maxHz));
    std::vector<float> d ((size_t) tauMax + 2, 0.0f);

    for (int tau = 1; tau <= tauMax + 1 && tau < n; ++tau)
    {
        double s = 0.0;
        for (int j = 0; j + tau < n; ++j)
        {
            const double v = x[j] - x[j + tau];
            s += v * v;
        }
        d[(size_t) juce::jmin (tau, tauMax + 1)] = (float) s;
    }

    double running = 0.0;
    std::vector<float> cm ((size_t) tauMax + 2, 1.0f);
    for (int tau = 1; tau <= tauMax + 1; ++tau)
    {
        running += d[(size_t) tau];
        cm[(size_t) tau] = running > 0 ? (float) (d[(size_t) tau] * tau / running) : 1.0f;
    }

    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        if (cm[(size_t) tau] < threshold)
        {
            while (tau + 1 <= tauMax && cm[(size_t) tau + 1] < cm[(size_t) tau]) ++tau;
            const float a = cm[(size_t) tau - 1], b = cm[(size_t) tau], c = cm[(size_t) tau + 1];
            const float den = a - 2.0f * b + c;
            const float off = std::abs (den) > 1e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den) : 0.0f;
            return (float) (sampleRate / (tau + off));
        }
    }
    return 0.0f;
}

void PitchCorrector::analysePitch()
{
    // Ventana más reciente [now - window, now)
    double rms = 0.0;
    for (int i = 0; i < window; ++i)
    {
        const float v = inMono[(size_t) ((now - window + i) & bufMask)];
        frame[(size_t) i] = v;
        rms += (double) v * v;
    }
    rms = std::sqrt (rms / window);

    float period = 0.0f;

    if (rms > 0.003) // ~ -50 dBFS
    {
        // Correlación cruzada exacta r_W(tau) = sum_{j<W} x_j x_{j+tau} con FFT:
        // A = FFT(primeros W valores), B = FFT(ventana completa), r = IFFT(conj(A) * B)
        const int W = window - maxPeriod; // longitud de comparación fija
        std::fill (spec.begin(), spec.end(), 0.0f);
        std::fill (spec2.begin(), spec2.end(), 0.0f);
        std::copy (frame.begin(), frame.begin() + W, spec.begin());
        std::copy (frame.begin(), frame.end(), spec2.begin());
        fft->performRealOnlyForwardTransform (spec.data(), true);
        fft->performRealOnlyForwardTransform (spec2.data(), true);
        for (int k = 0; k <= fftSize / 2; ++k)
        {
            const float ar = spec[(size_t) (2 * k)], ai = spec[(size_t) (2 * k + 1)];
            const float br = spec2[(size_t) (2 * k)], bi = spec2[(size_t) (2 * k + 1)];
            spec[(size_t) (2 * k)] = ar * br + ai * bi;
            spec[(size_t) (2 * k + 1)] = ar * bi - ai * br;
        }
        for (int k = fftSize / 2 + 1; k < fftSize; ++k) // espejo conjugado
        {
            spec[(size_t) (2 * k)] = spec[(size_t) (2 * (fftSize - k))];
            spec[(size_t) (2 * k + 1)] = -spec[(size_t) (2 * (fftSize - k) + 1)];
        }
        fft->performRealOnlyInverseTransform (spec.data());

        // Energías acumuladas
        energy[0] = 0.0f;
        for (int i = 0; i < window; ++i)
            energy[(size_t) i + 1] = energy[(size_t) i] + frame[(size_t) i] * frame[(size_t) i];

        const float e1 = energy[(size_t) W] - energy[0];
        const float norm = std::abs (spec[0]) > 1e-12f ? e1 / spec[0] : 1.0f; // r_W(0) == e1
        auto diffAt = [&] (int tau)
        {
            const float e2 = energy[(size_t) (W + tau)] - energy[(size_t) tau];
            return juce::jmax (0.0f, e1 + e2 - 2.0f * spec[(size_t) tau] * norm);
        };

        double running = 0.0;
        int found = -1;
        diff[0] = 1.0f;
        for (int tau = 1; tau <= maxPeriod; ++tau)
        {
            const float d = diffAt (tau);
            running += d;
            diff[(size_t) tau] = running > 0 ? (float) (d * tau / running) : 1.0f;
        }

        for (int tau = minPeriod; tau < maxPeriod; ++tau)
        {
            if (diff[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < maxPeriod && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                found = tau;
                break;
            }
        }

        // Continuidad de octava: si la voz "se rompe" (fry/esfuerzo al subir) aparece un periodo doble
        // o mitad del anterior; si el periodo anterior sigue siendo un buen candidato, se mantiene.
        if (found > 0 && lastF0 > 0.0f)
        {
            auto localMin = [&] (float around)
            {
                const int lo = juce::jmax (minPeriod, (int) (around * 0.94f)), hi = juce::jmin (maxPeriod - 1, (int) (around * 1.06f) + 1);
                int best = -1;
                for (int t = lo; t <= hi; ++t)
                    if (best < 0 || diff[(size_t) t] < diff[(size_t) best]) best = t;
                return best;
            };
            const float r = (float) found / lastF0;
            bool held = false;
            if (r > 1.8f && r < 2.25f && octaveHold < 40)   // salto de octava abajo (máx. ~100 ms seguidos)
            {
                const int alt = localMin ((float) found * 0.5f);
                if (alt > minPeriod && diff[(size_t) alt] < 0.4f)
                {
                    found = alt;
                    held = true;
                }
            }
            octaveHold = held ? octaveHold + 1 : 0;
        }

        if (found > minPeriod && found < maxPeriod)
        {
            const float a = diff[(size_t) found - 1], b = diff[(size_t) found], c = diff[(size_t) found + 1];
            const float den = a - 2.0f * b + c;
            const float off = std::abs (den) > 1e-9f ? juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den) : 0.0f;
            period = (float) found + off;
        }
    }

    lastF0 = period;   // periodo de la trama anterior (0 = sin voz)

    // Mediana de 3 para quitar saltos de octava aislados
    recentF0[0] = recentF0[1];
    recentF0[1] = recentF0[2];
    recentF0[2] = period;
    if (recentF0[0] > 0 && recentF0[1] > 0 && recentF0[2] > 0)
    {
        auto s = recentF0;
        std::sort (s.begin(), s.end());
        period = s[1];
    }

    const juce::int64 centre = now - window / 2;
    const juce::int64 idx = centre / hop;
    for (juce::int64 k = latestTrackIndex + 1; k <= idx; ++k)
        track[(size_t) (k & trackMask)] = period;
    latestTrackIndex = idx;

}

float PitchCorrector::periodAt (juce::int64 time) const
{
    if (latestTrackIndex < 0)
        return 0.0f;
    const juce::int64 idx = juce::jlimit ((juce::int64) juce::jmax ((juce::int64) 0, latestTrackIndex - trackSize + 1), latestTrackIndex, time / hop);
    return track[(size_t) (idx & trackMask)];
}

int PitchCorrector::chooseTarget (float midi)
{
    bool any = false;
    for (auto b : scale) any = any || b;
    if (! any)
        return -1000;

    auto allowed = [this] (int note) { return scale[(size_t) (((note % 12) + 12) % 12)]; };

    // Histéresis con ancla: mientras el centro de la voz no se mueva (vibrato, voz entre dos notas) se
    // mantiene la nota; si el centro se desplaza de verdad (cambio de nota), se elige la más cercana.
    if (currentTarget > -1000 && allowed (currentTarget))
    {
        const float dist = std::abs (midi - (float) currentTarget);
        const bool centreMoved = std::abs (midi - anchorMidi) > anchorMove;
        if (dist < anchorFollow)
            anchorMidi = midi;   // el centro sigue dentro de la nota: el ancla lo acompaña
        if (dist < (centreMoved ? 0.5f : hyster))
            return currentTarget;
    }

    int best = (int) std::round (midi);
    for (int d = 0; d <= 6; ++d)
    {
        const int lo = (int) std::floor (midi) - d, hi = (int) std::ceil (midi) + d;
        const bool okLo = allowed (lo), okHi = allowed (hi);
        if (okLo || okHi)
        {
            if (okLo && okHi) best = (midi - (float) lo) <= ((float) hi - midi) ? lo : hi;
            else best = okLo ? lo : hi;
            break;
        }
    }
    currentTarget = best;
    anchorMidi = midi;
    return best;
}

void PitchCorrector::placeGrain()
{
    const juce::int64 s = (juce::int64) std::llround (nextSynthMark);

    // Marca de análisis más cercana a s (las posiciones de marca están en 1/256 de muestra)
    auto markTime = [this] (juce::int64 m) { return (double) markPos[(size_t) (m & markMask)] / 256.0; };
    while (markSearch + 1 < marksWritten
           && std::abs (markTime (markSearch + 1) - (double) s) <= std::abs (markTime (markSearch) - (double) s))
        ++markSearch;

    double aPos = (double) s;
    float Pf = (float) defaultPeriod;
    if (markSearch < marksWritten && marksWritten > 0)
    {
        aPos = markTime (markSearch);
        Pf = markPeriod[(size_t) (markSearch & markMask)];
    }
    const juce::int64 a = (juce::int64) std::floor (aPos);
    const float aFrac = (float) (aPos - (double) a);
    const int P = juce::jmax (2, (int) std::lround (Pf));
    const bool voiced = periodAt (a) > 0.0f;

    float ratio = std::pow (2.0f, shift / 12.0f);
    const double spacing = juce::jmax (4.0, (double) Pf / ratio);
    const float dt = (float) (spacing / sr);

    // Desplazamiento objetivo
    float desired = 0.0f;
    float effRetune = retuneMs;
    if (voiced && enabled)
    {
        const float midi = hzToMidi ((float) (sr / Pf), referenceHz);

        // Estabilizador de nota: la nota objetivo se elige con el CENTRO de la voz (filtrada), no con cada
        // instante, para que el vibrato o una voz entre dos notas no haga saltar la corrección de una nota
        // a otra ("trino" falso). Los saltos reales (más de ~1 semitono) se siguen al momento.
        // Si hay vibrato (la voz oscila alrededor de un centro) el centro se filtra más; en una nota recta
        // o recién empezada se sigue rápido, así los cambios de nota reales no llegan tarde.
        if (stableMidi <= 0.0f || std::abs (midi - stableMidi) > stabJump)
        {
            stableMidi = slowCentre = midi;
            vibAmount = 0.0f;
        }
        else
        {
            slowCentre += (midi - slowCentre) * (1.0f - std::exp (-dt / 0.08f));
            const float dev = std::abs (midi - slowCentre);
            if (dev > 0.6f) { slowCentre = midi; vibAmount *= 0.5f; }   // escalón, no vibrato
            else vibAmount += (dev - vibAmount) * (1.0f - std::exp (-dt / 0.12f));
            const float tau = juce::jmap (juce::jlimit (0.0f, 1.0f, (vibAmount - 0.04f) / 0.12f), 0.008f, stabTau);
            stableMidi += (midi - stableMidi) * (1.0f - std::exp (-dt / tau));
        }
        const int target = chooseTarget (stableMidi);

        // Humanize: en notas sostenidas se corrige el CENTRO de la nota (media lenta) en lugar de cada
        // instante, así el vibrato y la expresión se conservan pero la nota queda exactamente afinada.
        float ramp = 0.0f;
        if (target > -1000 && target != heldTarget)
        {
            heldTarget = target;
            noteStart = s;
            centreMidi = midi;
        }
        const float heldMs = (float) (s - noteStart) * 1000.0f / (float) sr;
        // Al empezar la nota el centro sigue rápido a la voz (salida del glissando), luego se vuelve lento
        centreMidi += (midi - centreMidi) * (1.0f - std::exp (-dt / (heldMs < 90.0f ? 0.02f : 0.12f)));
        if (humanize > 0.0f && target > -1000)
        {
            ramp = juce::jlimit (0.0f, 1.0f, (heldMs - 90.0f) / 200.0f);
            ramp = ramp * ramp * (3.0f - 2.0f * ramp) * humanize;
            effRetune += 40.0f * ramp; // transición suave hacia el modo "centro"
        }
        const float measured = midi + (centreMidi - midi) * ramp;

        // MIX = cuánta corrección se aplica (100 % = a la nota, 50 % = la mitad del camino). Suena una
        // sola voz: no se mezcla la original con la afinada (eso daba un efecto de voz doblada).
        if (target > -1000)
            desired = juce::jlimit (-6.0f, 6.0f, (float) target - measured) * mix;

        // Transiciones naturales: al empezar una nota la corrección entra poco a poco (curva suave) en
        // lugar de "engancharse" de golpe, así se conserva el deslizamiento natural entre notas y no
        // suena robótico. En Hard Tune (RETUNE 0 ms) no se toca: ahí el salto seco es el efecto buscado.
        if (target > -1000 && retuneMs > 0.5f)
        {
            const float glideMs = juce::jmin (90.0f, 35.0f + retuneMs);
            float trans = juce::jlimit (0.0f, 1.0f, heldMs / glideMs);
            trans = trans * trans * (3.0f - 2.0f * trans);
            desired *= 0.35f + 0.65f * trans;
            effRetune = juce::jmax (effRetune, retuneMs + 0.6f * glideMs * (1.0f - trans));
        }
        meterIn = midi;
        meterTarget = target > -1000 ? (float) target : midi;
    }
    else
    {
        meterIn = -1.0f;
        meterTarget = -1.0f;
        if (! voiced) { currentTarget = -1000; heldTarget = -1000; stableMidi = 0.0f; }
    }

    const float alpha = effRetune <= 0.5f ? 1.0f : 1.0f - std::exp (-dt * 1000.0f / effRetune);
    shift += (desired - shift) * alpha;
    ratio = std::pow (2.0f, shift / 12.0f);
    meterOut = voiced ? meterIn.load() + shift : -1.0f;

    // Historial para la interfaz (alineado con la salida, un punto por hop)
    if (s / hop != lastHistIndex)
    {
        lastHistIndex = s / hop;
        const float pf = periodAt (a);
        const float inMidi = pf > 0 ? hzToMidi ((float) (sr / pf), referenceHz) : -1.0f;
        const int w = histWrite.load();
        histIn[(size_t) w].store (inMidi);
        histOut[(size_t) w].store (inMidi >= 0 ? inMidi + shift : -1.0f);
        histWrite.store ((w + 1) % historySize);
    }

    // Grano de 2P con ventana Hann, normalizado por la densidad de solape.
    // Baja latencia: grano de como mucho +-llHalf. Si la separación entre granos es mayor que medio grano,
    // ventana trapezoidal cuyas rampas se solapan justo con las del grano vecino (suma constante).
    const double synthSpacing = (double) Pf / ratio;
    int G = P;
    float gain = 1.0f / ratio, ramp = (float) P;
    if (lowLatency && P > llHalf)
    {
        G = llHalf;
        const float S = (float) synthSpacing;
        if (S <= (float) G) { gain = S / (float) G; ramp = (float) G; }
        else { gain = 1.0f; ramp = juce::jmax (0.3f * (float) G, 2.0f * (float) G - S); }
    }
    for (int k = -G; k < G; ++k)
    {
        float w;
        if (ramp >= (float) G)
            w = 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) k / (float) G));
        else
        {
            const float d = (float) G - std::abs ((float) k);   // distancia al borde del grano
            w = d >= ramp ? 1.0f : 0.5f * (1.0f - std::cos (juce::MathConstants<float>::pi * d / ramp));
        }
        // Lectura con interpolación lineal en la posición fraccional de la marca
        const float x0 = inMono[(size_t) ((a + k) & bufMask)], x1 = inMono[(size_t) ((a + k + 1) & bufMask)];
        acc[(size_t) ((s + k) & bufMask)] += (x0 + (x1 - x0) * aFrac) * w * gain;
    }

    nextSynthMark += synthSpacing;
}

void PitchCorrector::process (float* const* channels, int numChannels, int numSamples)
{
    if (fft == nullptr || numChannels <= 0)
        return;

    if (pendingVoiceType.load() != voiceType || pendingLowLatency.load() != lowLatency)
    {
        lowLatency = pendingLowLatency.load();
        applyVoiceType (pendingVoiceType.load());
    }

    const int chans = juce::jmin (numChannels, 2);
    const float monoGain = 1.0f / (float) chans;

    for (int i = 0; i < numSamples; ++i)
    {
        float m = 0.0f;
        for (int ch = 0; ch < chans; ++ch)
        {
            const float v = channels[ch][i];
            dry[(size_t) ch][(size_t) (now & bufMask)] = v;
            m += v;
        }
        inMono[(size_t) (now & bufMask)] = m * monoGain;
        ++now;

        if (now >= window && (now % hop) == 0)
            analysePitch();

        // Marcas de análisis hasta donde hay pista de tono
        // En baja latencia las marcas llegan hasta casi "ahora" (con el último periodo detectado)
        const double trackLimit = lowLatency ? (double) (now - llHalf) : (double) ((latestTrackIndex + 1) * hop);
        while (nextAnalysisMark < trackLimit)
        {
            const float p = periodAt ((juce::int64) nextAnalysisMark);
            // Periodo fraccional: con voces agudas (periodos cortos) redondear a muestras enteras desafina y hace temblar la nota
            const float P = p > 0.0f ? juce::jlimit ((float) minPeriod, (float) maxPeriod, p) : (float) defaultPeriod;
            markPos[(size_t) (marksWritten & markMask)] = (juce::int64) std::llround (nextAnalysisMark * 256.0); // posición en 1/256 de muestra
            markPeriod[(size_t) (marksWritten & markMask)] = P;
            ++marksWritten;
            nextAnalysisMark += P;
            if (marksWritten - markSearch > markSize - 16)
                markSearch = marksWritten - markSize + 16;
        }

        // Tiempo de salida (retrasado 'latency')
        const juce::int64 out = now - 1 - latency;
        if (out < 0)
        {
            for (int ch = 0; ch < numChannels; ++ch) channels[ch][i] = 0.0f;
            continue;
        }

        const int lookahead = lowLatency ? llHalf : maxPeriod;
        while (nextSynthMark - lookahead <= (double) out)
            placeGrain();

        // Con MIX en 0 % (o el plugin apagado) sale la voz original exacta; fundido corto al cambiar
        wetGain += ((mix > 0.001f ? 1.0f : 0.0f) - wetGain) * wetStep;
        const float wet = acc[(size_t) (out & bufMask)];
        acc[(size_t) (out & bufMask)] = 0.0f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            const float d = dry[(size_t) juce::jmin (ch, chans - 1)][(size_t) (out & bufMask)];
            channels[ch][i] = d + (wet - d) * wetGain;
        }
    }
}

int PitchCorrector::getHistory (float* in, float* out, int maxPoints) const
{
    const int n = juce::jmin (maxPoints, historySize);
    const int w = histWrite.load();
    for (int i = 0; i < n; ++i)
    {
        const int idx = (w - n + i + historySize) % historySize;
        in[i] = histIn[(size_t) idx].load();
        out[i] = histOut[(size_t) idx].load();
    }
    return n;
}

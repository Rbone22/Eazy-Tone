#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <vector>

/**
    Corrección de afinación en tiempo real para voces (monofónico).

      - Detección de tono: YIN (diferencia calculada con FFT) cada 'hop' muestras.
      - Corrección: TD-PSOLA. Se extraen granos de dos periodos alineados con el periodo
        de la voz y se recolocan con el periodo de la nota objetivo. Conserva los formantes
        (el timbre) en correcciones pequeñas y medianas.
      - Nota objetivo: la nota más cercana permitida por la escala, con histéresis.
      - Velocidad de corrección (retune): suavizado del desplazamiento en ms (0 = instantáneo).

    Latencia fija (getLatencySamples), que el DAW compensa automáticamente.
*/
class PitchCorrector
{
public:
    void prepare (double sampleRate, int numChannels);
    void reset();

    /** Notas permitidas (12 clases de altura). Todo false = no corrige. */
    void setScale (const std::array<bool, 12>& allowed) noexcept { scale = allowed; }
    void setRetuneMs (float ms) noexcept       { retuneMs = juce::jmax (0.0f, ms); }
    /** Humanize 0..1: en notas largas suaviza la corrección para conservar el vibrato
        y la expresión natural; las notas cortas se siguen corrigiendo con RETUNE. */
    /** Tipo de voz: 0 Soprano, 1 Alto/Tenor, 2 Low Male, 3 Instrument. Ajusta el rango de detección
        (evita errores de octava) y la ventana de análisis; cambia la latencia. Se aplica en process(). */
    void setVoiceType (int type) noexcept      { pendingVoiceType = juce::jlimit (0, 3, type); }
    int getVoiceType() const noexcept          { return voiceType; }
    static juce::Range<float> voiceRangeHz (int type);
    /** Baja latencia (para grabar escuchándote): granos más cortos y la última nota detectada, ~8 ms en
        voces medias en vez de ~35 ms. Calidad algo menor en voces muy graves. Se aplica en process(). */
    void setLowLatency (bool on) noexcept      { pendingLowLatency = on; }
    bool isLowLatency() const noexcept         { return lowLatency; }
    void setHumanize (float amount) noexcept   { humanize = juce::jlimit (0.0f, 1.0f, amount); }
    void setMix (float m) noexcept             { mix = juce::jlimit (0.0f, 1.0f, m); }
    void setReferenceHz (float a4) noexcept    { referenceHz = juce::jlimit (400.0f, 480.0f, a4); }
    void setEnabled (bool e) noexcept          { enabled = e; }

    void process (float* const* channels, int numChannels, int numSamples);

    int getLatencySamples() const noexcept { return latency; }
    double getLatencyMs() const noexcept { return latency * 1000.0 / sr; }

    // Medidores para la interfaz (MIDI fraccional; < 0 = sin voz)
    struct Meter { float inputMidi = -1.0f, targetMidi = -1.0f, outputMidi = -1.0f; };
    Meter getMeter() const noexcept { return { meterIn.load(), meterTarget.load(), meterOut.load() }; }

    /** Historial (para la gráfica): pares entrada/salida en MIDI, ~172 por segundo. */
    static constexpr int historySize = 1024;
    int getHistory (float* in, float* out, int maxPoints) const;

    /** Detector YIN independiente (también lo usan las pruebas). Devuelve Hz o 0 si no hay tono. */
    static float detectPitch (const float* x, int n, double sampleRate, float minHz, float maxHz, float threshold = 0.15f);

private:
    void applyVoiceType (int type);
    void analysePitch();
    float periodAt (juce::int64 time) const;
    void placeGrain();
    int chooseTarget (float midi);

    double sr = 44100.0;
    int numCh = 2;
    int voiceType = 1;
    std::atomic<int> pendingVoiceType { 1 };
    bool lowLatency = false;
    std::atomic<bool> pendingLowLatency { false };
    int llHalf = 192;                    // mitad del grano máximo en baja latencia (muestras)
    int window = 1024, hop = 128, maxPeriod = 512, minPeriod = 40, defaultPeriod = 220, latency = 1536;

    // Búferes circulares
    static constexpr int bufSize = 1 << 16, bufMask = bufSize - 1;
    std::vector<float> inMono, acc;
    std::array<std::vector<float>, 2> dry;
    juce::int64 now = 0;                 // índice de la siguiente muestra de entrada

    // YIN con FFT
    std::unique_ptr<juce::dsp::FFT> fft;
    int fftOrder = 11, fftSize = 2048;
    std::vector<float> frame, spec, spec2, diff, energy;

    // Pista de tono: periodo (en muestras, 0 = sin voz) por bloque de 'hop'
    static constexpr int trackSize = 4096, trackMask = trackSize - 1;
    std::vector<float> track;
    juce::int64 latestTrackIndex = -1;

    // Marcas de análisis (posiciones separadas un periodo)
    static constexpr int markSize = 8192, markMask = markSize - 1;
    std::vector<juce::int64> markPos;
    std::vector<float> markPeriod;
    juce::int64 marksWritten = 0, markSearch = 0;
    double nextAnalysisMark = 0.0;

    double nextSynthMark = 0.0;
    float shift = 0.0f;                  // desplazamiento actual (semitonos, suavizado)
    int currentTarget = -1000;
    int heldTarget = -1000;
    juce::int64 noteStart = 0;
    float centreMidi = 0.0f;
    float stableMidi = 0.0f, anchorMidi = 0.0f, slowCentre = 0.0f, vibAmount = 0.0f;
public:
    float stabTau = 0.06f, stabJump = 1.0f, hyster = 0.85f, anchorMove = 0.4f, anchorFollow = 0.3f;   // estabilizador de nota (ajustable en pruebas)
private:
    float lastF0 = 0.0f;
    int octaveHold = 0;
    std::array<float, 3> recentF0 {};

    std::array<bool, 12> scale {};
    float humanize = 0.0f;
    float retuneMs = 20.0f, mix = 1.0f, referenceHz = 440.0f;
    float wetGain = 1.0f, wetStep = 0.002f;
    bool enabled = true;

    std::atomic<float> meterIn { -1.0f }, meterTarget { -1.0f }, meterOut { -1.0f };
    std::array<std::atomic<float>, historySize> histIn, histOut;
    juce::int64 lastHistIndex = -1;
    std::atomic<int> histWrite { 0 };
};

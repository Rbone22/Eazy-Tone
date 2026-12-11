#include "PluginEditor.h"

using namespace juce;

namespace
{
    const char* sharpNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const char* flatNames[]  = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };

    bool prefersFlats (int tonic, int scale)
    {
        static const bool majorFlats[12] = { false, true, false, true, false, true, false, false, true, false, true, false };
        static const bool minorFlats[12] = { true, false, true, true, false, true, false, true, false, false, true, false };
        if (scale == 2) return false;
        return scale == 1 ? minorFlats[tonic % 12] : majorFlats[tonic % 12];
    }

    const String sep = String (CharPointer_UTF8 ("  \xc2\xb7  "));
    const String arrow = String (CharPointer_UTF8 ("   \xe2\x86\x92   "));

    String noteName (int pc, bool flats) { pc = ((pc % 12) + 12) % 12; return flats ? flatNames[pc] : sharpNames[pc]; }

    String midiName (float midi, bool flats)
    {
        const int n = (int) std::round (midi);
        return noteName (n, flats) + String (n / 12 - 1);
    }

    String keyName (int tonic, int scale)
    {
        return noteName (tonic, prefersFlats (tonic, scale)) + (scale == 2 ? " chromatic" : scale == 1 ? " minor" : " major");
    }

    String camelot (int tonic, int scale)
    {
        if (scale == 2) return {};
        const int major = scale == 1 ? (tonic + 3) % 12 : tonic % 12;
        return String (((major * 7) % 12 + 7) % 12 + 1) + (scale == 1 ? "A" : "B");
    }

    void setupKnob (Slider& s, int accent, const String& tip)
    {
        s.getProperties().set ("accent", accent);
        s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        s.setTooltip (tip);
    }

    void radialGlow (Graphics& g, Point<float> c, float radius, Colour colour)
    {
        g.setGradientFill (ColourGradient (colour, c.x, c.y, colour.withAlpha (0.0f), c.x + radius, c.y, true));
        g.fillEllipse (Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c));
    }

    void setParam (AudioProcessorValueTreeState& s, const String& id, float plainValue)
    {
        if (auto* p = s.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (plainValue));
            p->endChangeGesture();
        }
    }
}

//==============================================================================
Rectangle<float> ThemeSelector::dot (int index) const
{
    const float size = 16.0f, gap = 10.0f;
    const float total = getNumThemes() * size + (getNumThemes() - 1) * gap;
    return { (getWidth() - total) * 0.5f + index * (size + gap), (getHeight() - size) * 0.5f, size, size };
}

int ThemeSelector::indexAt (Point<float> p) const
{
    for (int i = 0; i < getNumThemes(); ++i)
        if (dot (i).expanded (4.0f).contains (p))
            return i;
    return -1;
}

void ThemeSelector::paint (Graphics& g)
{
    for (int i = 0; i < getNumThemes(); ++i)
    {
        const auto& t = themeAt (i);
        auto d = dot (i);
        const bool selected = i == getThemeIndex();
        if (selected || i == hover)
        {
            g.setColour (theme().sideText.withAlpha (selected ? 0.9f : 0.4f));
            g.drawEllipse (d.expanded (3.5f), 1.5f);
        }
        Path left, right;
        left.addPieSegment (d, MathConstants<float>::pi, MathConstants<float>::twoPi, 0.0f);
        right.addPieSegment (d, 0.0f, MathConstants<float>::pi, 0.0f);
        g.setColour (t.bodyTop);   g.fillPath (left);
        g.setColour (t.pink);      g.fillPath (right);
        g.setColour (Colours::black.withAlpha (0.3f));
        g.drawEllipse (d, 0.8f);
    }
}

void ThemeSelector::mouseDown (const MouseEvent& e)
{
    const int i = indexAt (e.position);
    if (i >= 0 && i != getThemeIndex())
    {
        setTheme (i, true);
        if (onChange) onChange();
    }
}

void ThemeSelector::mouseMove (const MouseEvent& e)
{
    const int i = indexAt (e.position);
    if (i != hover)
    {
        hover = i;
        setTooltip (i >= 0 ? "Theme: " + themeAt (i).name : String());
        setMouseCursor (i >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
        repaint();
    }
}

void ThemeSelector::mouseExit (const MouseEvent&) { hover = -1; repaint(); }

//==============================================================================
RingKnob::RingKnob (int m) : mode (m)
{
    setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setMouseCursor (MouseCursor::UpDownLeftRightResizeCursor);
    if (mode == 0)
        setTooltip (CharPointer_UTF8 ("RETUNE: qué tan rápido se lleva la voz a la nota.\n0 ms = efecto robot, 5-30 ms = moderno, 40-100 ms = natural, más = sutil."));
    else if (mode == 1)
        setTooltip (CharPointer_UTF8 ("HUMANIZE: en notas largas conserva tu vibrato y expresión, con el centro de la nota afinado.\n0 % = todo corregido (robot puro)."));
    else
    {
        setDoubleClickReturnValue (true, 100.0);
        setTooltip (CharPointer_UTF8 ("MIX: cuánto se afina tu voz. 100 % = afinación completa, 50 % = corrige la mitad, 0 % = tu voz original. Siempre suena una sola voz. Doble clic = 100 %."));
    }
}

void RingKnob::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float radius = size * 0.5f - 7.0f;
    const float thick = size * 0.1f;
    const auto& rp = getRotaryParameters();
    const float a0 = rp.startAngleRadians, a1 = rp.endAngleRadians;
    const float prop = (float) valueToProportionOfLength (getValue());
    const float aV = a0 + (a1 - a0) * prop;

    // Colores: RETUNE va de acento (rápido/robot) a rosa (lento); HUMANIZE y MIX de rosa a acento
    const auto cA = mode == 0 ? theme().cyan : theme().pink;
    const auto cB = mode == 0 ? theme().pink : theme().cyan;
    const auto valCol = cA.interpolatedWith (cB, prop);

    radialGlow (g, c, radius * 1.3f, valCol.withAlpha ((hover ? 0.3f : 0.16f) + 0.18f * pulse));

    Path track;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, a1, true);
    g.setColour (theme().track.withAlpha (0.9f));
    g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    if (prop > 0.001f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, aV, true);
        ColourGradient grad (cA, c.x - radius, c.y + radius, cB, c.x + radius, c.y + radius, false);
        grad.addColour (0.5, cA.interpolatedWith (cB, 0.5f));
        g.setGradientFill (grad);
        g.strokePath (arc, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
    }

    for (int i = 0; i <= 10; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 10.0f;
        const float len = i % 5 == 0 ? 6.0f : 3.0f;
        const auto p1 = c.getPointOnCircumference (radius + thick * 0.5f + 3.0f, a);
        const auto p2 = c.getPointOnCircumference (radius + thick * 0.5f + 3.0f + len, a);
        g.setColour (theme().textMid.withAlpha (i % 5 == 0 ? 0.6f : 0.3f));
        g.drawLine ({ p1, p2 }, 1.1f);
    }

    const float inner = radius - thick * 0.5f - 5.0f;
    auto disc = Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (c);
    Path discPath;
    discPath.addEllipse (disc);
    drawCachedShadow (g, discPath, DropShadow (Colours::black.withAlpha (0.35f), 10, { 0, 3 }));
    g.setGradientFill (ColourGradient (theme().knobTop, c.x, disc.getY(), theme().knobBottom, c.x, disc.getBottom(), false));
    g.fillEllipse (disc);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawEllipse (disc.reduced (0.5f), 1.0f);

    const auto knobPos = c.getPointOnCircumference (radius, aV);
    g.setColour (Colours::white);
    g.fillEllipse (Rectangle<float> (thick * 0.95f, thick * 0.95f).withCentre (knobPos));
    g.setColour (valCol);
    g.fillEllipse (Rectangle<float> (thick * 0.45f, thick * 0.45f).withCentre (knobPos));

    // Valor y estado
    const int v = roundToInt (getValue());
    String value, state;
    if (mode == 0)
    {
        value = String (v) + " ms";
        state = v <= 1 ? String ("ROBOT") : v <= 30 ? String (CharPointer_UTF8 ("R\xc3\x81PIDO")) : v <= 100 ? String ("NATURAL") : String ("SUAVE");
    }
    else if (mode == 1)
    {
        value = String (v) + "%";
        state = v <= 0 ? "EXACTO" : v < 40 ? "PULIDO" : v < 70 ? "EXPRESIVO" : "LIBRE";
    }
    else
    {
        value = String (v) + "%";
        state = v <= 0 ? "ORIGINAL" : v >= 100 ? "AFINADA" : "PARCIAL";
    }
    g.setColour (Colours::white);
    g.setFont (EazyLookAndFeel::font (inner * (value.length() > 4 ? 0.42f : 0.52f), true));
    g.drawText (value, Rectangle<float> (disc.getX(), c.y - inner * 0.48f, disc.getWidth(), inner * 0.6f), Justification::centred, false);
    g.setColour (valCol.brighter (0.45f));
    g.setFont (EazyLookAndFeel::font (jmax (7.0f, inner * 0.22f), true, 0.1f));
    g.drawText (state, Rectangle<float> (disc.getX(), c.y + inner * 0.16f, disc.getWidth(), inner * 0.3f), Justification::centred, false);
}

//==============================================================================
EazyTunePanel::EazyTunePanel (EazyTuneProcessor& p)
    : processor (p),
      retuneAttachment (p.apvts, "retune", retuneKnob),
      humanizeAttachment (p.apvts, "humanize", humanizeKnob),
      mixAttachment (p.apvts, "mix", mixKnob),
      activeAttachment (p.apvts, "active", activeButton)
{
    setLookAndFeel (&lnf);
    histIn.resize (PitchCorrector::historySize);
    histOut.resize (PitchCorrector::historySize);

    for (auto* k : { &retuneKnob, &humanizeKnob, &mixKnob })
        k->onValueChange = [this] { repaint(); };

    activeButton.setTooltip (CharPointer_UTF8 ("TUNE: enciende o apaga la afinación."));
    linkButton.setTooltip (CharPointer_UTF8 ("LINK: sigue la tonalidad que detecta Eazy Keys en el canal A, B, C o D (Eazy Keys debe usar el mismo canal). Clic para cambiar; OFF = tonalidad a mano."));
    prevKey.setTooltip (CharPointer_UTF8 ("Tonalidad anterior"));
    nextKey.setTooltip (CharPointer_UTF8 ("Tonalidad siguiente"));
    majorButton.setTooltip ("Escala mayor");
    minorButton.setTooltip ("Escala menor");
    chromButton.setTooltip (CharPointer_UTF8 ("Cromática: afina a cualquier nota"));

    auto& s = processor.apvts;
    prevKey.onClick = [&s] { setParam (s, "key", (float) (((int) s.getRawParameterValue ("key")->load() + 11) % 12)); };
    nextKey.onClick = [&s] { setParam (s, "key", (float) (((int) s.getRawParameterValue ("key")->load() + 1) % 12)); };
    majorButton.onClick = [&s] { setParam (s, "scale", 0.0f); };
    minorButton.onClick = [&s] { setParam (s, "scale", 1.0f); };
    chromButton.onClick = [&s] { setParam (s, "scale", 2.0f); };
    linkButton.onClick  = [&s] { setParam (s, "link", (float) (((int) s.getRawParameterValue ("link")->load() + 1) % 5)); };

    themeSelector.onChange = [this] { repaint(); };

    auto stepPreset = [this] (int delta)
    {
        const int n = (int) EazyTuneProcessor::getPresets().size();
        const int cur = processor.getPresetIndex();
        processor.applyPreset (cur < 0 ? (delta > 0 ? 0 : n - 1) : (cur + delta + n) % n);
        repaint();
    };
    prevPreset.onClick = [stepPreset] { stepPreset (-1); };
    nextPreset.onClick = [stepPreset] { stepPreset (1); };
    presetButton.onClick = [this] { showPresetMenu(); };
    presetButton.getProperties().set ("dark", true);
    prevPreset.setTooltip ("Preset anterior");
    nextPreset.setTooltip ("Preset siguiente");
    presetButton.setTooltip ("Estilos de voz listos para usar");

    auto stepVoice = [this, &s] (int delta)
    {
        setParam (s, "voice", (float) (((int) s.getRawParameterValue ("voice")->load() + delta + 4) % 4));
        repaint();
    };
    prevVoice.onClick = [stepVoice] { stepVoice (-1); };
    nextVoice.onClick = [stepVoice] { stepVoice (1); };
    voiceButton.onClick = [this] { showVoiceMenu(); };
    voiceButton.getProperties().set ("dark", true);
    voiceButton.setTooltip (CharPointer_UTF8 ("TIPO DE VOZ: elige el rango de tu voz para que la detección sea más precisa.\n"
                                              "Soprano = voces agudas (menos latencia), Alto/Tenor = la mayoría, Low Male = voces graves, Instrument = instrumentos."));

    for (auto* b : { &majorButton, &minorButton, &chromButton, &prevKey, &nextKey })
        b->getProperties().set ("dark", true);

    lowLatButton.getProperties().set ("dark", true);
    lowLatButton.onClick = [&s] { setParam (s, "lowlat", s.getRawParameterValue ("lowlat")->load() > 0.5f ? 0.0f : 1.0f); };
    lowLatButton.setTooltip (CharPointer_UTF8 ("BAJA LATENCIA: para grabar escuchándote en vivo (~8 ms en voces medias en vez de ~35 ms).\n"
                                               "Apágalo para mezclar: la calidad es un poco mejor, sobre todo en voces graves."));

    for (auto* c : std::initializer_list<Component*> { &retuneKnob, &humanizeKnob, &mixKnob, &activeButton, &prevPreset, &nextPreset, &presetButton, &prevVoice, &nextVoice, &voiceButton, &prevKey, &nextKey,
                                                       &majorButton, &minorButton, &chromButton, &linkButton, &themeSelector, &lowLatButton })
        addAndMakeVisible (c);

    keyState = processor.getKeyState();
    updateButtons();
    startTimerHz (30);
}

EazyTunePanel::~EazyTunePanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EazyTunePanel::resized()
{
    // Tres perillas grandes e iguales
    const float kSize = 92.0f, kY = knobRow.getY() + 52.0f;
    const float colW = knobRow.getWidth() / 3.0f;
    retuneKnob.setBounds   (Rectangle<float> (kSize, kSize).withCentre ({ knobRow.getX() + colW * 0.5f, kY }).toNearestInt());
    humanizeKnob.setBounds (Rectangle<float> (kSize, kSize).withCentre ({ knobRow.getX() + colW * 1.5f, kY }).toNearestInt());
    mixKnob.setBounds      (Rectangle<float> (kSize, kSize).withCentre ({ knobRow.getX() + colW * 2.5f, kY }).toNearestInt());

    linkButton.setBounds (Rectangle<float> (sourceBar.getRight() - 84.0f, sourceBar.getY() + 4.0f, 80.0f, sourceBar.getHeight() - 8.0f).toNearestInt());

    // Barra lateral: TUNE, KEY, PRESET, VOICE, temas
    activeButton.setBounds (Rectangle<float> (52.0f, 52.0f).withCentre ({ side.getCentreX(), 128.0f }).toNearestInt());

    auto keyRow = Rectangle<float> (side.getX() + 12.0f, 204.0f, side.getWidth() - 24.0f, 26.0f);
    prevKey.setBounds (keyRow.removeFromLeft (26.0f).toNearestInt());
    nextKey.setBounds (keyRow.removeFromRight (26.0f).toNearestInt());
    auto pills = Rectangle<float> (side.getX() + 14.0f, 236.0f, side.getWidth() - 28.0f, 20.0f);
    const float w = pills.getWidth() / 3.0f;
    majorButton.setBounds (pills.removeFromLeft (w).reduced (2.0f, 0.0f).toNearestInt());
    minorButton.setBounds (pills.removeFromLeft (w).reduced (2.0f, 0.0f).toNearestInt());
    chromButton.setBounds (pills.reduced (2.0f, 0.0f).toNearestInt());

    auto presetRow = Rectangle<float> (side.getX() + 12.0f, 294.0f, side.getWidth() - 24.0f, 26.0f);
    prevPreset.setBounds (presetRow.removeFromLeft (26.0f).toNearestInt());
    nextPreset.setBounds (presetRow.removeFromRight (26.0f).toNearestInt());
    presetButton.setBounds (presetRow.reduced (4.0f, 0.0f).toNearestInt());

    auto voiceRow = Rectangle<float> (side.getX() + 12.0f, 384.0f, side.getWidth() - 24.0f, 26.0f);
    prevVoice.setBounds (voiceRow.removeFromLeft (26.0f).toNearestInt());
    nextVoice.setBounds (voiceRow.removeFromRight (26.0f).toNearestInt());
    voiceButton.setBounds (voiceRow.reduced (4.0f, 0.0f).toNearestInt());

    themeSelector.setBounds (Rectangle<float> (side.getWidth() - 20.0f, 26.0f).withCentre ({ side.getCentreX(), 430.0f }).toNearestInt());
    lowLatButton.setBounds (Rectangle<float> (side.getWidth() - 36.0f, 22.0f).withCentre ({ side.getCentreX(), 458.0f }).toNearestInt());
}

void EazyTunePanel::updateButtons()
{
    const bool manual = ! keyState.linked;
    for (auto* b : { &prevKey, &nextKey, &majorButton, &minorButton, &chromButton })
        b->setEnabled (manual);

    majorButton.getProperties().set ("active", keyState.scale == 0);
    minorButton.getProperties().set ("active", keyState.scale == 1);
    chromButton.getProperties().set ("active", keyState.scale == 2);

    linkButton.setButtonText ("LINK " + EazyLink::channelName (keyState.channel));
    linkButton.getProperties().set ("active", keyState.channel > 0);

    const int pi = processor.getPresetIndex();
    String presetName = pi >= 0 ? String (EazyTuneProcessor::getPresets()[(size_t) pi].name) : String ("Custom");
    if (processor.isPresetModified()) presetName += " *";
    if (presetButton.getButtonText() != presetName)
        presetButton.setButtonText (presetName);

    const bool ll = processor.apvts.getRawParameterValue ("lowlat")->load() > 0.5f;
    lowLatButton.getProperties().set ("active", ll);
    const String llText = ll ? "LOW LATENCY  ON" : "LOW LATENCY  OFF";
    if (lowLatButton.getButtonText() != llText)
        lowLatButton.setButtonText (llText);

    static const char* voiceNames[] = { "Soprano", "Alto/Tenor", "Low Male", "Instrument" };
    const String vName = voiceNames[jlimit (0, 3, (int) processor.apvts.getRawParameterValue ("voice")->load())];
    if (voiceButton.getButtonText() != vName)
        voiceButton.setButtonText (vName);
}

void EazyTunePanel::timerCallback()
{
    const float dt = 1.0f / 30.0f;
    keyState = processor.getKeyState();
    meter = processor.getMeter();
    processor.getHistory (histIn.data(), histOut.data(), (int) histIn.size());

    auto smooth = [] (float& v, float target, float k)
    {
        if (target < 0) { v = -1.0f; return; }
        v = v < 0 ? target : v + (target - v) * k;
    };
    smooth (shownIn, meter.inputMidi, 0.45f);
    smooth (shownOut, meter.outputMidi, 0.45f);
    shownTarget = meter.targetMidi;
    if (shownTarget > 0)
        graphCentre += (shownTarget - graphCentre) * 0.1f;

    const bool voiced = meter.inputMidi >= 0 && shownTarget >= 0;
    const bool on = processor.apvts.getRawParameterValue ("active")->load() > 0.5f;

    // Orbe: nivel, "en el tono" y giro de las partículas (más rápido con RETUNE corto)
    const float lvl = jlimit (0.0f, 1.0f, std::sqrt (processor.getInputLevel()) * 1.4f);
    level += (lvl - level) * (lvl > level ? 0.68f : 0.19f);
    voicedAmt += ((voiced ? 1.0f : 0.0f) - voicedAmt) * 0.24f;
    const float outCents = voiced && shownOut >= 0 ? std::abs (shownOut - shownTarget) * 100.0f : 50.0f;
    inTune += (((voiced && on && outCents < 8.0f) ? 1.0f : 0.0f) - inTune) * 0.19f;
    const float retune = (float) retuneKnob.getValue();
    spin += dt * (0.6f + 2.6f * (1.0f - jlimit (0.0f, 1.0f, retune / 150.0f))) * (0.35f + 0.65f * voicedAmt);
    time += dt;

    for (auto* k : { &retuneKnob, &humanizeKnob, &mixKnob })
    {
        k->pulse = level * voicedAmt;
        k->repaint();
    }

    // Piano: notas de la escala con fundido, brillo de la nota afinada, mapa de calor y desplazamiento
    const auto mask = EazyTuneProcessor::scaleMask (keyState.tonic, keyState.scale);
    for (size_t i = 0; i < 12; ++i)
    {
        scaleLevel[i] += ((mask[i] ? 1.0f : 0.0f) - scaleLevel[i]) * 0.28f;
        const bool isTonic = keyState.scale != 2 && (int) i == keyState.tonic;
        tonicLevel[i] += ((isTonic ? 1.0f : 0.0f) - tonicLevel[i]) * 0.28f;
    }
    for (auto& k : keyGlow) k *= 0.81f;
    for (auto& h : heat) h *= 0.9935f;   // se enfría en ~5 s
    if (voiced)
    {
        const int t = jlimit (0, 127, roundToInt (shownTarget));
        keyGlow[(size_t) t] = 1.0f;
        heat[(size_t) t] = jmin (1.0f, heat[(size_t) t] + 0.04f * (0.4f + level));
        float wantStart = pianoStart;
        if (shownTarget < pianoStart + 4.0f || shownTarget > pianoStart + 32.0f)
            wantStart = 12.0f * std::floor ((shownTarget - 12.0f) / 12.0f);
        pianoStart += (jlimit (24.0f, 72.0f, wantStart) - pianoStart) * 0.16f;
    }

    ++frame;
    updateButtons();

    // Solo se redibuja lo que se mueve; si cambia la tonalidad, el preset o el tema, todo
    const int pi = processor.getPresetIndex();
    const auto stateKey = String (keyState.tonic) + "|" + String (keyState.scale) + "|" + String ((int) keyState.linked) + "|" + String (keyState.channel) + "|"
                        + String ((int) keyState.status) + "|" + String (keyState.referenceHz, 1) + "|" + String (keyState.linkedBpm, 1) + "|"
                        + String (pi) + "|" + String ((int) processor.isPresetModified()) + "|" + String (processor.getLatencyMs(), 1) + "|" + String (getThemeIndex())
                        + "|" + String (processor.apvts.getRawParameterValue ("lowlat")->load());
    if (stateKey != lastStateKey)
    {
        lastStateKey = stateKey;
        repaint();
        return;
    }
    repaint (sourceBar.expanded (4.0f).toNearestInt());
    repaint (hero.expanded (8.0f).toNearestInt());
    repaint (pianoC.toNearestInt());
    repaint (Rectangle<float> (120.0f, 110.0f).withCentre ({ side.getCentreX(), 128.0f }).toNearestInt());
}

void EazyTunePanel::drawText (Graphics& g, const String& text, Rectangle<float> r, Colour c, const Font& f, Justification j)
{
    g.setColour (c);
    g.setFont (f);
    g.drawText (text, r, j, false);
}

//==============================================================================
void EazyTunePanel::paint (Graphics& g)
{
    // Partes fijas (cuerpo, tarjetas, textos y logo): se dibujan una vez por tema y tamaño
    const float sc = jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (bgCache.isNull() || bgTheme != getThemeIndex() || std::abs (bgScale - sc) > 0.01f)
    {
        bgCache = Image (Image::RGB, roundToInt (body.getWidth() * sc), roundToInt (body.getHeight() * sc), false);
        Graphics bg (bgCache);
        bg.addTransform (AffineTransform::scale (sc));
        drawBody (bg);
        drawSideBackground (bg, side);
        drawKnobRow (bg, knobRow);
        EazyLookAndFeel::drawCard (bg, pianoC, {});
        bgTheme = getThemeIndex();
        bgScale = sc;
    }
    {
        Graphics::ScopedSaveState st (g);
        g.setOpacity (1.0f);
        g.drawImageTransformed (bgCache, AffineTransform::scale (1.0f / sc));
    }

    drawSourceBar (g, sourceBar);
    drawHero (g, hero);
    drawPiano (g, pianoC);
    drawSidePanel (g, side);
}

void EazyTunePanel::drawBody (Graphics& g)
{
    g.setGradientFill (ColourGradient (theme().bodyTop, 0.0f, body.getY(), theme().bodyBottom, 0.0f, body.getBottom(), false));
    g.fillRect (body);
    g.setGradientFill (ColourGradient (theme().pink, 0.0f, body.getY(), theme().orange, 0.0f, body.getBottom(), false));
    g.fillRect (body.withWidth (9.0f));
}

void EazyTunePanel::drawHero (Graphics& g, Rectangle<float> r)
{
    const auto orbC = Point<float> (r.getX() + 128.0f, r.getCentreY() + 4.0f);
    const float sc = jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const auto outer = r.expanded (24.0f).withBottom (r.getBottom() + 30.0f);

    // Marco, sombra y fondo con brillos (aurora): se guardan en una imagen y se actualizan ~12 veces
    // por segundo; los brillos se mueven despacio, así que no se nota y cuesta mucho menos.
    if (heroCache.isNull() || heroTheme != getThemeIndex() || std::abs (heroScale - sc) > 0.01f || frame - heroFrame >= 6)
    {
        if (heroCache.isNull() || std::abs (heroScale - sc) > 0.01f)
            heroCache = Image (Image::ARGB, roundToInt (outer.getWidth() * sc), roundToInt (outer.getHeight() * sc), true);
        else
            heroCache.clear (heroCache.getBounds());
        heroTheme = getThemeIndex();
        heroScale = sc;
        heroFrame = frame;

        Graphics hc (heroCache);
        hc.addTransform (AffineTransform::translation (-outer.getX(), -outer.getY()).scaled (sc));

        Path bezel;
        bezel.addRoundedRectangle (r.expanded (6.0f), 18.0f);
        drawCachedShadow (hc, bezel, DropShadow (Colours::black.withAlpha (0.18f), 14, { 0, 4 }));
        hc.setGradientFill (ColourGradient (theme().bezelTop, r.getX(), r.getY() - 6.0f, theme().bezelBottom, r.getX(), r.getBottom() + 6.0f, false));
        hc.fillPath (bezel);

        // Brillos a 1/4 de resolución (son difuminados) y ampliados dentro de la pantalla redondeada
        const float q = 0.25f;
        if (heroBg.isNull())
            heroBg = Image (Image::RGB, roundToInt (r.getWidth() * q), roundToInt (r.getHeight() * q), false);
        {
            Graphics lg (heroBg);
            lg.addTransform (AffineTransform::translation (-r.getX(), -r.getY()).scaled (q));
            const float breathe = 0.85f + 0.15f * std::sin (time * 1.6f);
            if (theme().vividScreen)
            {
                ColourGradient grad (theme().orange, r.getX(), r.getY(), theme().cyan, r.getRight(), r.getY(), false);
                grad.addColour (0.45, theme().pink);
                lg.setGradientFill (grad);
                lg.fillRect (r);
                lg.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, r.getY(), Colours::black.withAlpha (0.35f), 0.0f, r.getBottom(), false));
                lg.fillRect (r);
            }
            else
            {
                lg.setColour (theme().screen);
                lg.fillRect (r);
                const float drift = std::sin (time * 0.35f) * 40.0f;
                radialGlow (lg, { orbC.x + drift * 0.3f, r.getBottom() + 20.0f }, 220.0f, theme().pink.withAlpha ((0.25f + 0.3f * voicedAmt) * breathe));
                radialGlow (lg, { r.getRight() - 120.0f - drift, r.getBottom() + 40.0f }, 260.0f, theme().cyan.withAlpha ((0.22f + 0.2f * inTune) * breathe));
                radialGlow (lg, { r.getCentreX() + drift, r.getY() - 40.0f }, 200.0f, theme().orange.withAlpha (0.12f));
            }
        }
        Path scr;
        scr.addRoundedRectangle (r, 13.0f);
        {
            Graphics::ScopedSaveState st (hc);
            hc.reduceClipRegion (scr);
            hc.setImageResamplingQuality (Graphics::mediumResamplingQuality);
            hc.drawImage (heroBg, r);
            hc.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + 46.0f, false));
            hc.fillRect (r.withHeight (46.0f));
        }
        hc.setColour (Colours::black.withAlpha (0.5f));
        hc.drawRoundedRectangle (r, 13.0f, 1.0f);
    }
    {
        Graphics::ScopedSaveState st (g);
        g.setOpacity (1.0f);
        g.drawImageTransformed (heroCache, AffineTransform::scale (1.0f / sc).translated (outer.getX(), outer.getY()));
    }

    drawOrb (g, orbC, 86.0f);
    drawTrail (g, r.withTrimmedLeft (262.0f).reduced (14.0f, 14.0f));
}

void EazyTunePanel::drawOrb (Graphics& g, Point<float> c, float R)
{
    const bool on = processor.apvts.getRawParameterValue ("active")->load() > 0.5f;
    const bool voiced = shownTarget >= 0 && meter.inputMidi >= 0;
    const bool vivid = theme().vividScreen;
    const auto accent = vivid ? Colours::white : theme().cyan;
    const auto inCol = vivid ? Colours::black.withAlpha (0.55f) : theme().pink;
    const float inC = voiced && shownIn >= 0 ? (shownIn - shownTarget) * 100.0f : 0.0f;
    const float outC = voiced && shownOut >= 0 ? (shownOut - shownTarget) * 100.0f : 0.0f;

    // --- Anillo de afinación: arco de -50 a +50 cents por arriba
    const float ringR = R - 6.0f;
    const float span = MathConstants<float>::pi * 0.75f;    // +-135 grados
    auto angleOf = [&] (float cents) { return jlimit (-50.0f, 50.0f, cents) / 50.0f * span; };

    Path track;
    track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, -span, span, true);
    g.setColour (Colours::white.withAlpha (0.1f));
    g.strokePath (track, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));

    for (int i = -5; i <= 5; ++i)
    {
        const float a = (float) i / 5.0f * span;
        const float len = i == 0 ? 9.0f : (i % 5 == 0 ? 6.0f : 4.0f);
        g.setColour (Colours::white.withAlpha (i == 0 ? 0.75f : 0.25f));
        g.drawLine (Line<float> (c.getPointOnCircumference (ringR + 6.0f, a), c.getPointOnCircumference (ringR + 6.0f + len, a)), i == 0 ? 1.6f : 1.0f);
    }

    if (voiced)
    {
        // Corrección: arco desde tu voz (rosa) hasta la nota (centro)
        if (std::abs (inC) > 1.0f)
        {
            Path corr;
            const float aIn = angleOf (inC);
            corr.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, jmin (0.0f, aIn), jmax (0.0f, aIn), true);
            g.setColour (inCol.withAlpha (0.85f * voicedAmt));
            g.strokePath (corr, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        auto dot = [&] (float cents, Colour col, float size)
        {
            const auto p = c.getPointOnCircumference (ringR, angleOf (cents));
            radialGlow (g, p, size * 1.8f, col.withAlpha (0.45f * voicedAmt));
            g.setColour (col.withAlpha (voicedAmt));
            g.fillEllipse (Rectangle<float> (size, size).withCentre (p));
        };
        dot (inC, inCol, 11.0f);
        if (on) dot (outC, accent, 9.0f);
    }

    // --- Partículas que orbitan (velocidad = RETUNE)
    for (int i = 0; i < 3; ++i)
    {
        const float a = spin * (i == 1 ? -1.0f : 1.0f) + (float) i * MathConstants<float>::twoPi / 3.0f;
        const float pr = ringR - 16.0f - 3.0f * std::sin (time * 2.0f + (float) i);
        const auto p = c.getPointOnCircumference (pr, a);
        const auto col = (i == 1 ? theme().pink : accent).withAlpha (0.35f + 0.5f * voicedAmt);
        radialGlow (g, p, 9.0f, col.withAlpha (0.4f));
        g.setColour (col);
        g.fillEllipse (Rectangle<float> (3.5f, 3.5f).withCentre (p));
    }

    // --- Orbe líquido: forma que se mueve con la voz; se vuelve redondo y brillante cuando está afinado
    const float base = R * 0.56f * (1.0f + 0.08f * level * voicedAmt);
    const float wob = (0.035f + 0.09f * level * voicedAmt) * (1.0f - 0.6f * inTune);
    Path blob;
    const int N = 72;
    for (int i = 0; i <= N; ++i)
    {
        const float a = (float) i / (float) N * MathConstants<float>::twoPi;
        const float rr = base * (1.0f + wob * (0.55f * std::sin (3.0f * a + time * 2.1f)
                                             + 0.3f * std::sin (5.0f * a - time * 3.3f)
                                             + 0.15f * std::sin (7.0f * a + time * 1.3f + inC * 0.05f)));
        const auto p = c.getPointOnCircumference (rr, a);
        if (i == 0) blob.startNewSubPath (p); else blob.lineTo (p);
    }
    blob.closeSubPath();

    const auto core = theme().pink.interpolatedWith (theme().cyan, 0.25f + 0.75f * inTune);
    radialGlow (g, c, base * 2.1f, core.withAlpha (0.18f + 0.3f * level * voicedAmt + 0.15f * inTune));
    ColourGradient fill (core.brighter (0.35f), c.x - base * 0.4f, c.y - base * 0.6f, core.darker (0.55f), c.x + base * 0.5f, c.y + base, true);
    g.setGradientFill (fill);
    g.fillPath (blob);
    // brillo especular
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.35f), c.x - base * 0.3f, c.y - base * 0.55f,
                                       Colours::transparentWhite, c.x - base * 0.3f, c.y + base * 0.1f, true));
    g.fillPath (blob);
    g.setColour (Colours::white.withAlpha (0.18f + 0.4f * inTune));
    g.strokePath (blob, PathStrokeType (1.4f));

    // --- Nota y estado
    const bool flats = prefersFlats (keyState.tonic, keyState.scale);
    if (voiced)
    {
        drawText (g, midiName (shownTarget, flats), Rectangle<float> (base * 2.0f, base * 0.9f).withCentre ({ c.x, c.y - 4.0f }),
                  Colours::white, EazyLookAndFeel::font (base * 0.72f, true));
        const String sub = std::abs (inC) < 3.0f ? String (CharPointer_UTF8 ("\xc2\xa1" "AFINADA!"))
                                                 : (inC > 0 ? "+" : "") + String (roundToInt (inC)) + " c" + (on ? String (CharPointer_UTF8 (" \xe2\x86\x92 0")) : String());
        drawText (g, sub, Rectangle<float> (base * 2.0f, 14.0f).withCentre ({ c.x, c.y + base * 0.42f }),
                  Colours::white.withAlpha (0.8f), EazyLookAndFeel::font (10.0f, true, 0.06f));
    }
    else
    {
        drawText (g, on ? String (CharPointer_UTF8 ("canta\xe2\x80\xa6")) : String ("OFF"), Rectangle<float> (base * 2.0f, 30.0f).withCentre (c),
                  Colours::white.withAlpha (0.75f), EazyLookAndFeel::font (on ? 17.0f : 20.0f, ! on));
    }

    // Etiquetas del anillo
    const auto small = EazyLookAndFeel::font (8.0f, true, 0.1f);
    drawText (g, "-50", Rectangle<float> (24.0f, 10.0f).withCentre (c.getPointOnCircumference (ringR + 20.0f, -span)), Colours::white.withAlpha (0.4f), small);
    drawText (g, "+50", Rectangle<float> (24.0f, 10.0f).withCentre (c.getPointOnCircumference (ringR + 20.0f, span)), Colours::white.withAlpha (0.4f), small);
}

void EazyTunePanel::drawTrail (Graphics& g, Rectangle<float> r)
{
    auto header = r.removeFromTop (16.0f);
    drawText (g, "PITCH", header, Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (10.5f, true, 0.25f), Justification::centredLeft);
    drawText (g, keyName (keyState.tonic, keyState.scale), header, Colours::white.withAlpha (0.6f), EazyLookAndFeel::font (10.0f, true), Justification::centredRight);

    auto plot = r.reduced (0.0f, 8.0f);
    const float range = 5.0f;
    auto yOf = [&] (float midi) { return jmap (midi, graphCentre - range, graphCentre + range, plot.getBottom(), plot.getY()); };
    const float x0 = plot.getX() + 22.0f;

    const auto mask = EazyTuneProcessor::scaleMask (keyState.tonic, keyState.scale);
    const bool flats = prefersFlats (keyState.tonic, keyState.scale);
    const int targetN = shownTarget >= 0 ? roundToInt (shownTarget) : -1000;
    for (int n = (int) std::floor (graphCentre - range); n <= (int) std::ceil (graphCentre + range); ++n)
    {
        const float y = yOf ((float) n);
        if (y < plot.getY() || y > plot.getBottom()) continue;
        const int pc = ((n % 12) + 12) % 12;
        const bool inScale = mask[(size_t) pc];
        const bool tonic = pc == keyState.tonic && keyState.scale != 2;
        const bool current = n == targetN;
        if (current)
        {
            // carril de la nota actual iluminado
            g.setGradientFill (ColourGradient (theme().cyan.withAlpha (0.0f), x0, y, theme().cyan.withAlpha (0.22f * voicedAmt), plot.getRight(), y, false));
            g.fillRect (Rectangle<float> (x0, y - 5.0f, plot.getRight() - x0, 10.0f));
        }
        g.setColour (Colours::white.withAlpha (current ? 0.4f : tonic ? 0.28f : inScale ? 0.13f : 0.04f));
        g.drawHorizontalLine ((int) y, x0, plot.getRight());
        if (inScale)
            drawText (g, noteName (n, flats), { plot.getX(), y - 6.0f, 20.0f, 12.0f },
                      Colours::white.withAlpha (current ? 1.0f : tonic ? 0.8f : 0.45f), EazyLookAndFeel::font (8.5f, tonic || current), Justification::centredLeft);
    }

    const int points = 360;
    const int start = (int) histIn.size() - points;
    Point<float> head { -1.0f, -1.0f };
    auto curve = [&] (const std::vector<float>& h, Colour c, float thickness, bool glow)
    {
        Path p;
        bool drawing = false;
        for (int i = 0; i < points; ++i)
        {
            const float v = h[(size_t) (start + i)];
            const float x = jmap ((float) i, 0.0f, (float) (points - 1), x0, plot.getRight() - 6.0f);
            if (v < 0 || std::abs (v - graphCentre) > range + 1.0f) { drawing = false; continue; }
            const float y = jlimit (plot.getY(), plot.getBottom(), yOf (v));
            if (! drawing) { p.startNewSubPath (x, y); drawing = true; }
            else p.lineTo (x, y);
            if (glow && i == points - 1) head = { x, y };
        }
        if (glow)
        {
            g.setColour (c.withAlpha (0.18f));
            g.strokePath (p, PathStrokeType (thickness * 3.5f, PathStrokeType::curved, PathStrokeType::rounded));
        }
        g.setColour (c);
        g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
    };
    const auto outCol = theme().vividScreen ? Colours::white : theme().cyan;
    curve (histIn, (theme().vividScreen ? Colours::black : theme().pink).withAlpha (0.55f), 1.3f, false);
    curve (histOut, outCol, 2.4f, true);

    // Punta brillante de la línea afinada
    if (head.x >= 0)
    {
        radialGlow (g, head, 14.0f, outCol.withAlpha (0.6f));
        g.setColour (Colours::white);
        g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (head));
    }

}

void EazyTunePanel::drawSourceBar (Graphics& g, Rectangle<float> r)
{
    const float rad = r.getHeight() * 0.5f;
    g.setColour (theme().cardEdge);
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), rad);
    g.setGradientFill (ColourGradient (theme().bodyBottom.darker (0.12f), 0.0f, r.getY(), theme().bodyTop.darker (0.03f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour (Colours::black.withAlpha (0.12f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);

    auto textArea = r.withTrimmedLeft (14.0f).withTrimmedRight (96.0f);
    const bool linked = keyState.linked;
    const auto dotC = linked ? theme().cyan : keyState.status == EazyTuneProcessor::LinkStatus::waiting ? theme().orange : theme().textMid;
    auto dot = textArea.removeFromLeft (10.0f).withSizeKeepingCentre (8.0f, 8.0f);
    const float pulse = linked ? 0.5f + 0.5f * std::sin (time * 4.0f) : 0.0f;
    g.setColour (dotC.withAlpha (0.2f + 0.25f * pulse));
    g.fillEllipse (dot.expanded (3.0f + 2.0f * pulse));
    g.setColour (dotC);
    g.fillEllipse (dot);
    textArea.removeFromLeft (8.0f);

    String label, detail;
    const String ch = EazyLink::channelName (keyState.channel);
    if (linked)
    {
        label = "LINKED";
        detail = "Eazy Keys " + ch + sep + keyName (keyState.tonic, keyState.scale) + "  " + camelot (keyState.tonic, keyState.scale)
               + sep + String (keyState.referenceHz, 1) + " Hz";
        if (keyState.linkedBpm > 0) detail += sep + String (keyState.linkedBpm, 1) + " BPM";
    }
    else if (keyState.status == EazyTuneProcessor::LinkStatus::waiting)
    {
        label = "MANUAL";
        detail = "esperando a Eazy Keys en LINK " + ch;
    }
    else
    {
        label = "MANUAL";
        detail = keyName (keyState.tonic, keyState.scale) + sep + "A4 " + String (keyState.referenceHz, 1) + " Hz";
    }

    const auto bold = EazyLookAndFeel::font (10.5f, true, 0.15f);
    const float lw = GlyphArrangement::getStringWidth (bold, label) + 10.0f;
    drawText (g, label, textArea.removeFromLeft (lw), theme().textDark, bold, Justification::centredLeft);
    drawText (g, detail, textArea, theme().textMid, EazyLookAndFeel::font (11.0f), Justification::centredLeft);
}

void EazyTunePanel::drawKnobRow (Graphics& g, Rectangle<float> r)
{
    EazyLookAndFeel::drawCard (g, r, {});
    const float colW = r.getWidth() / 3.0f;
    const char* names[] = { "RETUNE", "HUMANIZE", "MIX" };
    const char* hints[] = { "velocidad", "naturalidad", "cu\xc3\xa1nto afina" };
    for (int i = 0; i < 3; ++i)
    {
        const float cx = r.getX() + colW * ((float) i + 0.5f);
        drawText (g, names[i], { cx - 70.0f, r.getBottom() - 26.0f, 140.0f, 12.0f }, theme().textDark, EazyLookAndFeel::font (10.5f, true, 0.18f));
        drawText (g, String (CharPointer_UTF8 (hints[i])), { cx - 70.0f, r.getBottom() - 14.0f, 140.0f, 10.0f }, theme().textMid, EazyLookAndFeel::font (8.5f));
        if (i > 0)
        {
            g.setColour (theme().textMid.withAlpha (0.15f));
            g.drawVerticalLine ((int) (r.getX() + colW * (float) i), r.getY() + 16.0f, r.getBottom() - 16.0f);
        }
    }
}

void EazyTunePanel::showVoiceMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&lnf);
    static const char* items[] = { "Soprano   -   150-1200 Hz", "Alto/Tenor   -   85-900 Hz", "Low Male   -   60-500 Hz", "Instrument   -   58-1200 Hz" };
    const int cur = (int) processor.apvts.getRawParameterValue ("voice")->load();
    for (int i = 0; i < 4; ++i)
        menu.addItem (i + 1, items[i], true, i == cur);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (voiceButton),
                        [this] (int result) { if (result > 0) { setParam (processor.apvts, "voice", (float) (result - 1)); repaint(); } });
}

void EazyTunePanel::showPresetMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&lnf);
    const auto& presets = EazyTuneProcessor::getPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        menu.addItem (i + 1, String (presets[(size_t) i].name) + "   -   " + presets[(size_t) i].description,
                      true, i == processor.getPresetIndex());
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (presetButton),
                        [this] (int result) { if (result > 0) { processor.applyPreset (result - 1); repaint(); } });
}

void EazyTunePanel::drawPiano (Graphics& g, Rectangle<float> r)
{

    auto area = r.reduced (12.0f, 8.0f);
    auto legend = area.removeFromBottom (14.0f);
    auto markerZone = area.removeFromTop (9.0f);
    auto keys = area.reduced (0.0f, 1.0f);

    static const int whiteOf[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    const int octaves = 3;
    const float whiteW = keys.getWidth() / (7.0f * (float) octaves);
    const bool flats = prefersFlats (keyState.tonic, keyState.scale);

    const float startOct = pianoStart / 12.0f;
    const int firstOct = (int) std::floor (startOct);
    const float scrollPx = (startOct - (float) firstOct) * 7.0f * whiteW;

    auto keyX = [&] (int midi) -> float
    {
        const int oct = (int) std::floor ((float) midi / 12.0f) - firstOct;
        const int pc = ((midi % 12) + 12) % 12;
        const float w = whiteOf[pc] >= 0 ? (float) whiteOf[pc] : (float) whiteOf[pc - 1] + 0.71f;
        return keys.getX() + ((float) oct * 7.0f + w) * whiteW - scrollPx;
    };

    g.saveState();
    g.reduceClipRegion (keys.expanded (0.0f, 10.0f).withTop (markerZone.getY()).toNearestInt());

    const auto accent = theme().cyan;
    const auto offWhite = theme().keyWhite.interpolatedWith (Colours::grey, 0.55f);
    for (int pass = 0; pass < 2; ++pass)   // 0 = blancas, 1 = negras
    {
        for (int midi = firstOct * 12; midi < (firstOct + octaves + 1) * 12; ++midi)
        {
            const int pc = midi % 12;
            const bool black = whiteOf[pc] < 0;
            if (black != (pass == 1)) continue;

            const float x = keyX (midi);
            auto k = black ? Rectangle<float> (x, keys.getY(), whiteW * 0.58f, keys.getHeight() * 0.6f)
                           : Rectangle<float> (x, keys.getY(), whiteW, keys.getHeight()).reduced (0.6f, 0.0f);
            const float inS = scaleLevel[(size_t) pc], ton = tonicLevel[(size_t) pc];
            const float glow = keyGlow[(size_t) jlimit (0, 127, midi)];
            const float h = heat[(size_t) jlimit (0, 127, midi)];
            if (glow > 0.05f) k = k.translated (0.0f, 1.5f * glow);

            Colour col = black ? theme().keyBlack.interpolatedWith (theme().keyScaleBlack, inS)
                               : offWhite.interpolatedWith (theme().keyScaleWhite, inS);
            col = col.interpolatedWith (theme().pink, ton * 0.85f);
            g.setColour (col);
            g.fillRoundedRectangle (k, black ? 2.5f : 3.0f);

            // Mapa de calor: sube desde abajo según cuánto has cantado esa nota
            if (h > 0.02f)
            {
                const auto hk = k.withTop (k.getBottom() - k.getHeight() * jmin (1.0f, 0.25f + 0.75f * h));
                g.setGradientFill (ColourGradient (theme().orange.withAlpha (0.0f), 0.0f, hk.getY(),
                                                   theme().orange.withAlpha (0.9f * h), 0.0f, hk.getBottom(), false));
                g.fillRoundedRectangle (hk, black ? 2.5f : 3.0f);
            }
            if (glow > 0.02f)
            {
                g.setColour (accent.withAlpha (0.85f * glow));
                g.fillRoundedRectangle (k, black ? 2.5f : 3.0f);
            }

            if (! black)
            {
                g.setColour (Colours::black.withAlpha (0.12f));
                g.drawRoundedRectangle (k, 3.0f, 0.8f);
            }
            else if (inS < 0.5f)
            {
                g.setColour (Colours::black.withAlpha (0.25f));
                g.fillRoundedRectangle (k, 2.5f);
            }

            const auto labelArea = Rectangle<float> (k.getX(), k.getBottom() - 15.0f, k.getWidth(), 12.0f);
            if (inS > 0.5f)
            {
                if (! black)
                    drawText (g, noteName (pc, flats) + (pc == 0 ? String (midi / 12 - 1) : String()), labelArea,
                              (glow > 0.3f || ton > 0.5f || h > 0.5f ? Colours::white : Colours::black).withAlpha (glow > 0.3f || ton > 0.5f || h > 0.5f ? 0.95f : 0.55f),
                              EazyLookAndFeel::font (8.0f, ton > 0.5f));
            }
            else
            {
                g.setColour ((black ? Colours::white : Colours::black).withAlpha (0.25f * (1.0f - inS)));
                g.fillRect (Rectangle<float> (k.getWidth() * 0.4f, 1.5f).withCentre ({ k.getCentreX(), k.getBottom() - 8.0f }));
            }

            if (glow > 0.05f)
            {
                g.setColour (accent.withAlpha (0.5f * glow));
                g.drawRoundedRectangle (k.expanded (1.5f), 3.5f, 2.0f);
            }
        }
    }

    if (shownIn >= 0)
    {
        const int n = (int) std::floor (shownIn);
        const float frac = shownIn - (float) n;
        auto centreOf = [&] (int m)
        {
            const int pc = ((m % 12) + 12) % 12;
            return keyX (m) + (whiteOf[pc] < 0 ? whiteW * 0.29f : whiteW * 0.5f);
        };
        const float x = centreOf (n) + (centreOf (n + 1) - centreOf (n)) * frac;
        Path tri;
        tri.addTriangle (x - 5.0f, markerZone.getY(), x + 5.0f, markerZone.getY(), x, markerZone.getBottom());
        g.setColour (theme().pink);
        g.fillPath (tri);
    }
    g.restoreState();

    const auto lf = EazyLookAndFeel::font (8.5f, true, 0.08f);
    auto item = [&] (Colour c, const String& text, float w)
    {
        auto it = legend.removeFromLeft (w);
        g.setColour (c);
        g.fillRoundedRectangle (it.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 7.0f), 2.0f);
        it.removeFromLeft (5.0f);
        drawText (g, text, it, theme().textMid, lf, Justification::centredLeft);
    };
    item (theme().keyScaleWhite.darker (0.1f), "EN LA ESCALA", 92.0f);
    item (theme().pink, CharPointer_UTF8 ("T\xc3\x93NICA"), 66.0f);
    item (accent, "NOTA AFINADA", 90.0f);
    item (theme().orange, CharPointer_UTF8 ("LO QUE M\xc3\x81S CANTAS"), 120.0f);
    {
        auto it = legend.removeFromLeft (70.0f);
        auto tr = it.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 8.0f);
        Path tri;
        tri.addTriangle (tr.getX(), tr.getY(), tr.getRight(), tr.getY(), tr.getCentreX(), tr.getBottom());
        g.setColour (theme().pink);
        g.fillPath (tri);
        it.removeFromLeft (5.0f);
        drawText (g, "TU VOZ", it, theme().textMid, lf, Justification::centredLeft);
    }
}

void EazyTunePanel::drawSideBackground (Graphics& g, Rectangle<float> r)
{
    g.setGradientFill (ColourGradient (theme().sideTop, r.getX(), r.getY(), theme().sideBottom, r.getX(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRect (r.withWidth (1.5f));

    const auto thin = EazyLookAndFeel::font (30.0f, false, 0.02f);
    const auto bold = EazyLookAndFeel::font (30.0f, true, 0.02f);
    const float w1 = GlyphArrangement::getStringWidth (thin, "EAZY");
    const float w2 = GlyphArrangement::getStringWidth (bold, "TUNE");
    const float x0 = r.getCentreX() - (w1 + w2) * 0.5f;
    drawText (g, "EAZY", { x0, 24.0f, w1 + 2.0f, 36.0f }, theme().sideText.withAlpha (0.92f), thin, Justification::centredLeft);
    drawText (g, "TUNE", { x0 + w1, 24.0f, w2 + 2.0f, 36.0f }, theme().sideText, bold, Justification::centredLeft);
    drawText (g, CharPointer_UTF8 ("PITCH \xc2\xb7 CORRECTION"), { r.getX(), 60.0f, r.getWidth(), 14.0f },
              theme().pink, EazyLookAndFeel::font (9.0f, true, 0.2f));

    const auto sectionFont = EazyLookAndFeel::font (10.0f, true, 0.2f);
    drawText (g, "TUNE", { r.getX(), 158.0f, r.getWidth(), 12.0f }, theme().sideText.withAlpha (0.7f), EazyLookAndFeel::font (9.0f, true, 0.2f));
    drawText (g, "PRESET", { r.getX(), 276.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), sectionFont);
    drawText (g, "VOICE", { r.getX(), 366.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), sectionFont);
    drawText (g, "EAZY AUDIO", { r.getX(), 491.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.6f), EazyLookAndFeel::font (10.0f, true, 0.3f));
    drawText (g, "v" JucePlugin_VersionString, { r.getX(), 505.0f, r.getWidth(), 12.0f }, theme().sideText.withAlpha (0.35f), EazyLookAndFeel::font (9.0f));
}

void EazyTunePanel::drawSidePanel (Graphics& g, Rectangle<float> r)
{
    // Halo del botón TUNE que late con la voz
    const auto pc = Point<float> (r.getCentreX(), 128.0f);
    if (processor.apvts.getRawParameterValue ("active")->load() > 0.5f)
        radialGlow (g, pc, 46.0f + 8.0f * level * voicedAmt, theme().pink.withAlpha (0.18f + 0.3f * level * voicedAmt));

    const auto sectionFont = EazyLookAndFeel::font (10.0f, true, 0.2f);
    drawText (g, keyState.linked ? "KEY  (LINKED)" : "KEY", { r.getX(), 186.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), sectionFont);
    drawText (g, noteName (keyState.tonic, prefersFlats (keyState.tonic, keyState.scale)), { r.getX() + 40.0f, 204.0f, r.getWidth() - 80.0f, 26.0f },
              theme().sideText, EazyLookAndFeel::font (20.0f, true));

    const int pi = processor.getPresetIndex();
    const String desc = pi >= 0 ? String (EazyTuneProcessor::getPresets()[(size_t) pi].description) : String ("Tus propios ajustes");
    g.setColour (theme().sideText.withAlpha (0.5f));
    g.setFont (EazyLookAndFeel::font (9.0f));
    g.drawFittedText (desc, Rectangle<float> (r.getX() + 12.0f, 324.0f, r.getWidth() - 24.0f, 30.0f).toNearestInt(), Justification::centredTop, 2, 1.0f);

    drawText (g, "latency " + String (processor.getLatencyMs(), 1) + " ms", { r.getX(), 471.0f, r.getWidth(), 12.0f },
              theme().sideText.withAlpha (0.4f), EazyLookAndFeel::font (9.0f));

}

//==============================================================================
EazyTuneEditor::EazyTuneEditor (EazyTuneProcessor& p)
    : AudioProcessorEditor (p), panel ((loadThemePreference(), p)),
      trialOverlay ("eazytune", "Eazy Tune", { 272.0f, 20.0f, 156.0f, 22.0f }, theme().pink)
{
    addAndMakeVisible (panel);
    panel.setSize (EazyTunePanel::baseWidth, EazyTunePanel::baseHeight);
    panel.addChildComponent (trialOverlay);
    trialOverlay.setBounds (panel.getLocalBounds());

    setResizable (true, true);
    setResizeLimits (EazyTunePanel::baseWidth * 3 / 4, EazyTunePanel::baseHeight * 3 / 4,
                     EazyTunePanel::baseWidth * 2, EazyTunePanel::baseHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) EazyTunePanel::baseWidth / EazyTunePanel::baseHeight);
    setSize (EazyTunePanel::baseWidth, EazyTunePanel::baseHeight);
}

void EazyTuneEditor::resized()
{
    panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) EazyTunePanel::baseWidth));
}

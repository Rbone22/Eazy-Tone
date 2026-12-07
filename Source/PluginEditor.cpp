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
MixKnob::MixKnob()
{
    setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setMouseCursor (MouseCursor::UpDownLeftRightResizeCursor);
    setDoubleClickReturnValue (true, 100.0);
    setTooltip (CharPointer_UTF8 ("MIX: 0 % = solo tu voz ORIGINAL, 100 % = voz AFINADA. Arrastra arriba/abajo; doble clic = 100 %."));
}

void MixKnob::paint (Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float radius = size * 0.5f - 6.0f;
    const float thick = size * 0.11f;
    const auto& rp = getRotaryParameters();
    const float a0 = rp.startAngleRadians, a1 = rp.endAngleRadians;
    const float prop = (float) valueToProportionOfLength (getValue());
    const float aV = a0 + (a1 - a0) * prop;

    // Halo de color según la mezcla
    const auto mixCol = theme().pink.interpolatedWith (theme().cyan, prop);
    radialGlow (g, c, radius * 1.25f, mixCol.withAlpha (hover ? 0.32f : 0.2f));

    // Pista de fondo
    Path track;
    track.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, a1, true);
    g.setColour (theme().track.withAlpha (0.9f));
    g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

    // Arco de valor con degradado ORIGINAL (rosa) -> AFINADA (acento)
    if (prop > 0.001f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, a0, aV, true);
        ColourGradient grad (theme().pink, c.x - radius, c.y + radius, theme().cyan, c.x + radius, c.y + radius, false);
        grad.addColour (0.5, theme().pink.interpolatedWith (theme().cyan, 0.5f));
        g.setGradientFill (grad);
        g.strokePath (arc, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Marcas cada 25 %
    for (int i = 0; i <= 4; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 4.0f;
        const auto p1 = c.getPointOnCircumference (radius + thick * 0.5f + 3.0f, a);
        const auto p2 = c.getPointOnCircumference (radius + thick * 0.5f + 6.0f, a);
        g.setColour (theme().textMid.withAlpha (0.6f));
        g.drawLine ({ p1, p2 }, 1.2f);
    }

    // Disco central
    const float inner = radius - thick * 0.5f - 5.0f;
    auto disc = Rectangle<float> (inner * 2.0f, inner * 2.0f).withCentre (c);
    Path discPath;
    discPath.addEllipse (disc);
    DropShadow (Colours::black.withAlpha (0.35f), 10, { 0, 3 }).drawForPath (g, discPath);
    g.setGradientFill (ColourGradient (theme().knobTop, c.x, disc.getY(), theme().knobBottom, c.x, disc.getBottom(), false));
    g.fillEllipse (disc);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.drawEllipse (disc.reduced (0.5f), 1.0f);

    // Punto indicador sobre el arco
    const auto knobPos = c.getPointOnCircumference (radius, aV);
    g.setColour (Colours::white);
    g.fillEllipse (Rectangle<float> (thick * 0.95f, thick * 0.95f).withCentre (knobPos));
    g.setColour (mixCol);
    g.fillEllipse (Rectangle<float> (thick * 0.45f, thick * 0.45f).withCentre (knobPos));

    // Texto central: porcentaje y estado
    const int pct = roundToInt (getValue());
    const String state = pct <= 0 ? "ORIGINAL" : pct >= 100 ? "AFINADA" : "MEZCLA";
    g.setColour (Colours::white);
    g.setFont (EazyLookAndFeel::font (inner * 0.56f, true));
    g.drawText (String (pct) + "%", Rectangle<float> (disc.getX(), c.y - inner * 0.5f, disc.getWidth(), inner * 0.62f), Justification::centred, false);
    g.setColour (mixCol.brighter (0.4f));
    g.setFont (EazyLookAndFeel::font (jmax (7.5f, inner * 0.25f), true, 0.1f));
    g.drawText (state, Rectangle<float> (disc.getX(), c.y + inner * 0.16f, disc.getWidth(), inner * 0.32f), Justification::centred, false);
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

    setupKnob (retuneKnob, 0, "RETUNE SPEED: how fast the voice is pulled to the note. 0 ms = robotic hard-tune, 20-60 ms = natural, 100+ ms = subtle.");
    setupKnob (humanizeKnob, 1, "HUMANIZE: keeps long notes natural (vibrato and expression) while short notes are still corrected. 0 % = everything fully tuned.");
    humanizeKnob.onValueChange = [this] { repaint(); };
    retuneKnob.onValueChange = [this] { repaint(); };
    mixKnob.onValueChange = [this] { repaint(); };

    activeButton.setTooltip ("TUNE: turn pitch correction on / off.");
    linkButton.setTooltip ("LINK: follow the key detected by Eazy Keys on channel A, B, C or D (Eazy Keys must use the same channel). Click to change, OFF = manual key.");
    prevKey.setTooltip ("Previous key");
    nextKey.setTooltip ("Next key");

    auto& s = processor.apvts;
    prevKey.onClick = [this, &s] { setParam (s, "key", (float) (((int) s.getRawParameterValue ("key")->load() + 11) % 12)); };
    nextKey.onClick = [this, &s] { setParam (s, "key", (float) (((int) s.getRawParameterValue ("key")->load() + 1) % 12)); };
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
    prevPreset.setTooltip ("Previous preset");
    nextPreset.setTooltip ("Next preset");
    presetButton.setTooltip ("Voice style presets");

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

    for (auto* c : std::initializer_list<Component*> { &retuneKnob, &humanizeKnob, &mixKnob, &activeButton, &prevPreset, &nextPreset, &presetButton, &prevVoice, &nextVoice, &voiceButton, &prevKey, &nextKey,
                                                       &majorButton, &minorButton, &chromButton, &linkButton, &themeSelector })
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
    const float kY = tuneC.getY() + 40.0f;
    const float col = 96.0f;   // RETUNE y HUMANIZE; MIX ocupa el resto, más grande
    retuneKnob.setBounds   (Rectangle<float> (64.0f, 64.0f).withCentre ({ tuneC.getX() + 12.0f + col * 0.5f, kY + 30.0f }).toNearestInt());
    humanizeKnob.setBounds (Rectangle<float> (64.0f, 64.0f).withCentre ({ tuneC.getX() + 12.0f + col * 1.5f, kY + 30.0f }).toNearestInt());
    mixKnob.setBounds      (Rectangle<float> (94.0f, 94.0f).withCentre ({ tuneC.getRight() - 53.0f, tuneC.getY() + 76.0f }).toNearestInt());

    auto presetRow = Rectangle<float> (side.getX() + 12.0f, 232.0f, side.getWidth() - 24.0f, 28.0f);
    prevPreset.setBounds (presetRow.removeFromLeft (26.0f).toNearestInt());
    nextPreset.setBounds (presetRow.removeFromRight (26.0f).toNearestInt());
    presetButton.setBounds (presetRow.reduced (4.0f, 0.0f).toNearestInt());

    auto voiceRow = Rectangle<float> (side.getX() + 12.0f, 334.0f, side.getWidth() - 24.0f, 28.0f);
    prevVoice.setBounds (voiceRow.removeFromLeft (26.0f).toNearestInt());
    nextVoice.setBounds (voiceRow.removeFromRight (26.0f).toNearestInt());
    voiceButton.setBounds (voiceRow.reduced (4.0f, 0.0f).toNearestInt());

    prevKey.setBounds (Rectangle<float> (keyC.getX() + 14.0f, keyC.getY() + 36.0f, 30.0f, 26.0f).toNearestInt());
    nextKey.setBounds (Rectangle<float> (keyC.getRight() - 44.0f, keyC.getY() + 36.0f, 30.0f, 26.0f).toNearestInt());

    auto pills = Rectangle<float> (keyC.getX() + 10.0f, keyC.getY() + 70.0f, keyC.getWidth() - 20.0f, 22.0f);
    const float w = pills.getWidth() / 3.0f;
    majorButton.setBounds (pills.removeFromLeft (w).reduced (2.0f, 0.0f).toNearestInt());
    minorButton.setBounds (pills.removeFromLeft (w).reduced (2.0f, 0.0f).toNearestInt());
    chromButton.setBounds (pills.reduced (2.0f, 0.0f).toNearestInt());

    linkButton.setBounds (Rectangle<float> (sourceBar.getRight() - 84.0f, sourceBar.getY() + 4.0f, 80.0f, sourceBar.getHeight() - 8.0f).toNearestInt());

    activeButton.setBounds (Rectangle<float> (64.0f, 64.0f).withCentre ({ side.getCentreX(), 140.0f }).toNearestInt());
    themeSelector.setBounds (Rectangle<float> (side.getWidth() - 20.0f, 26.0f).withCentre ({ side.getCentreX(), 418.0f }).toNearestInt());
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

    static const char* voiceNames[] = { "Soprano", "Alto/Tenor", "Low Male", "Instrument" };
    const String vName = voiceNames[jlimit (0, 3, (int) processor.apvts.getRawParameterValue ("voice")->load())];
    if (voiceButton.getButtonText() != vName)
        voiceButton.setButtonText (vName);
}

void EazyTunePanel::timerCallback()
{
    keyState = processor.getKeyState();
    meter = processor.getMeter();
    processor.getHistory (histIn.data(), histOut.data(), (int) histIn.size());

    auto smooth = [] (float& v, float target)
    {
        if (target < 0) { v = -1.0f; return; }
        v = v < 0 ? target : v + (target - v) * 0.35f;
    };
    smooth (shownIn, meter.inputMidi);
    smooth (shownOut, meter.outputMidi);
    shownTarget = meter.targetMidi;
    if (shownTarget > 0)
        graphCentre += (shownTarget - graphCentre) * 0.08f;

    // Animación del piano
    const auto mask = EazyTuneProcessor::scaleMask (keyState.tonic, keyState.scale);
    for (size_t i = 0; i < 12; ++i)
    {
        scaleLevel[i] += ((mask[i] ? 1.0f : 0.0f) - scaleLevel[i]) * 0.18f;
        const bool isTonic = keyState.scale != 2 && (int) i == keyState.tonic;
        tonicLevel[i] += ((isTonic ? 1.0f : 0.0f) - tonicLevel[i]) * 0.18f;
    }
    for (auto& k : keyGlow) k *= 0.86f;
    if (shownTarget >= 0 && meter.inputMidi >= 0)
    {
        const int t = jlimit (0, 127, roundToInt (shownTarget));
        keyGlow[(size_t) t] = 1.0f;
        // Desplaza el teclado (3 octavas) para que la voz quede dentro
        float wantStart = pianoStart;
        if (shownTarget < pianoStart + 4.0f || shownTarget > pianoStart + 32.0f)
            wantStart = 12.0f * std::floor ((shownTarget - 12.0f) / 12.0f);
        pianoStart += (jlimit (24.0f, 72.0f, wantStart) - pianoStart) * 0.12f;
    }

    ++frame;
    updateButtons();
    repaint();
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
    drawBody (g);
    drawScreen (g, screen);
    drawSourceBar (g, sourceBar);
    drawKeyCard (g, keyC);
    drawTuneCard (g, tuneC);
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

void EazyTunePanel::drawScreen (Graphics& g, Rectangle<float> r)
{
    Path bezel;
    bezel.addRoundedRectangle (r.expanded (6.0f), 16.0f);
    DropShadow (Colours::black.withAlpha (0.18f), 14, { 0, 4 }).drawForPath (g, bezel);
    g.setGradientFill (ColourGradient (theme().bezelTop, r.getX(), r.getY() - 6.0f, theme().bezelBottom, r.getX(), r.getBottom() + 6.0f, false));
    g.fillPath (bezel);

    Path scr;
    scr.addRoundedRectangle (r, 11.0f);
    g.saveState();
    g.reduceClipRegion (scr);

    auto left = r.withWidth (r.getWidth() * 0.42f);
    auto right = r.withTrimmedLeft (left.getWidth());
    const float breathe = 0.85f + 0.15f * std::sin ((float) frame * 0.05f);
    const bool voiced = meter.inputMidi >= 0;

    if (theme().vividScreen)
    {
        ColourGradient grad (theme().orange, r.getX(), r.getY(), theme().cyan, r.getRight(), r.getY(), false);
        grad.addColour (0.45, theme().pink);
        g.setGradientFill (grad);
        g.fillRect (r);
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.0f), 0.0f, r.getY(), Colours::black.withAlpha (0.3f), 0.0f, r.getBottom(), false));
        g.fillRect (r);
    }
    else
    {
        g.setColour (theme().screen);
        g.fillRect (r);
        radialGlow (g, { left.getCentreX(), r.getBottom() + 30.0f }, 180.0f, theme().pink.withAlpha ((voiced ? 0.55f : 0.25f) * breathe));
        radialGlow (g, { right.getCentreX(), r.getBottom() + 30.0f }, 220.0f, theme().cyan.withAlpha (0.3f * breathe));
    }

    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + 40.0f, false));
    g.fillRect (r.withHeight (40.0f));
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawVerticalLine ((int) left.getRight(), r.getY() + 18.0f, r.getBottom() - 18.0f);

    drawNoteHalf (g, left);
    drawGraphHalf (g, right);
    g.restoreState();

    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 11.0f, 1.0f);
}

void EazyTunePanel::drawNoteHalf (Graphics& g, Rectangle<float> r)
{
    auto area = r.reduced (18.0f, 14.0f);
    drawText (g, "NOTE", area.removeFromTop (16.0f), Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (10.5f, true, 0.25f), Justification::centredLeft);

    const bool flats = prefersFlats (keyState.tonic, keyState.scale);
    auto main = area.removeFromTop (74.0f);
    if (shownTarget >= 0 && meter.inputMidi >= 0)
        drawText (g, midiName (shownTarget, flats), main, Colours::white, EazyLookAndFeel::font (58.0f, true));
    else
        drawText (g, processor.apvts.getRawParameterValue ("active")->load() > 0.5f ? "sing..." : "off", main,
                  Colours::white.withAlpha (0.5f), EazyLookAndFeel::font (24.0f));

    // Medidor de cents: entrada (rosa) y salida (blanca) respecto a la nota objetivo
    area.removeFromTop (6.0f);
    auto meterR = area.removeFromTop (14.0f).reduced (4.0f, 3.0f);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.fillRoundedRectangle (meterR, 4.0f);
    g.setColour (Colours::white.withAlpha (0.5f));
    g.fillRect (meterR.getCentreX() - 0.75f, meterR.getY() - 3.0f, 1.5f, meterR.getHeight() + 6.0f);

    auto mark = [&] (float cents, Colour c, float size)
    {
        const float x = jmap (jlimit (-50.0f, 50.0f, cents), -50.0f, 50.0f, meterR.getX(), meterR.getRight());
        g.setColour (c);
        g.fillEllipse (Rectangle<float> (size, size).withCentre ({ x, meterR.getCentreY() }));
    };

    String info = "-50                    0                    +50";
    if (shownTarget >= 0 && shownIn >= 0)
    {
        const float inC = (shownIn - shownTarget) * 100.0f;
        const float outCents = (shownOut - shownTarget) * 100.0f;
        mark (inC, theme().vividScreen ? Colours::black.withAlpha (0.6f) : theme().pink, 10.0f);
        mark (outCents, Colours::white, 8.0f);
        info = "in " + String (inC >= 0 ? "+" : "") + String (roundToInt (inC)) + " c" + arrow + "out "
             + String (outCents >= 0 ? "+" : "") + String (roundToInt (outCents)) + " c";
    }
    drawText (g, info, area.removeFromTop (18.0f), Colours::white.withAlpha (0.6f), EazyLookAndFeel::font (10.5f));
}

void EazyTunePanel::drawGraphHalf (Graphics& g, Rectangle<float> r)
{
    auto area = r.reduced (16.0f, 14.0f);
    auto header = area.removeFromTop (16.0f);
    drawText (g, "PITCH", header, Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (10.5f, true, 0.25f), Justification::centredLeft);
    drawText (g, keyName (keyState.tonic, keyState.scale), header, Colours::white.withAlpha (0.55f), EazyLookAndFeel::font (10.0f), Justification::centredRight);

    auto plot = area.reduced (0.0f, 6.0f);
    const float range = 5.0f; // semitonos arriba/abajo
    auto yOf = [&] (float midi) { return jmap (midi, graphCentre - range, graphCentre + range, plot.getBottom(), plot.getY()); };

    // Líneas de las notas de la escala
    const auto mask = EazyTuneProcessor::scaleMask (keyState.tonic, keyState.scale);
    const bool flats = prefersFlats (keyState.tonic, keyState.scale);
    for (int n = (int) std::floor (graphCentre - range); n <= (int) std::ceil (graphCentre + range); ++n)
    {
        const float y = yOf ((float) n);
        if (y < plot.getY() || y > plot.getBottom()) continue;
        const bool inScale = mask[(size_t) (((n % 12) + 12) % 12)];
        const bool tonic = ((n % 12) + 12) % 12 == keyState.tonic;
        g.setColour (Colours::white.withAlpha (tonic ? 0.3f : inScale ? 0.14f : 0.04f));
        g.drawHorizontalLine ((int) y, plot.getX() + 22.0f, plot.getRight());
        if (inScale)
            drawText (g, noteName (n, flats), { plot.getX(), y - 6.0f, 20.0f, 12.0f },
                      Colours::white.withAlpha (tonic ? 0.8f : 0.45f), EazyLookAndFeel::font (8.0f, tonic), Justification::centredLeft);
    }

    // Curvas: entrada (fina) y salida corregida (gruesa)
    const int points = 400;
    const int start = (int) histIn.size() - points;
    auto curve = [&] (const std::vector<float>& h, Colour c, float thickness)
    {
        Path p;
        bool drawing = false;
        for (int i = 0; i < points; ++i)
        {
            const float v = h[(size_t) (start + i)];
            const float x = jmap ((float) i, 0.0f, (float) (points - 1), plot.getX() + 22.0f, plot.getRight());
            if (v < 0 || std::abs (v - graphCentre) > range + 1.0f) { drawing = false; continue; }
            const float y = jlimit (plot.getY(), plot.getBottom(), yOf (v));
            if (! drawing) { p.startNewSubPath (x, y); drawing = true; }
            else p.lineTo (x, y);
        }
        g.setColour (c);
        g.strokePath (p, PathStrokeType (thickness, PathStrokeType::curved, PathStrokeType::rounded));
    };
    curve (histIn, Colours::white.withAlpha (0.35f), 1.2f);
    curve (histOut, theme().vividScreen ? Colours::white : theme().cyan, 2.2f);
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
    g.setColour (dotC.withAlpha (0.3f));
    g.fillEllipse (dot.expanded (3.0f));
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
        detail = "waiting for Eazy Keys on LINK " + ch;
    }
    else
    {
        label = "MANUAL";
        detail = "key set by hand" + sep + keyName (keyState.tonic, keyState.scale) + sep + "A4 " + String (keyState.referenceHz, 1) + " Hz";
    }

    const auto bold = EazyLookAndFeel::font (10.5f, true, 0.15f);
    const float lw = GlyphArrangement::getStringWidth (bold, label) + 10.0f;
    drawText (g, label, textArea.removeFromLeft (lw), theme().textDark, bold, Justification::centredLeft);
    drawText (g, detail, textArea, theme().textMid, EazyLookAndFeel::font (11.0f), Justification::centredLeft);
}

void EazyTunePanel::drawKeyCard (Graphics& g, Rectangle<float> r)
{
    EazyLookAndFeel::drawCard (g, r, keyState.linked ? "KEY  (LINKED)" : "KEY");
    const bool flats = prefersFlats (keyState.tonic, keyState.scale);
    drawText (g, noteName (keyState.tonic, flats), { r.getX() + 44.0f, r.getY() + 34.0f, r.getWidth() - 88.0f, 30.0f },
              theme().textDark, EazyLookAndFeel::font (24.0f, true));
    drawMiniKeyboard (g, { r.getX() + 14.0f, r.getY() + 102.0f, r.getWidth() - 28.0f, 40.0f });
}

void EazyTunePanel::drawMiniKeyboard (Graphics& g, Rectangle<float> r)
{
    static const int whites[7] = { 0, 2, 4, 5, 7, 9, 11 };
    static const int blacks[5] = { 1, 3, 6, 8, 10 };
    static const float blackPos[5] = { 1.0f, 2.0f, 4.0f, 5.0f, 6.0f };
    const auto mask = EazyTuneProcessor::scaleMask (keyState.tonic, keyState.scale);

    Path outline;
    outline.addRoundedRectangle (r, 4.0f);
    DropShadow (Colours::black.withAlpha (0.2f), 6, { 0, 2 }).drawForPath (g, outline);

    const float w = r.getWidth() / 7.0f;
    for (int i = 0; i < 7; ++i)
    {
        const int pc = whites[i];
        auto k = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (0.6f, 0.0f);
        g.setColour (pc == keyState.tonic && keyState.scale != 2 ? theme().pink : mask[(size_t) pc] ? theme().keyScaleWhite : theme().keyWhite);
        g.fillRoundedRectangle (k, 3.0f);
        g.setColour (Colours::black.withAlpha (0.12f));
        g.drawRoundedRectangle (k, 3.0f, 0.8f);
    }
    for (int i = 0; i < 5; ++i)
    {
        const int pc = blacks[i];
        auto k = Rectangle<float> (w * 0.58f, r.getHeight() * 0.6f).withPosition (r.getX() + w * blackPos[i] - w * 0.29f, r.getY());
        g.setColour (pc == keyState.tonic && keyState.scale != 2 ? theme().pink : mask[(size_t) pc] ? theme().keyScaleBlack : theme().keyBlack);
        g.fillRoundedRectangle (k, 2.5f);
    }
}

void EazyTunePanel::drawTuneCard (Graphics& g, Rectangle<float> r)
{
    const float col2 = 96.0f;
    EazyLookAndFeel::drawCard (g, r, "TUNE");
    const float labelY = r.getY() + 106.0f;
    auto knob = [&] (Slider& s, const String& name)
    {
        const float cx = s.getBounds().toFloat().getCentreX();
        drawText (g, name, { cx - 46.0f, labelY, 92.0f, 14.0f }, theme().textDark, EazyLookAndFeel::font (10.0f, true, 0.12f));
        EazyLookAndFeel::drawValueBox (g, { cx - 32.0f, labelY + 18.0f, 64.0f, 22.0f }, s.getTextFromValue (s.getValue()));
    };
    knob (retuneKnob, "RETUNE");
    knob (humanizeKnob, "HUMANIZE");

    // MIX: extremos ORIGINAL / AFINADA bajo los finales del arco y etiqueta
    const auto mb = mixKnob.getBounds().toFloat();
    const auto small = EazyLookAndFeel::font (7.5f, true, 0.06f);
    drawText (g, "ORIGINAL", { mb.getX() - 8.0f, mb.getBottom() - 2.0f, 48.0f, 10.0f }, theme().pink, small);
    drawText (g, "AFINADA",  { mb.getRight() - 40.0f, mb.getBottom() - 2.0f, 48.0f, 10.0f }, theme().cyan, small);
    drawText (g, "MIX", { mb.getCentreX() - 46.0f, labelY + 26.0f, 92.0f, 14.0f }, theme().textDark, EazyLookAndFeel::font (10.0f, true, 0.12f));

    // Separador entre las perillas de corrección y la de mezcla
    g.setColour (theme().textMid.withAlpha (0.18f));
    g.drawVerticalLine ((int) (r.getX() + 12.0f + col2 * 2.0f + 2.0f), r.getY() + 44.0f, r.getBottom() - 16.0f);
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
    EazyLookAndFeel::drawCard (g, r, {});

    auto area = r.reduced (12.0f, 8.0f);
    auto legend = area.removeFromBottom (14.0f);
    auto markerZone = area.removeFromTop (9.0f);
    auto keys = area.reduced (0.0f, 1.0f);

    static const int whiteOf[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };
    const int octaves = 3;
    const float whiteW = keys.getWidth() / (7.0f * (float) octaves);
    const bool flats = prefersFlats (keyState.tonic, keyState.scale);

    // Desplazamiento animado en notas blancas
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
            if (glow > 0.05f) k = k.translated (0.0f, 1.5f * glow);   // tecla "pulsada"

            Colour col = black ? theme().keyBlack.interpolatedWith (theme().keyScaleBlack, inS)
                               : offWhite.interpolatedWith (theme().keyScaleWhite, inS);
            col = col.interpolatedWith (theme().pink, ton * 0.85f);
            col = col.interpolatedWith (accent, glow * 0.9f);
            g.setColour (col);
            g.fillRoundedRectangle (k, black ? 2.5f : 3.0f);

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

            // Fuera de la escala: pequeña raya; en la escala: nombre de la nota
            const auto labelArea = Rectangle<float> (k.getX(), k.getBottom() - 15.0f, k.getWidth(), 12.0f);
            if (inS > 0.5f)
            {
                if (! black)
                    drawText (g, noteName (pc, flats) + (pc == 0 ? String (midi / 12 - 1) : String()), labelArea,
                              (glow > 0.3f || ton > 0.5f ? Colours::white : Colours::black).withAlpha (glow > 0.3f || ton > 0.5f ? 0.9f : 0.55f),
                              EazyLookAndFeel::font (8.0f, ton > 0.5f));
            }
            else
            {
                g.setColour ((black ? Colours::white : Colours::black).withAlpha (0.25f * (1.0f - inS)));
                g.fillRect (Rectangle<float> (k.getWidth() * 0.4f, 1.5f).withCentre ({ k.getCentreX(), k.getBottom() - 8.0f }));
            }

            if (glow > 0.05f)
            {
                g.setColour (accent.withAlpha (0.45f * glow));
                g.drawRoundedRectangle (k.expanded (1.0f), 3.0f, 2.0f);
            }
        }
    }

    // Marcador de la voz original (rosa), se desliza de forma continua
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

    // Leyenda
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
    item (offWhite, "FUERA", 60.0f);
    item (theme().pink, CharPointer_UTF8 ("T\xc3\x93NICA"), 70.0f);
    item (accent, "NOTA AFINADA", 92.0f);
    {
        auto it = legend.removeFromLeft (80.0f);
        auto tr = it.removeFromLeft (10.0f).withSizeKeepingCentre (10.0f, 8.0f);
        Path tri;
        tri.addTriangle (tr.getX(), tr.getY(), tr.getRight(), tr.getY(), tr.getCentreX(), tr.getBottom());
        g.setColour (theme().pink);
        g.fillPath (tri);
        it.removeFromLeft (5.0f);
        drawText (g, "TU VOZ", it, theme().textMid, lf, Justification::centredLeft);
    }
    drawText (g, keyName (keyState.tonic, keyState.scale), legend, theme().textDark, EazyLookAndFeel::font (9.0f, true, 0.06f), Justification::centredRight);
}

void EazyTunePanel::drawSidePanel (Graphics& g, Rectangle<float> r)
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
    drawText (g, "EAZY", { x0, 34.0f, w1 + 2.0f, 36.0f }, theme().sideText.withAlpha (0.92f), thin, Justification::centredLeft);
    drawText (g, "TUNE", { x0 + w1, 34.0f, w2 + 2.0f, 36.0f }, theme().sideText, bold, Justification::centredLeft);
    drawText (g, CharPointer_UTF8 ("PITCH \xc2\xb7 CORRECTION"), { r.getX(), 70.0f, r.getWidth(), 14.0f },
              theme().pink, EazyLookAndFeel::font (9.0f, true, 0.2f));

    drawText (g, "TUNE", { r.getX(), 176.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), EazyLookAndFeel::font (10.5f, true, 0.2f));

    drawText (g, "PRESET", { r.getX(), 212.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), EazyLookAndFeel::font (10.5f, true, 0.2f));
    const int pi = processor.getPresetIndex();
    const String desc = pi >= 0 ? String (EazyTuneProcessor::getPresets()[(size_t) pi].description) : String ("Your own settings");
    g.setColour (theme().sideText.withAlpha (0.5f));
    g.setFont (EazyLookAndFeel::font (9.5f));
    g.drawFittedText (desc, Rectangle<float> (r.getX() + 14.0f, 264.0f, r.getWidth() - 28.0f, 36.0f).toNearestInt(), Justification::centredTop, 3, 1.0f);

    drawText (g, "VOICE", { r.getX(), 314.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.85f), EazyLookAndFeel::font (10.5f, true, 0.2f));

    drawText (g, "latency " + String (processor.getLatencyMs(), 1) + " ms", { r.getX(), 462.0f, r.getWidth(), 12.0f },
              theme().sideText.withAlpha (0.35f), EazyLookAndFeel::font (9.0f));

    drawText (g, "EAZY AUDIO", { r.getX(), 484.0f, r.getWidth(), 14.0f }, theme().sideText.withAlpha (0.6f), EazyLookAndFeel::font (10.0f, true, 0.3f));
    drawText (g, "v" JucePlugin_VersionString, { r.getX(), 498.0f, r.getWidth(), 12.0f }, theme().sideText.withAlpha (0.35f), EazyLookAndFeel::font (9.0f));
}

//==============================================================================
EazyTuneEditor::EazyTuneEditor (EazyTuneProcessor& p)
    : AudioProcessorEditor (p), panel ((loadThemePreference(), p))
{
    addAndMakeVisible (panel);
    panel.setSize (EazyTunePanel::baseWidth, EazyTunePanel::baseHeight);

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

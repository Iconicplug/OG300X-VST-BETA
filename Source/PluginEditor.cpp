#include "PluginEditor.h"
#include <BinaryData.h>

using namespace juce;
using og::makeFont;

namespace
{
constexpr float K = 700.0f / 1344.0f;                       // escala diseño -> píxeles
inline float P (float v) { return v * K; }
inline Rectangle<int> R (float x, float y, float w, float h)
{
    return { roundToInt (P (x)), roundToInt (P (y)), roundToInt (P (w)), roundToInt (P (h)) };
}
float textWidth (const Font& f, const String& s)
{
    GlyphArrangement ga; ga.addLineOfText (f, s, 0.0f, 0.0f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}
} // namespace

//==============================================================================
OG300XAudioProcessorEditor::OG300XAudioProcessorEditor (OG300XAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    setSize (700, 400);
    setResizable (false, false);
    auto& apvts = proc.apvts;

    // ---------------------------------------------------------------- perillas
    struct KD { const char* id; float x, y; bool small; Colour c; };
    const Colour W = og::col::white, Rd = og::col::red, Or = og::col::orange;
    const KD defs[] = {
        { "inputGain", 128, 247, false, W }, { "compressor", 128, 378, false, W }, { "trackingSens", 128, 505, false, W },
        { "pitchShift", 403, 378, false, W }, { "glide", 403, 505, false, W },     { "detune", 403, 630, false, W },
        { "cutoff", 673, 247, false, Rd },    { "resonance", 673, 378, false, Rd }, { "envMod", 673, 505, false, Rd },
        { "attack", 673, 630, false, Or },    { "keyTrack", 786, 630, true, W },
        { "lfoRate", 947, 247, false, Rd },   { "lfoDepth", 947, 378, false, W },
        { "synthLevel", 1111, 247, false, Rd }, { "hexFuzz", 1111, 378, false, Or },
        { "chorusRate", 1111, 505, false, Or }, { "masterOut", 1111, 630, false, W } };

    for (auto& d : defs)
    {
        auto k = std::make_unique<og::Knob> (d.c);
        const float sz = d.small ? 40.0f : 64.0f;
        k->setBounds (roundToInt (P (d.x) - sz / 2), roundToInt (P (d.y) - sz / 2), (int) sz, (int) sz);
        addAndMakeVisible (*k);
        auto* par = apvts.getParameter (d.id);
        knobAtt.push_back (std::make_unique<SliderParameterAttachment> (*par, *k));
        k->setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
        knobs.push_back (std::move (k));
    }

    // ---------------------------------------------------------------- interruptores
    using Item = og::ChoiceSwitch::Item;
    auto addSwitch = [&] (const char* id, std::vector<Item> items, float x, float y0, float pitch)
    {
        auto s = std::make_unique<og::ChoiceSwitch> (*apvts.getParameter (id), std::move (items), P (pitch), 44.0f);
        s->setBounds (s->getIdealBounds (P (x), P (y0)));
        addAndMakeVisible (*s);
        switches.push_back (std::move (s));
    };
    addSwitch ("mode",      { { "SINGLE", 0 }, { "DUET", 1 }, { "OCTAVE", 2 }, { "FUZZ BLEND", 3 } }, 402, 218, 18);
    addSwitch ("source",    { { "GUITAR", 0 }, { "HEX", 1 }, { "LINE", 2 } }, 127, 612, 18);
    addSwitch ("waveform",  { { "SAW", 0 }, { "TRAPEZOID", 1 } }, 504, 618, 28);
    addSwitch ("envMode",   { { "NORMAL", 0 }, { "OFF", 1 }, { "INVERT", 2 } }, 786, 485, 18);
    addSwitch ("lfoWave",   { { "TRIANGLE", 0 }, { "SINE", 1 } }, 947, 493, 18);
    addSwitch ("lfoTarget", { { "VCO", 0 }, { "VCF", 1 }, { "BOTH", 2 } }, 947, 612, 18);
    addSwitch ("chorus",    { { "OFF", 0 }, { "I", 1 }, { "II", 2 } }, 1222, 358, 18);
    addSwitch ("dryBlend",  { { "ON", 1 }, { "OFF", 0 } }, 1222, 491, 26);

    // ---------------------------------------------------------------- interruptores de la barra inferior
    auto addToggle = [&] (const char* id, const char* text, float x, float w)
    {
        auto t = std::make_unique<og::MiniToggle> (*apvts.getParameter (id), text);
        t->setBounds (roundToInt (P (x)), roundToInt (P (742)) - 7, (int) w, 14);
        addAndMakeVisible (*t);
        toggles.push_back (std::move (t));
    };
    addToggle ("polyMode",      "POLY / MONO MODE", 736, 104);
    addToggle ("oversampling",  "OVERSAMPLING 4X",  940, 100);
    addToggle ("outputLimiter", "OUTPUT LIMITER",   1138, 94);

    // ---------------------------------------------------------------- LEDs
    auto addLed = [&] (Colour c, float x, float y) -> og::Led*
    {
        auto l = std::make_unique<og::Led> (c);
        l->setBounds (roundToInt (P (x)) - 6, roundToInt (P (y)) - 6, 12, 12);
        addAndMakeVisible (*l);
        leds.push_back (std::move (l));
        return leds.back().get();
    };
    ledSignal  = addLed (og::col::ledAmber, 219, 228);
    ledClip    = addLed (og::col::ledRed,   270, 228);
    ledWave    = addLed (og::col::ledAmber, 505, 567);
    ledLfoWave = addLed (og::col::ledRed,   947, 441);
    ledTarget  = addLed (og::col::ledRed,   947, 567);
    ledChorus  = addLed (og::col::ledRed,   1222, 298);

    // ---------------------------------------------------------------- barra superior
    addAndMakeVisible (display);
    display.setBounds (R (416, 30, 320, 42));
    display.onClick = [this] { showPresetMenu(); };

    prevBtn.setBounds (R (737, 30, 36, 42));  prevBtn.onClick = [this] { proc.presetManager.previousPreset(); };
    nextBtn.setBounds (R (773, 30, 36, 42));  nextBtn.onClick = [this] { proc.presetManager.nextPreset(); };
    saveBtn.setBounds (R (822, 30, 53, 42));  saveBtn.onClick = [this] { saveUserPreset(); };
    loadBtn.setBounds (R (875, 30, 53, 42));  loadBtn.onClick = [this] { loadUserPreset(); };
    bypassBtn.setBounds (R (1141, 30, 60, 42));
    trackBtn.setBounds (R (1206, 30, 84, 42)); trackBtn.setComponentID ("track");
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &loadBtn, &bypassBtn, &trackBtn }) addAndMakeVisible (*b);
    bypassBtn.setClickingTogglesState (true);
    trackBtn.setClickingTogglesState (true);
    bypassAtt = std::make_unique<ButtonParameterAttachment> (*apvts.getParameter ("bypass"), bypassBtn);
    trackAtt  = std::make_unique<ButtonParameterAttachment> (*apvts.getParameter ("fastTracking"), trackBtn);
    trackBtn.setColour (TextButton::buttonOnColourId, Colours::transparentBlack);

    addAndMakeVisible (inMeter);  inMeter.setBounds (R (1030, 34, 92, 13));
    addAndMakeVisible (outMeter); outMeter.setBounds (R (1030, 54, 92, 13));

    timerCallback();
    startTimerHz (30);
}

OG300XAudioProcessorEditor::~OG300XAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void OG300XAudioProcessorEditor::timerCallback()
{
    inMeter.setLevel (proc.inputMeter.load());
    outMeter.setLevel (proc.outputMeter.load());

    if (proc.clipFlag.exchange (false)) clipHold = 6;
    ledClip->setOn (clipHold > 0); if (clipHold > 0) --clipHold;
    ledSignal->setOn (proc.signalFlag.load());

    auto raw = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    ledWave->setOn (raw ("waveform") > 0.5f);
    ledChorus->setOn (raw ("chorus") > 0.5f);
    const bool lfoActive = raw ("lfoDepth") > 0.005f;
    blinkTime += 1.0f / 30.0f;
    ledLfoWave->setOn (lfoActive && std::fmod (blinkTime * raw ("lfoRate"), 1.0f) < 0.5f);
    ledTarget->setOn (lfoActive);

    display.setText (proc.presetManager.getCurrentName());
    const String t = raw ("fastTracking") > 0.5f ? "TRACKING\nFAST" : "TRACKING\nSMOOTH";
    if (trackBtn.getButtonText() != t) trackBtn.setButtonText (t);
}

//==============================================================================
void OG300XAudioProcessorEditor::showPresetMenu()
{
    PopupMenu menu;
    menu.setLookAndFeel (&laf);
    const int cur = proc.presetManager.getCurrentIndex();
    menu.addItem (3000, "Default", true, cur < 0 && proc.presetManager.getCurrentName() == "Default");
    menu.addSeparator();
    for (int i = 0; i < PresetManager::numFactoryPresets; ++i)
        menu.addItem (i + 1, String::formatted ("%02d - ", i + 1) + proc.presetManager.getFactoryName (i), true, i == cur);

    auto files = proc.presetManager.getUserPresetFiles();
    if (! files.isEmpty())
    {
        menu.addSeparator();
        menu.addSectionHeader ("User presets");
        for (int i = 0; i < files.size(); ++i) menu.addItem (1000 + i, files[i].getFileNameWithoutExtension());
    }

    SafePointer<OG300XAudioProcessorEditor> safe (this);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (display).withMaximumNumColumns (2),
                        [safe, files] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 3000)  safe->proc.presetManager.loadDefault();
        else if (r >= 1000) safe->proc.presetManager.loadUserPreset (files[r - 1000]);
        else           safe->proc.presetManager.loadFactoryPreset (r - 1);
    });
}

void OG300XAudioProcessorEditor::saveUserPreset()
{
    chooser = std::make_unique<FileChooser> ("Save preset", PresetManager::getUserDirectory().getChildFile ("My Preset.og300x"), "*.og300x");
    SafePointer<OG300XAudioProcessorEditor> safe (this);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [safe] (const FileChooser& fc)
    {
        auto f = fc.getResult();
        if (safe != nullptr && f != File()) safe->proc.presetManager.saveUserPreset (f);
    });
}

void OG300XAudioProcessorEditor::loadUserPreset()
{
    chooser = std::make_unique<FileChooser> ("Load preset", PresetManager::getUserDirectory(), "*.og300x");
    SafePointer<OG300XAudioProcessorEditor> safe (this);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [safe] (const FileChooser& fc)
    {
        auto f = fc.getResult();
        if (safe != nullptr && f.existsAsFile()) safe->proc.presetManager.loadUserPreset (f);
    });
}

//==============================================================================
//  FONDO VECTORIAL (sustituye al bitmap con perillas "horneadas": todo es dibujo + controles vivos)
//==============================================================================
void OG300XAudioProcessorEditor::paint (Graphics& g)
{
    g.addTransform (AffineTransform::scale (K));
    drawChassis (g);
    drawTopBar (g);
    drawPanels (g);
    drawSchematics (g);
    drawLabels (g);
}

void OG300XAudioProcessorEditor::drawChassis (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xffbb2729), 0, 0, Colour (0xff821113), 0, 767, false));
    g.fillRect (0, 0, 1344, 767);

    Random r (11);                                                   // cepillado metálico
    for (int y = 0; y < 767; ++y)
    {
        g.setColour ((r.nextBool() ? Colours::white : Colours::black).withAlpha (r.nextFloat() * 0.045f));
        g.fillRect (0, y, 1344, 1);
    }

    // rieles laterales
    g.setGradientFill (ColourGradient (Colour (0xff8b1214), 0, 0, Colour (0xffcf3335), 26, 0, false));
    g.fillRect (0, 0, 26, 767);
    g.setGradientFill (ColourGradient (Colour (0xffcf3335), 1318, 0, Colour (0xff8b1214), 1344, 0, false));
    g.fillRect (1318, 0, 26, 767);
    g.setColour (Colour (0xff4d0a0b)); g.fillRect (26, 0, 2, 767); g.fillRect (1316, 0, 2, 767);

    // barra inferior
    g.setGradientFill (ColourGradient (Colour (0xff8e1517), 0, 722, Colour (0xff5d0b0d), 0, 767, false));
    g.fillRect (28, 722, 1288, 45);
    g.setColour (Colour (0xff3b0607)); g.fillRect (28, 722, 1288, 2);
    g.setColour (Colour (0x30ffffff)); g.fillRect (28, 724, 1288, 1);
}

void OG300XAudioProcessorEditor::drawTopBar (Graphics& g)
{
    auto bar = Rectangle<float> (28, 8, 1288, 87);
    g.setGradientFill (ColourGradient (Colour (0xff232326), 0, 8, Colour (0xff0b0b0c), 0, 95, false));
    g.fillRoundedRectangle (bar, 8);
    g.setColour (Colour (0xff48484d)); g.drawRoundedRectangle (bar, 8, 1.5f);

    // Logo original de la marca (wordmark + subtítulo + cerebro), recurso incrustado con transparencia
    static const Image logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (logo, Rectangle<float> (48, 14, 344, 76), RectanglePlacement::stretchToFit);

    g.setColour (Colour (0xffa4a4aa)); g.setFont (makeFont (12.0f, false));
    g.drawText ("INP", Rectangle<float> (990, 32, 36, 18), Justification::centredRight, false);
    g.drawText ("OUT", Rectangle<float> (990, 51, 36, 18), Justification::centredRight, false);
}

void OG300XAudioProcessorEditor::drawPanels (Graphics& g)
{
    struct Pn { float x0, x1; const char* title; };
    const Pn panels[] = { { 57, 313, "INPUT & TRACKING" }, { 329, 585, "VCO & DUET" }, { 601, 857, "VCF -24dB FILTER" },
                          { 873, 1022, "LFO & MOD" },      { 1038, 1287, "MIX & FX" } };
    const auto tf = makeFont (21.0f);
    for (auto& p : panels)
    {
        const float w = p.x1 - p.x0;
        Rectangle<float> body (p.x0, 126, w, 567);
        g.setColour (Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (body, 14);
        g.setColour (Colour (0xfff0e4e4));              g.drawRoundedRectangle (body, 14, 2.5f);

        Path tab; tab.addRoundedRectangle (p.x0, 126.0f, w, 34.0f, 14.0f, 14.0f, true, true, false, false);
        g.setGradientFill (ColourGradient (Colour (0xfff6efef), 0, 126, Colour (0xffd8caca), 0, 160, false));
        g.fillPath (tab);

        g.setColour (Colour (0xff262626)); g.setFont (tf);
        g.drawText (p.title, Rectangle<float> (p.x0, 126, w, 34), Justification::centred, false);

        const float tw = textWidth (tf, p.title), cx = p.x0 + w * 0.5f;
        g.setColour (Colour (0xffc22226));
        g.fillRect (p.x0 + 8, 142.0f, jmax (4.0f, cx - tw * 0.5f - 10 - (p.x0 + 8)), 2.5f);
        g.fillRect (cx + tw * 0.5f + 10, 142.0f, jmax (4.0f, p.x1 - 8 - (cx + tw * 0.5f + 10)), 2.5f);
    }
}

void OG300XAudioProcessorEditor::drawLabels (Graphics& g)
{
    struct L { const char* t; float x, y, size; };
    const L labels[] = {
        { "INPUT GAIN", 128, 188, 16 }, { "COMPRESSOR", 128, 322, 16 }, { "TRACKING SENS", 128, 449, 16 }, { "SOURCE", 128, 575, 16 },
        { "SIGNAL", 219, 248, 11.5f },  { "CLIP", 270, 248, 11.5f },
        { "MODE", 402, 188, 16 }, { "PITCH SHIFT", 403, 322, 16 }, { "RISE / FALL GLIDE", 403, 449, 16 }, { "DETUNE", 403, 575, 16 },
        { "-12", 373, 419, 11 }, { "+12 st", 441, 419, 11 }, { "WAVEFORM", 508, 590, 16 },
        { "CUTOFF", 673, 188, 16 }, { "RESONANCE", 673, 322, 16 }, { "ENV MOD", 673, 449, 16 }, { "ENV MODE", 786, 449, 16 },
        { "ATTACK", 673, 575, 16 }, { "KEY TRACK", 786, 575, 16 },
        { "LFO RATE", 947, 188, 16 }, { "LFO DEPTH", 947, 322, 16 }, { "WAVE", 947, 465, 16 }, { "TARGET", 947, 590, 16 },
        { "SYNTH LEVEL", 1111, 188, 16 }, { "HEX FUZZ", 1111, 322, 16 }, { "CHORUS", 1222, 322, 16 },
        { "CHORUS RATE", 1111, 449, 16 }, { "MASTER OUT", 1111, 575, 16 } };

    g.setColour (Colour (0xfff4f0f0));
    for (auto& l : labels)
    {
        g.setFont (makeFont (l.size, l.size > 12));
        g.drawText (l.t, Rectangle<float> (l.x - 90, l.y - 12, 180, 24), Justification::centred, false);
    }
    g.setFont (makeFont (16.0f));
    g.drawFittedText ("DIRECT DRY\nBLEND", Rectangle<int> (1222 - 55, 440, 110, 40), Justification::centred, 2);
}

void OG300XAudioProcessorEditor::drawSchematics (Graphics& g)
{
    g.setColour (Colours::white.withAlpha (0.82f));
    auto ln = [&] (float a, float b, float c, float d) { g.drawLine (a, b, c, d, 1.5f); };
    auto arrow = [&] (float x, float y, int dir)
    {
        Path p; const float s = 5.5f;
        if (dir == 0) p.addTriangle (x, y, x - s * 1.4f, y - s * 0.7f, x - s * 1.4f, y + s * 0.7f);
        if (dir == 1) p.addTriangle (x, y, x - s * 0.7f, y - s * 1.4f, x + s * 0.7f, y - s * 1.4f);
        if (dir == 2) p.addTriangle (x, y, x - s * 0.7f, y + s * 1.4f, x + s * 0.7f, y + s * 1.4f);
        if (dir == 3) p.addTriangle (x, y, x + s * 1.4f, y - s * 0.7f, x + s * 1.4f, y + s * 0.7f);
        g.fillPath (p);
    };
    auto box = [&] (float x0, float y0, float x1, float y1) { g.drawRoundedRectangle (x0, y0, x1 - x0, y1 - y0, 2.0f, 1.5f); };
    auto amp = [&] (float x, float y) { Path p; p.addTriangle (x, y - 12, x + 20, y, x, y + 12); g.strokePath (p, PathStrokeType (1.5f)); };

    // ----- Input & Tracking
    ln (160, 378, 197, 378); arrow (197, 378, 0);
    box (197, 361, 250, 394);
    g.setFont (makeFont (10.5f, false));
    g.drawText ("PITCH", Rectangle<float> (197, 362, 53, 15), Justification::centred, false);
    g.drawText ("Detection", Rectangle<float> (197, 376, 53, 15), Justification::centred, false);
    ln (250, 378, 263, 378); amp (263, 378); ln (283, 378, 294, 378); ln (294, 378, 294, 505);
    ln (219, 257, 219, 359); arrow (219, 361, 1);
    ln (270, 257, 270, 364); arrow (270, 366, 1);

    ln (160, 505, 201, 505); g.fillEllipse (179.5f, 502.5f, 5, 5);
    box (201, 488, 252, 522);
    { Path f; f.startNewSubPath (207, 510); f.lineTo (221, 510); f.quadraticTo (228, 510, 231, 498); f.quadraticTo (234, 496, 238, 506); f.lineTo (246, 514);
      g.strokePath (f, PathStrokeType (1.4f)); }
    ln (252, 505, 265, 505); amp (265, 505); ln (285, 505, 294, 505);
    ln (182, 505, 182, 546); box (178, 546, 186, 564);
    { Path pl; pl.startNewSubPath (192, 563); pl.lineTo (198, 563); pl.lineTo (198, 553); pl.lineTo (203, 553); pl.lineTo (203, 563); pl.lineTo (212, 563);
      g.strokePath (pl, PathStrokeType (1.3f)); }
    ln (142, 630, 227, 630); ln (227, 630, 227, 524); arrow (227, 522, 2);
    { Path sq; sq.startNewSubPath (277, 530); sq.lineTo (283, 530); sq.lineTo (283, 521); sq.lineTo (291, 521); sq.lineTo (291, 530); sq.lineTo (299, 530);
      g.strokePath (sq, PathStrokeType (1.3f)); }

    // ----- VCO & Duet
    auto oscBox = [&] (float y0)
    {
        box (487, y0, 550, y0 + 33);
        Path s; const float cy = y0 + 16.5f;
        for (int i = 0; i <= 20; ++i)
        {
            const float t = (float) i / 20.0f, x = 493 + t * 24, y = cy - 7.0f * std::sin (MathConstants<float>::twoPi * t);
            if (i == 0) s.startNewSubPath (x, y); else s.lineTo (x, y);
        }
        s.startNewSubPath (525, cy + 7); s.lineTo (531, cy - 7); s.lineTo (531, cy + 7); s.lineTo (537, cy - 7); s.lineTo (537, cy + 7); s.lineTo (543, cy - 7);
        g.strokePath (s, PathStrokeType (1.3f));
    };
    oscBox (360); oscBox (436);
    ln (450, 378, 487, 378); arrow (450, 378, 3);
    ln (550, 376, 563, 376); ln (563, 376, 563, 452); ln (563, 452, 550, 452); arrow (550, 452, 3);
    const float dash[] = { 3.0f, 3.0f };
    g.drawDashedLine (Line<float> (506, 397, 521, 432), dash, 2, 1.2f);
    g.drawDashedLine (Line<float> (521, 397, 506, 432), dash, 2, 1.2f);
    arrow (521, 434, 1); arrow (506, 434, 1); arrow (506, 395, 2); arrow (521, 395, 2);

    // ----- VCF
    g.setColour (Colours::white.withAlpha (0.75f));
    g.drawRoundedRectangle (745, 210, 92, 60, 2.0f, 1.3f);
    { Path c; c.startNewSubPath (752, 238); c.lineTo (788, 238); c.quadraticTo (802, 208, 812, 228); c.quadraticTo (822, 250, 832, 266);
      g.strokePath (c, PathStrokeType (1.5f)); }
    { Path c; c.startNewSubPath (788, 238); c.quadraticTo (800, 232, 810, 248); c.quadraticTo (818, 258, 830, 266);
      g.setColour (Colours::white.withAlpha (0.5f)); g.strokePath (c, PathStrokeType (1.1f)); }
    g.setColour (Colours::white.withAlpha (0.85f));
    g.setFont (makeFont (10.5f, false));
    g.drawText ("IR3109 CASCADE", Rectangle<float> (737, 273, 110, 16), Justification::centred, false);
}

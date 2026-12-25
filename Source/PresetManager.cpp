#include "PresetManager.h"

namespace
{
constexpr int kNumValues = 26;

// Orden de los valores de cada fila
const char* const kIds[kNumValues] = {
    "inputGain", "compressor", "trackingSens", "source", "fastTracking",
    "mode", "pitchShift", "glide", "detune", "waveform",
    "cutoff", "resonance", "envMod", "envMode", "attack", "keyTrack",
    "lfoRate", "lfoDepth", "lfoWave", "lfoTarget",
    "synthLevel", "hexFuzz", "chorus", "chorusRate", "dryBlend", "masterOut" };

struct FactoryPreset { const char* name; float v[kNumValues]; };

/*  source: 0 Guitar 1 Hex 2 Line | mode: 0 Single 1 Duet 2 Octave 3 FuzzBlend | waveform: 0 Saw 1 Trapezoid
    envMode: 0 Normal 1 Off 2 Invert | lfoWave: 0 Tri 1 Sine | lfoTarget: 0 VCO 1 VCF 2 Both | chorus: 0 Off 1 I 2 II  */
const FactoryPreset kFactory[PresetManager::numFactoryPresets] = {
//  name                   inG  comp  sens src fast | mode pit  glide det wav | cutoff res   envM eMd att  key  | lfoR  lfoD wav tgt | synth fuzz cho chR  dry  master
 { "Metheny Lead",        {  0, .45f, .60f, 0, 1,    0,  0,   40,  0, 1,    1400, .18f, .35f, 0,   60, .6f,   5.2f, .12f, 1, 0,   .85f, 0,    1, .6f, 0,  0 } },
 { "Fripp Drip",          {  0, .35f, .90f, 0, 1,    0,  0,    1,  0, 0,     500, .45f, .85f, 2,  120, .3f,   4.0f, 0,    0, 0,   .85f, .15f, 0, .8f, 0,  0 } },
 { "Summers Time",        {  0, .40f, .65f, 0, 1,    1, 12,   20,  8, 0,    5000, .15f, .20f, 0,   30, .7f,   4.5f, 0,    0, 0,   .75f, 0,    2, .9f, 0, -1 } },
 { "Turn the Page",       {  0, .50f, .65f, 0, 1,    1,  7,   30,  6, 0,    2200, .25f, .45f, 0,   80, .5f,   5.0f, 0,    0, 0,   .80f, .35f, 1, .7f, 0,  0 } },
 { "Elephant Talk",       {  0, .50f, .75f, 0, 1,    0,  0,  180,  0, 0,     900, .93f, .50f, 0,  150, .4f,   6.5f, .60f, 1, 2,   .70f, .10f, 0, .8f, 0, -3 } },
 { "Lifeson Horizon",     {  0, .40f, .60f, 0, 1,    1, 12,   50,  5, 0,    3500, .20f, .30f, 0,  200, .8f,   3.5f, .08f, 1, 0,   .70f, 0,    2, .8f, 1,  0 } },
 { "Holdsworth Legato",   {  0, .55f, .50f, 0, 0,    0,  0,   90,  0, 1,    2600, .10f, .20f, 0,  300, .6f,   5.0f, .05f, 1, 0,   .80f, 0,    1, .5f, 0,  0 } },
 { "Arrakis Sand Lead",   {  0, .90f, .60f, 0, 0,    0,  0,   60,  0, 1,     700, .35f, .70f, 0,  900, .5f,   0.3f, .10f, 0, 1,   .85f, 0,    2, .4f, 0,  0 } },
 { "80s Analog Brass",    {  0, .50f, .65f, 0, 1,    1,  0,   20, 14, 0,     900, .20f, .60f, 0,   90, .6f,   5.0f, 0,    0, 0,   .80f, .05f, 1, .6f, 0, -1 } },
 { "Cosmic VCO Solo",     {  0, .45f, .70f, 0, 1,    0,  0,   60,  0, 0,    3000, .70f, .30f, 0,   40, .5f,   5.5f, .80f, 1, 0,   .80f, 0,    0, .8f, 0,  0 } },
 { "Sub Bass Synth",      {  0, .60f, .60f, 0, 1,    2,  0,   10,  0, 1,     350, .30f, .25f, 0,    5, .2f,   4.5f, 0,    0, 0,   .90f, 0,    0, .8f, 0,  0 } },
 { "Inverted Auto-Wah",   {  0, .40f, .85f, 0, 1,    0,  0,    1,  0, 0,     450, .60f, .80f, 2,  250, .3f,   4.5f, 0,    0, 0,   .85f, 0,    0, .8f, 0,  0 } },
 { "Dead Space",          {  0, .60f, .60f, 0, 0,    1,  7,  400,  6, 1,     600, .30f, .30f, 0,  600, .4f,   0.4f, .15f, 0, 1,   .80f, .10f, 2, .5f, 0,  0 } },
 { "Blade Runner Pad",    {  0, .80f, .50f, 0, 0,    1,  0,  120, 15, 0,     900, .25f, .60f, 0, 1200, .5f,   0.5f, .10f, 0, 1,   .80f, 0,    2, .4f, 0,  0 } },
 { "Crimson Fuzz Synth",  {  0, .50f, .70f, 0, 1,    3,  0,   20,  0, 1,    2500, .30f, .30f, 0,   50, .5f,   5.0f, 0,    0, 0,   .80f, .75f, 0, .8f, 0, -2 } },
 { "Talking Guitar",      {  0, .45f, .70f, 0, 1,    0,  0,   40,  0, 0,     700, .80f, .30f, 0,   60, .4f,   3.5f, .70f, 1, 1,   .80f, .05f, 0, .8f, 0,  0 } },
 { "New Wave Pulse",      {  0, .30f, .80f, 0, 1,    0,  0,    1,  0, 1,    4000, .35f, .50f, 0,    5, .5f,   4.5f, 0,    0, 0,   .80f, 0,    0, .8f, 0,  0 } },
 { "Liquid Fusion",       {  0, .50f, .60f, 0, 1,    0,  0,   70,  0, 1,    2000, .20f, .35f, 0,  100, .6f,   5.0f, .05f, 1, 0,   .80f, 0,    1, .5f, 0,  0 } },
 { "Octa-Fuzz Monster",   {  0, .70f, .70f, 0, 1,    2,  0,    5,  0, 0,    1800, .30f, .30f, 0,   10, .4f,   4.5f, 0,    0, 0,   .80f, .85f, 0, .8f, 0, -2 } },
 { "Glass Flute",         {  0, .50f, .55f, 0, 0,    0,  0,   50,  0, 1,    3000, .35f, .15f, 0,   40, .6f,   5.0f, .06f, 1, 0,   .80f, 0,    0, .8f, 0,  0 } },
 { "Retro Sci-Fi Sweep",  {  0, .45f, .70f, 0, 1,    0,  0,   40,  0, 0,     300, .65f, 1.0f, 0, 1400, .3f,   9.0f, .50f, 1, 1,   .80f, 0,    1, .6f, 0,  0 } },
 { "Evil Twin Harmonies", {  0, .50f, .70f, 0, 1,    1,  3,   40, 18, 0,    1800, .30f, .40f, 0,   40, .5f,   4.0f, 0,    0, 0,   .75f, .30f, 0, .8f, 0,  0 } },
 { "Clean Synth Doubler", {  0, .35f, .60f, 0, 1,    0,  0,   30,  0, 0,    3500, .15f, .25f, 0,   30, .6f,   4.0f, 0,    0, 0,   .50f, 0,    1, .6f, 1,  0 } },
 { "Init Analog Patch",   {  0, .40f, .65f, 0, 1,    0,  0,   15,  0, 0,    1800, .25f, .50f, 0,   25, .5f,   4.5f, 0,    0, 0,   .85f, 0,    0, .8f, 0,  0 } },
};
} // namespace

//==============================================================================
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

void PresetManager::setParam (const char* id, float v)
{
    if (auto* p = apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

juce::String PresetManager::getFactoryName (int i) const
{
    return juce::isPositiveAndBelow (i, numFactoryPresets) ? juce::String (kFactory[i].name) : juce::String();
}

void PresetManager::loadFactoryPreset (int index)
{
    if (! juce::isPositiveAndBelow (index, numFactoryPresets)) return;
    for (int i = 0; i < kNumValues; ++i) setParam (kIds[i], kFactory[index].v[i]);
    setParam ("polyMode", 0.0f);
    apvts.state.setProperty ("presetIndex", index, nullptr);
    apvts.state.setProperty ("presetName", getFactoryName (index), nullptr);
}

void PresetManager::loadDefault()
{
    for (int i = 0; i < kNumValues; ++i)
        if (auto* p = apvts.getParameter (kIds[i]))
            p->setValueNotifyingHost (p->getDefaultValue());
    setParam ("polyMode", 0.0f);
    apvts.state.setProperty ("presetIndex", -1, nullptr);
    apvts.state.setProperty ("presetName", "Default", nullptr);
}

void PresetManager::nextPreset()
{
    const int cur = getCurrentIndex();
    loadFactoryPreset (cur < 0 ? 0 : (cur + 1) % numFactoryPresets);
}

void PresetManager::previousPreset()
{
    const int cur = getCurrentIndex();
    loadFactoryPreset (cur < 0 ? numFactoryPresets - 1 : (cur + numFactoryPresets - 1) % numFactoryPresets);
}

int PresetManager::getCurrentIndex() const { return (int) apvts.state.getProperty ("presetIndex", -1); }

juce::String PresetManager::getCurrentName() const
{
    const int idx = getCurrentIndex();
    if (idx >= 0) return juce::String::formatted ("%02d - ", idx + 1) + getFactoryName (idx);
    return apvts.state.getProperty ("presetName", "Default").toString();
}

juce::File PresetManager::getUserDirectory()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("ICONICO").getChildFile ("OG-300X").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

juce::Array<juce::File> PresetManager::getUserPresetFiles() const
{
    return getUserDirectory().findChildFiles (juce::File::findFiles, false, "*.og300x");
}

bool PresetManager::saveUserPreset (const juce::File& file)
{
    auto f = file.withFileExtension ("og300x");
    apvts.state.setProperty ("presetIndex", -1, nullptr);
    apvts.state.setProperty ("presetName", f.getFileNameWithoutExtension(), nullptr);
    if (auto xml = apvts.copyState().createXml())
        return xml->writeTo (f);
    return false;
}

bool PresetManager::loadUserPreset (const juce::File& file)
{
    if (auto xml = juce::parseXML (file))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            apvts.state.setProperty ("presetIndex", -1, nullptr);
            apvts.state.setProperty ("presetName", file.getFileNameWithoutExtension(), nullptr);
            return true;
        }
    return false;
}

#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout OG300XAudioProcessor::createParameterLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto F = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, const char* unit = "")
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                                                           AudioParameterFloatAttributes().withLabel (unit)));
    };
    auto C = [&] (const char* id, const char* name, StringArray items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };
    auto B = [&] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    // Input & Tracking
    F ("inputGain",    "Input Gain",    { -24.0f, 24.0f, 0.1f }, 0.0f, " dB");
    F ("compressor",   "Compressor",    { 0.0f, 1.0f }, 0.4f);
    F ("trackingSens", "Tracking Sens", { 0.0f, 1.0f }, 0.65f);
    C ("source",       "Source",        { "Guitar", "Hex", "Line" }, 0);
    B ("fastTracking", "Tracking Fast", true);
    B ("polyMode",     "Poly Mode",     false);

    // VCO & Duet
    C ("mode",       "Mode",            { "Single", "Duet", "Octave", "Fuzz Blend" }, 0);
    F ("pitchShift", "Pitch Shift",     { -12.0f, 12.0f, 1.0f }, 0.0f, " st");
    F ("glide",      "Rise/Fall Glide", { 1.0f, 500.0f, 0.1f, 0.4f }, 15.0f, " ms");
    F ("detune",     "Detune",          { -50.0f, 50.0f, 0.1f }, 0.0f, " ct");
    C ("waveform",   "Waveform",        { "Saw", "Trapezoid" }, 0);

    // VCF
    F ("cutoff",    "Cutoff",    { 20.0f, 12000.0f, 1.0f, 0.35f }, 1800.0f, " Hz");
    F ("resonance", "Resonance", { 0.0f, 1.0f }, 0.25f);
    F ("envMod",    "Env Mod",   { 0.0f, 1.0f }, 0.5f);
    C ("envMode",   "Env Mode",  { "Normal", "Off", "Invert" }, 0);
    F ("attack",    "Attack",    { 1.0f, 1500.0f, 1.0f, 0.4f }, 25.0f, " ms");
    F ("keyTrack",  "Key Track", { 0.0f, 1.0f }, 0.5f);

    // LFO
    F ("lfoRate",   "LFO Rate",   { 0.1f, 20.0f, 0.01f, 0.5f }, 4.5f, " Hz");
    F ("lfoDepth",  "LFO Depth",  { 0.0f, 1.0f }, 0.0f);
    C ("lfoWave",   "LFO Wave",   { "Triangle", "Sine" }, 0);
    C ("lfoTarget", "LFO Target", { "VCO", "VCF", "Both" }, 0);

    // Mix & FX
    F ("synthLevel", "Synth Level", { 0.0f, 1.0f }, 0.85f);
    F ("hexFuzz",    "Hex Fuzz",    { 0.0f, 1.0f }, 0.0f);
    C ("chorus",     "Chorus",      { "Off", "I", "II" }, 0);
    F ("chorusRate", "Chorus Rate", { 0.1f, 5.0f, 0.01f, 0.6f }, 0.8f, " Hz");
    B ("dryBlend",   "Direct Dry Blend", false);
    F ("masterOut",  "Master Out",  { -24.0f, 12.0f, 0.1f }, 0.0f, " dB");

    // Global
    B ("oversampling",  "Oversampling 4x", true);
    B ("outputLimiter", "Output Limiter",  true);
    B ("bypass",        "Bypass",          false);

    return layout;
}

//==============================================================================
OG300XAudioProcessor::OG300XAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", createParameterLayout()),
      presetManager (apvts)
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    ptr = { g ("inputGain"), g ("compressor"), g ("trackingSens"), g ("source"), g ("fastTracking"), g ("polyMode"),
            g ("mode"), g ("pitchShift"), g ("glide"), g ("detune"), g ("waveform"),
            g ("cutoff"), g ("resonance"), g ("envMod"), g ("envMode"), g ("attack"), g ("keyTrack"),
            g ("lfoRate"), g ("lfoDepth"), g ("lfoWave"), g ("lfoTarget"),
            g ("synthLevel"), g ("hexFuzz"), g ("chorus"), g ("chorusRate"), g ("dryBlend"), g ("masterOut"),
            g ("oversampling"), g ("outputLimiter"), g ("bypass") };

    presetManager.loadDefault();   // al abrir: patch por defecto; los presets empiezan con ">"
}

bool OG300XAudioProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    const auto in = l.getMainInputChannelSet();
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void OG300XAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    hostRate = sampleRate;
    maxBlock = juce::jmax (1, samplesPerBlock);
    oversampler.initProcessing ((size_t) maxBlock);
    oversampler.reset();
    engine.prepare (sampleRate * 4.0);
    lastOS = ptr.oversampling->load() > 0.5f;
    osActive = lastOS;
    setLatencySamples (lastOS ? juce::roundToInt (oversampler.getLatencyInSamples()) : 0);
    inHold = outHold = 0.0f;
}

void OG300XAudioProcessor::releaseResources() { oversampler.reset(); }

void OG300XAudioProcessor::handleAsyncUpdate()
{
    setLatencySamples (osActive.load() ? juce::roundToInt (oversampler.getLatencyInSamples()) : 0);
}

void OG300XAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n = buffer.getNumSamples();
    if (buffer.getNumChannels() < 2 || n == 0) return;

    float* L = buffer.getWritePointer (0);
    float* R = buffer.getWritePointer (1);

    // Entrada -> mono en L
    if (getTotalNumInputChannels() == 0)       juce::FloatVectorOperations::clear (L, n);
    else if (getTotalNumInputChannels() >= 2)
    {
        // Estéreo -> mono sin cancelaciones de fase: si un canal está vacío o en contrafase se usa el más fuerte
        double ll = 0.0, rr = 0.0, lr = 0.0;
        for (int i = 0; i < n; ++i) { ll += (double) L[i] * L[i]; rr += (double) R[i] * R[i]; lr += (double) L[i] * R[i]; }
        const bool similar = lr > 0.5 * std::sqrt (ll * rr) && rr > 0.01 * ll && ll > 0.01 * rr;
        if (similar)
        {
            juce::FloatVectorOperations::add (L, R, n);
            juce::FloatVectorOperations::multiply (L, 0.5f, n);
        }
        else if (rr > ll)
            juce::FloatVectorOperations::copy (L, R, n);
    }
    juce::FloatVectorOperations::copy (R, L, n);

    og::Params p;
    p.inputGainDb = ptr.inputGain->load();   p.compressor = ptr.compressor->load();
    p.trackingSens = ptr.trackingSens->load(); p.source = (int) ptr.source->load();
    p.fastTracking = ptr.fastTracking->load() > 0.5f; p.polyMode = ptr.polyMode->load() > 0.5f;
    p.vcoMode = (int) ptr.mode->load();      p.pitchShiftSt = std::round (ptr.pitchShift->load());
    p.glideMs = ptr.glide->load();           p.detuneCents = ptr.detune->load();
    p.waveform = (int) ptr.waveform->load();
    p.cutoffHz = ptr.cutoff->load();         p.resonance = ptr.resonance->load();
    p.envMod = ptr.envMod->load();           p.envMode = (int) ptr.envMode->load();
    p.attackMs = ptr.attack->load();         p.keyTrack = ptr.keyTrack->load();
    p.lfoRateHz = ptr.lfoRate->load();       p.lfoDepth = ptr.lfoDepth->load();
    p.lfoWave = (int) ptr.lfoWave->load();   p.lfoTarget = (int) ptr.lfoTarget->load();
    p.synthLevel = ptr.synthLevel->load();   p.hexFuzz = ptr.hexFuzz->load();
    p.chorusMode = (int) ptr.chorus->load(); p.chorusRateHz = ptr.chorusRate->load();
    p.directDryBlend = ptr.dryBlend->load() > 0.5f;
    p.masterDb = ptr.masterOut->load();
    p.outputLimiter = ptr.outputLimiter->load() > 0.5f;
    p.bypass = ptr.bypass->load() > 0.5f;

    const bool useOS = ptr.oversampling->load() > 0.5f;
    if (useOS != lastOS)
    {
        lastOS = useOS;
        oversampler.reset();
        osActive = useOS;
        triggerAsyncUpdate();               // actualiza la latencia fuera del hilo de audio
    }

    og::Meters m;
    float inPk = 0.0f, outPk = 0.0f; bool clip = false, sig = false;

    if (useOS)
    {
        juce::dsp::AudioBlock<float> block (buffer);
        for (int off = 0; off < n; off += maxBlock)
        {
            const int len = juce::jmin (maxBlock, n - off);
            auto sub = block.getSubBlock ((size_t) off, (size_t) len);
            auto up  = oversampler.processSamplesUp (sub);
            engine.process (up.getChannelPointer (0), up.getChannelPointer (1), (int) up.getNumSamples(),
                            hostRate * 4.0, p, m);
            oversampler.processSamplesDown (sub);
            inPk = juce::jmax (inPk, m.inPeak); outPk = juce::jmax (outPk, m.outPeak);
            clip |= m.clip; sig = m.signal;
        }
    }
    else
    {
        engine.process (L, R, n, hostRate, p, m);
        inPk = m.inPeak; outPk = m.outPeak; clip = m.clip; sig = m.signal;
    }

    const float decay = std::exp (-(float) n / (0.35f * (float) hostRate));
    inHold  = juce::jmax (inPk,  inHold  * decay);
    outHold = juce::jmax (outPk, outHold * decay);
    inputMeter.store (inHold);   outputMeter.store (outHold);
    detectedHz.store (m.f0);
    if (clip) clipFlag.store (true);
    signalFlag.store (sig);
}

//==============================================================================
juce::AudioProcessorEditor* OG300XAudioProcessor::createEditor() { return new OG300XAudioProcessorEditor (*this); }

void OG300XAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void OG300XAudioProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new OG300XAudioProcessor(); }

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "SynthEngine.h"
#include "PresetManager.h"

class OG300XAudioProcessor : public juce::AudioProcessor,
                             private juce::AsyncUpdater
{
public:
    OG300XAudioProcessor();
    ~OG300XAudioProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "OG-300X"; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager;

    // Lecturas para la GUI (escritas desde el hilo de audio)
    std::atomic<float> inputMeter { 0.0f }, outputMeter { 0.0f }, detectedHz { 0.0f };
    std::atomic<bool>  clipFlag { false }, signalFlag { false };

private:
    void handleAsyncUpdate() override;

    juce::dsp::Oversampling<float> oversampler { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    og::SynthEngine engine;

    std::atomic<bool> osActive { true };
    bool lastOS = true;
    int  maxBlock = 512;
    double hostRate = 44100.0;
    float inHold = 0.0f, outHold = 0.0f;

    struct Ptrs
    {
        std::atomic<float> *inputGain, *compressor, *trackingSens, *source, *fastTracking, *polyMode,
            *mode, *pitchShift, *glide, *detune, *waveform,
            *cutoff, *resonance, *envMod, *envMode, *attack, *keyTrack,
            *lfoRate, *lfoDepth, *lfoWave, *lfoTarget,
            *synthLevel, *hexFuzz, *chorus, *chorusRate, *dryBlend, *masterOut,
            *oversampling, *outputLimiter, *bypass;
    } ptr {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OG300XAudioProcessor)
};

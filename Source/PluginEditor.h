#pragma once
#include "PluginProcessor.h"
#include "CustomLookAndFeel.h"

class OG300XAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit OG300XAudioProcessorEditor (OG300XAudioProcessor&);
    ~OG300XAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override {}

private:
    void timerCallback() override;
    void showPresetMenu();
    void saveUserPreset();
    void loadUserPreset();

    // Dibujo del fondo (coordenadas del diseño de referencia 1344 x 767, escaladas a 700 x 400)
    void drawChassis (juce::Graphics&);
    void drawTopBar (juce::Graphics&);
    void drawPanels (juce::Graphics&);
    void drawLabels (juce::Graphics&);
    void drawSchematics (juce::Graphics&);

    OG300XAudioProcessor& proc;
    og::OGLookAndFeel laf;

    // --- controles (los controles se declaran ANTES que sus attachments)
    std::vector<std::unique_ptr<og::Knob>>        knobs;
    std::vector<std::unique_ptr<og::ChoiceSwitch>> switches;
    std::vector<std::unique_ptr<og::MiniToggle>>   toggles;
    std::vector<std::unique_ptr<og::Led>>          leds;
    og::Led* ledSignal = nullptr; og::Led* ledClip = nullptr; og::Led* ledWave = nullptr;
    og::Led* ledLfoWave = nullptr; og::Led* ledTarget = nullptr; og::Led* ledChorus = nullptr;

    og::PresetDisplay display;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" }, loadBtn { "LOAD" },
                     bypassBtn { "BYPASS" }, trackBtn { "TRACKING\nFAST" };
    og::LevelMeter inMeter, outMeter;

    std::vector<std::unique_ptr<juce::SliderParameterAttachment>> knobAtt;
    std::unique_ptr<juce::ButtonParameterAttachment> bypassAtt, trackAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    int clipHold = 0;
    float blinkTime = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OG300XAudioProcessorEditor)
};

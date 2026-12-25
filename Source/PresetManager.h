#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

/** 24 presets de fábrica (tabla embebida en el binario) + presets de usuario en XML (*.og300x). */
class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    static constexpr int numFactoryPresets = 24;

    juce::String getFactoryName (int index) const;
    void         loadFactoryPreset (int index);
    /** Estado inicial al abrir el plugin: todos los controles de sonido en sus valores por defecto. */
    void         loadDefault();
    void         nextPreset();
    void         previousPreset();

    /** Índice del preset de fábrica activo, o -1 si es el estado "Default" o un preset de usuario. */
    int          getCurrentIndex() const;
    juce::String getCurrentName() const;

    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);
    static juce::File getUserDirectory();
    juce::Array<juce::File> getUserPresetFiles() const;

private:
    void setParam (const char* id, float actualValue);
    juce::AudioProcessorValueTreeState& apvts;
};

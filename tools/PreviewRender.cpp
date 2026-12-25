// Renderiza el editor real del plugin a PNG (sin DAW). Uso: OG300XPreview salida.png [escala]
#include "PluginProcessor.h"

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    OG300XAudioProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());

    const float scale = argc > 2 ? (float) std::atof (argv[2]) : 2.0f;
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);

    juce::File out (argc > 1 ? argv[1] : "preview.png");
    out.deleteFile();
    juce::FileOutputStream fos (out);
    juce::PNGImageFormat png;
    if (! fos.openedOk() || ! png.writeImageToStream (img, fos)) { std::fprintf (stderr, "No se pudo escribir %s\n", out.getFullPathName().toRawUTF8()); return 1; }
    std::printf ("OK %dx%d -> %s\n", img.getWidth(), img.getHeight(), out.getFullPathName().toRawUTF8());
    ed.reset();
    return 0;
}

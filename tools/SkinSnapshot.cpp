// Renders the plugin editor to PNG files for visual checks:  SkinSnapshot <outdir>
#include "../Source/PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());

    TangerineDSProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());

    auto shot = [&] (const char* name, float lvl, float tone, float dist, bool on)
    {
        auto set = [&] (const char* id, float v) { proc.apvts.getParameter (id)->setValueNotifyingHost (proc.apvts.getParameter (id)->convertTo0to1 (v)); };
        set ("level", lvl); set ("tone", tone); set ("dist", dist); set ("on", on ? 1.0f : 0.0f);
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        juce::FileOutputStream os (outDir.getChildFile (name));
        os.setPosition (0); os.truncate();
        juce::PNGImageFormat().writeImageToStream (img, os);
    };
    shot ("skin_default.png", 5, 5, 5, true);
    shot ("skin_varied.png", 0, 10, 7.5f, false);
    return 0;
}

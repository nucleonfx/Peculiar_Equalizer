// Headless picture of the window: render_editor out.png scale [info=1] [touch=param] [param=position ...]
#include "../../Source/PluginEditor.h"

int main (int argc, char** argv)
{
    const juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3)
        return 2;
    PlugProcessor proc;
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    auto& pedal = dynamic_cast<PlugEditor*> (editor.get())->getPedal();
    for (int i = 3; i < argc; ++i)
    {
        const juce::String a (argv[i]), key = a.upToFirstOccurrenceOf ("=", false, false),
                                        v = a.fromFirstOccurrenceOf ("=", false, false);
        auto find = [] (const juce::String& name)
        {
            for (const auto& d : plug::kParams)
                if (name == d.id)
                    return (int)d.index;
            return -1;
        };
        if (key == "info")
            pedal.showInfo (true);
        else if (key == "touch")
            pedal.touch (find (v));
        else if (const int id = find (key); id >= 0)
            proc.param (id)->setValueNotifyingHost (proc.param (id)->convertTo0to1 (v.getFloatValue()));
        else
            return 2;
    }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    const auto image =
        editor->createComponentSnapshot (editor->getLocalBounds(), true, juce::String (argv[2]).getFloatValue());
    const auto out = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1]));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat().writeImageToStream (image, stream);
    return 0;
}

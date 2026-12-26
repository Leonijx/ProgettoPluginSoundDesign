#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "Interfaccia/Stile.h"
#include "Interfaccia/PannelloEffetto.h"

// La finestra del plugin: in alto la catena dei sei effetti, sotto il pannello di quello scelto.
class PluginDistorsioneAudioProcessorEditor : public juce::AudioProcessorEditor,
                                              private juce::Timer
{
public:
    explicit PluginDistorsioneAudioProcessorEditor (PluginDistorsioneAudioProcessor&);
    ~PluginDistorsioneAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void apriPannello (int indice);

private:
    // Una casella della catena, con la spia che indica se l'effetto e' acceso
    class Casella : public juce::Button
    {
    public:
        explicit Casella (const juce::String& nome) : juce::Button (nome) {}
        void paintButton (juce::Graphics&, bool mouseSopra, bool premuto) override;
        bool acceso = true;
    };

    void aggiungi (const juce::String& nome, std::unique_ptr<PannelloEffetto> pannello);
    void timerCallback() override;

    PluginDistorsioneAudioProcessor& processore;
    Stile stile;
    juce::TooltipWindow suggerimenti { this, 900 };

    std::vector<std::unique_ptr<Casella>> caselle;
    std::vector<std::unique_ptr<PannelloEffetto>> pannelli;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginDistorsioneAudioProcessorEditor)
};

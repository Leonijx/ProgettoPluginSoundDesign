#pragma once
#include <JuceHeader.h>

#include "Effetti/GuadagnoIngresso.h"
#include "Effetti/Equalizzatore.h"
#include "Effetti/Compressore.h"
#include "Effetti/Saturazione.h"
#include "Effetti/Ritardo.h"
#include "Effetti/Riverbero.h"

// Il cuore del plugin: riceve l'audio e lo fa passare nei sei effetti, in ordine.
class PluginDistorsioneAudioProcessor : public juce::AudioProcessor
{
public:
    PluginDistorsioneAudioProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                        { return true; }

    const juce::String getName() const override            { return JucePlugin_Name; }
    bool acceptsMidi() const override                      { return false; }
    bool producesMidi() const override                     { return false; }
    bool isMidiEffect() const override                     { return false; }

    // Chi fa Delay e Riverbero: aumentare, sono i secondi di coda dopo la fine del suono
    double getTailLengthSeconds() const override           { return 0.0; }

    int getNumPrograms() override                          { return 1; }
    int getCurrentProgram() override                       { return 0; }
    void setCurrentProgram (int) override                  {}
    const juce::String getProgramName (int) override       { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Contiene tutte le manopole. Deve stare PRIMA degli effetti, che la usano alla creazione.
    juce::AudioProcessorValueTreeState parametri;

    // Ricordato qui, cosi' riaprendo la finestra si ritrova lo stesso pannello
    int pannelloAperto = 2;   // posizione nella catena: 0 = Input Gain ... 5 = Riverbero

private:
    friend class PluginDistorsioneAudioProcessorEditor;

    static juce::AudioProcessorValueTreeState::ParameterLayout creaParametri();

    GuadagnoIngresso guadagnoIngresso { parametri };
    Equalizzatore    equalizzatore    { parametri };
    Compressore      compressore      { parametri };
    Saturazione      saturazione      { parametri };
    Ritardo          ritardo          { parametri };
    Riverbero        riverbero        { parametri };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginDistorsioneAudioProcessor)
};

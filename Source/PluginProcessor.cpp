#include "PluginProcessor.h"

PluginDistorsioneAudioProcessor::PluginDistorsioneAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parametri (*this, nullptr, "PARAMETRI", creaParametri())
{
}

// Raccoglie le manopole di tutti gli effetti
juce::AudioProcessorValueTreeState::ParameterLayout PluginDistorsioneAudioProcessor::creaParametri()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    GuadagnoIngresso::aggiungiParametri (layout);
    Equalizzatore::aggiungiParametri (layout);
    Compressore::aggiungiParametri (layout);
    Saturazione::aggiungiParametri (layout);
    Ritardo::aggiungiParametri (layout);
    Riverbero::aggiungiParametri (layout);

    return layout;
}

// Chiamata prima che parta l'audio
void PluginDistorsioneAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const juce::dsp::ProcessSpec spec { sampleRate,
                                        (juce::uint32) samplesPerBlock,
                                        (juce::uint32) getTotalNumOutputChannels() };

    guadagnoIngresso.prepara (spec);
    equalizzatore.prepara (spec);
    compressore.prepara (spec);
    saturazione.prepara (spec);
    ritardo.prepara (spec);
    riverbero.prepara (spec);

    setLatencySamples (saturazione.getLatenza());
}

// Accetta mono o stereo, con ingresso e uscita uguali
bool PluginDistorsioneAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto uscita = layouts.getMainOutputChannelSet();

    return (uscita == juce::AudioChannelSet::mono() || uscita == juce::AudioChannelSet::stereo())
        && uscita == layouts.getMainInputChannelSet();
}

// Chiamata di continuo, un blocco di campioni alla volta: qui passa l'audio
void PluginDistorsioneAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    guadagnoIngresso.processa (buffer);
    equalizzatore.processa (buffer);
    compressore.processa (buffer);
    saturazione.processa (buffer);
    ritardo.processa (buffer);
    riverbero.processa (buffer);
}

// Interfaccia provvisoria: JUCE crea da solo un controllo per ogni parametro
juce::AudioProcessorEditor* PluginDistorsioneAudioProcessor::createEditor()
{
    return new juce::GenericAudioProcessorEditor (*this);
}

// Salva e ricarica la posizione delle manopole insieme al progetto della DAW
void PluginDistorsioneAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parametri.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void PluginDistorsioneAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parametri.state.getType()))
            parametri.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluginDistorsioneAudioProcessor();
}

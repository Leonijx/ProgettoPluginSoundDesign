#pragma once
#include <JuceHeader.h>

/*  INPUT GAIN - DA COMPLETARE
    Per ora lascia passare il segnale senza modificarlo.
    Usa Compressore.h come esempio: la struttura e' la stessa.
*/
class GuadagnoIngresso
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    explicit GuadagnoIngresso (APVTS&) {}

    // Qui si dichiarano le manopole dell'effetto.
    static void aggiungiParametri (APVTS::ParameterLayout&) {}

    // Chiamata prima che parta l'audio: qui si alloca la memoria e si azzera lo stato.
    void prepara (const juce::dsp::ProcessSpec&) {}

    // Chiamata di continuo durante l'audio: qui si modificano i campioni.
    void processa (juce::AudioBuffer<float>&) {}
};

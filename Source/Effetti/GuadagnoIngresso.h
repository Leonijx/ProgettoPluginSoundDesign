#pragma once
#include <JuceHeader.h>
#include "../Interfaccia/DatiGrafici.h"

/*  INPUT GAIN
    Moltiplica il segnale per un guadagno scelto in decibel. E' il primo stadio della catena:
    decide con quale livello il segnale entra negli stadi non lineari (compressore e saturazione).

        ingresso ---> [ x guadagno ] ---> uscita
                            ^
                      dB --> lineare

    Perche' serve: un sistema non lineare risponde in modo diverso a seconda dell'ampiezza.
    Con segnali piccoli lavora in una zona quasi lineare, con segnali grandi entra nella zona
    che deforma (si sceglie il "punto di lavoro"). Regolare il livello PRIMA di compressore e
    saturazione e' quindi il modo piu' semplice per controllare quanto distorcono.

    Conversione dB -> guadagno lineare:    g = 10^(G/20)      (G = +6 dB -> g = 2)

    Il guadagno e' lo stesso per tutti i canali, cosi' l'immagine stereo non si sposta.
    Se si muove la manopola di colpo il guadagno farebbe un gradino: nell'audio e' un click.
    Per questo il valore insegue l'obiettivo con una rampa di 20 ms, uniforme in dB.
*/
class GuadagnoIngresso
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    explicit GuadagnoIngresso (APVTS& stato)
        : attivo   (stato.getRawParameterValue ("gain_attivo")),
          guadagno (stato.getRawParameterValue ("gain_guadagno"))
    {
    }

    static void aggiungiParametri (APVTS::ParameterLayout& layout)
    {
        using Intervallo = juce::NormalisableRange<float>;
        using Float      = juce::AudioParameterFloat;
        using ID         = juce::ParameterID;

        layout.add (std::make_unique<juce::AudioParameterBool> (ID { "gain_attivo", 1 }, "Gain Attivo", true));
        layout.add (std::make_unique<Float> (ID { "gain_guadagno", 1 }, "Gain Guadagno (dB)", Intervallo (-24.0f, 24.0f, 0.1f), 0.0f));
    }

    void prepara (const juce::dsp::ProcessSpec& spec)
    {
        guadagnoLineare.reset (spec.sampleRate, 0.02);
        guadagnoLineare.setCurrentAndTargetValue (obiettivo());
    }

    void processa (juce::AudioBuffer<float>& buffer)
    {
        const int numCampioni = buffer.getNumSamples();
        const int numCanali   = buffer.getNumChannels();

        // Livello prima dell'effetto: il picco piu' alto fra i canali
        const float piccoIngresso = picco (buffer);

        guadagnoLineare.setTargetValue (obiettivo());

        if (guadagnoLineare.isSmoothing())
        {
            // La manopola si sta muovendo: il guadagno cambia campione per campione
            auto* dati = buffer.getArrayOfWritePointers();

            for (int n = 0; n < numCampioni; ++n)
            {
                const float g = guadagnoLineare.getNextValue();

                for (int c = 0; c < numCanali; ++c)
                    dati[c][n] *= g;
            }
        }
        else if (guadagnoLineare.getTargetValue() != 1.0f)
        {
            buffer.applyGain (guadagnoLineare.getTargetValue());
        }

        // Dati per l'interfaccia grafica
        livelloIngresso.registra (juce::Decibels::gainToDecibels (piccoIngresso, -120.0f));
        livelloUscita.registra   (juce::Decibels::gainToDecibels (picco (buffer), -120.0f));
    }

    // Letti dall'interfaccia grafica (dBFS)
    Misuratore livelloIngresso { -120.0f };
    Misuratore livelloUscita   { -120.0f };

private:
    // Da spento il guadagno torna a 1 (0 dB), con la stessa rampa: niente click
    float obiettivo() const
    {
        return attivo->load() > 0.5f ? juce::Decibels::decibelsToGain (guadagno->load()) : 1.0f;
    }

    static float picco (const juce::AudioBuffer<float>& buffer)
    {
        float massimo = 0.0f;

        for (int c = 0; c < buffer.getNumChannels(); ++c)
            massimo = juce::jmax (massimo, buffer.getMagnitude (c, 0, buffer.getNumSamples()));

        return massimo;
    }

    std::atomic<float>* attivo;
    std::atomic<float>* guadagno;

    // Rampa moltiplicativa: il guadagno cresce di un fattore costante a ogni campione,
    // cioe' i dB variano in modo lineare, che e' il modo in cui l'orecchio sente il volume
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> guadagnoLineare { 1.0f };
};

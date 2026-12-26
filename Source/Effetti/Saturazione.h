#pragma once
#include <JuceHeader.h>
#include "../Interfaccia/DatiGrafici.h"

/*  SATURAZIONE
    Arrotonda i picchi con una curva a tangente iperbolica (tanh), come un circuito
    analogico spinto oltre la sua zona lineare. Cosi' nascono nuove armoniche.

        drive      : quanto il segnale viene spinto dentro la curva
        asimmetria : 0% = solo armoniche dispari, di piu' = anche armoniche pari
        mix        : 0% = segnale pulito, 100% = solo segnale saturato

    Le nuove armoniche possono superare meta' della frequenza di campionamento e tornare
    indietro come suoni stonati (aliasing). Per limitarlo si lavora a 4x la frequenza
    normale (oversampling), poi si filtra e si torna a quella di partenza.
*/
class Saturazione
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    explicit Saturazione (APVTS& stato)
        : attivo     (stato.getRawParameterValue ("sat_attivo")),
          drive      (stato.getRawParameterValue ("sat_drive")),
          asimmetria (stato.getRawParameterValue ("sat_asimmetria")),
          mix        (stato.getRawParameterValue ("sat_mix")),
          uscita     (stato.getRawParameterValue ("sat_uscita"))
    {
    }

    static void aggiungiParametri (APVTS::ParameterLayout& layout)
    {
        using Intervallo = juce::NormalisableRange<float>;
        using Float      = juce::AudioParameterFloat;
        using ID         = juce::ParameterID;

        layout.add (std::make_unique<juce::AudioParameterBool> (ID { "sat_attivo", 1 }, "Sat Attivo", true));
        layout.add (std::make_unique<Float> (ID { "sat_drive", 1 },      "Sat Drive (dB)",     Intervallo (0.0f, 36.0f, 0.1f), 12.0f));
        layout.add (std::make_unique<Float> (ID { "sat_asimmetria", 1 }, "Sat Asimmetria (%)", Intervallo (0.0f, 100.0f, 1.0f), 20.0f));
        layout.add (std::make_unique<Float> (ID { "sat_mix", 1 },        "Sat Mix (%)",        Intervallo (0.0f, 100.0f, 1.0f), 100.0f));
        layout.add (std::make_unique<Float> (ID { "sat_uscita", 1 },     "Sat Uscita (dB)",    Intervallo (-24.0f, 12.0f, 0.1f), 0.0f));
    }

    void prepara (const juce::dsp::ProcessSpec& spec)
    {
        // 2 stadi = 2^2 = 4x
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            spec.numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampling->initProcessing (spec.maximumBlockSize);

        const double frequenzaAlta = spec.sampleRate * (double) oversampling->getOversamplingFactor();
        coeffDC = std::exp (-juce::MathConstants<float>::twoPi * 10.0f / (float) frequenzaAlta);

        ingressoDC.assign (spec.numChannels, 0.0f);
        uscitaDC.assign (spec.numChannels, 0.0f);

        for (auto* s : { &driveLiscio, &biasLiscio, &mixLiscio, &uscitaLiscia })
            s->reset (frequenzaAlta, 0.02);

        aggiornaObiettivi();

        for (auto* s : { &driveLiscio, &biasLiscio, &mixLiscio, &uscitaLiscia })
            s->setCurrentAndTargetValue (s->getTargetValue());
    }

    void processa (juce::AudioBuffer<float>& buffer)
    {
        aggiornaObiettivi();

        juce::dsp::AudioBlock<float> blocco (buffer);
        auto alto = oversampling->processSamplesUp (blocco);

        for (size_t n = 0; n < alto.getNumSamples(); ++n)
        {
            const float d   = driveLiscio.getNextValue();
            const float b   = biasLiscio.getNextValue();
            const float m   = mixLiscio.getNextValue();
            const float out = uscitaLiscia.getNextValue();

            for (size_t c = 0; c < alto.getNumChannels(); ++c)
            {
                const float pulito = alto.getSample ((int) c, (int) n);
                const float curvo  = curva (pulito, d, b);

                // L'asimmetria crea una componente continua: questo passa-alto a 10 Hz la elimina,
                // come il condensatore di accoppiamento in un circuito
                const float saturato = curvo - ingressoDC[c] + coeffDC * uscitaDC[c];
                ingressoDC[c] = curvo;
                uscitaDC[c]   = saturato;

                const float finale = (pulito + m * (saturato - pulito)) * out;
                alto.setSample ((int) c, (int) n, finale);

                // Dati per l'interfaccia grafica: canale sinistro, un campione ogni 4
                if (c == 0 && n % 4 == 0)
                    oscilloscopio.registra (pulito, finale);
            }
        }

        oversampling->processSamplesDown (blocco);
    }

    // Ritardo introdotto dai filtri dell'oversampling: la DAW lo usa per riallineare le tracce
    int getLatenza() const
    {
        return oversampling != nullptr ? juce::roundToInt (oversampling->getLatencyInSamples()) : 0;
    }

    // Curva di saturazione, usata sia per l'audio sia per il grafico.
    // La compensazione fa si' che alzando il drive cambi il timbro piu' del volume.
    static float curva (float x, float guadagno, float bias)
    {
        const float tanhB = std::tanh (bias);
        return (std::tanh (guadagno * x + bias) - tanhB) / (std::sqrt (guadagno) * (1.0f - tanhB * tanhB));
    }

    Oscilloscopio oscilloscopio;   // letto dall'interfaccia grafica

private:
    void aggiornaObiettivi()
    {
        // Da spento il segnale attraversa comunque l'oversampling: la latenza resta costante
        // e il passaggio acceso/spento non produce click
        const bool acceso = attivo->load() > 0.5f;

        driveLiscio.setTargetValue (juce::Decibels::decibelsToGain (drive->load()));
        biasLiscio.setTargetValue (asimmetria->load() * 0.01f);
        mixLiscio.setTargetValue (acceso ? mix->load() * 0.01f : 0.0f);
        uscitaLiscia.setTargetValue (acceso ? juce::Decibels::decibelsToGain (uscita->load()) : 1.0f);
    }

    std::atomic<float>* attivo;
    std::atomic<float>* drive;
    std::atomic<float>* asimmetria;
    std::atomic<float>* mix;
    std::atomic<float>* uscita;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::SmoothedValue<float> driveLiscio, biasLiscio, mixLiscio, uscitaLiscia;
    std::vector<float> ingressoDC, uscitaDC;
    float coeffDC = 0.999f;
};

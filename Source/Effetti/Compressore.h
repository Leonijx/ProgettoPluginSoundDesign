#pragma once
#include <JuceHeader.h>
#include "../Interfaccia/DatiGrafici.h"

/*  COMPRESSIONE
    Riduce la dinamica: quando il segnale supera la soglia, il volume viene abbassato.

    Schema (feed-forward):

        ingresso ----------------------------> [ x guadagno ] ---> uscita
            |                                        ^
            +--> livello in dB --> curva --> attacco/rilascio

    I due canali usano lo stesso guadagno, cosi' l'immagine stereo non si sposta.
*/
class Compressore
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    explicit Compressore (APVTS& stato)
        : attivo    (stato.getRawParameterValue ("comp_attivo")),
          soglia    (stato.getRawParameterValue ("comp_soglia")),
          rapporto  (stato.getRawParameterValue ("comp_rapporto")),
          attacco   (stato.getRawParameterValue ("comp_attacco")),
          rilascio  (stato.getRawParameterValue ("comp_rilascio")),
          makeup    (stato.getRawParameterValue ("comp_makeup"))
    {
    }

    static void aggiungiParametri (APVTS::ParameterLayout& layout)
    {
        using Intervallo = juce::NormalisableRange<float>;
        using Float      = juce::AudioParameterFloat;
        using ID         = juce::ParameterID;

        // Il quarto valore dell'intervallo da' piu' precisione alla parte bassa della manopola.
        layout.add (std::make_unique<juce::AudioParameterBool> (ID { "comp_attivo", 1 }, "Comp Attivo", true));
        layout.add (std::make_unique<Float> (ID { "comp_soglia", 1 },   "Comp Soglia (dB)",    Intervallo (-60.0f, 0.0f, 0.1f), -18.0f));
        layout.add (std::make_unique<Float> (ID { "comp_rapporto", 1 }, "Comp Rapporto (x:1)", Intervallo (1.0f, 20.0f, 0.1f, 0.5f), 4.0f));
        layout.add (std::make_unique<Float> (ID { "comp_attacco", 1 },  "Comp Attacco (ms)",   Intervallo (0.1f, 100.0f, 0.1f, 0.4f), 10.0f));
        layout.add (std::make_unique<Float> (ID { "comp_rilascio", 1 }, "Comp Rilascio (ms)",  Intervallo (10.0f, 1000.0f, 1.0f, 0.4f), 120.0f));
        layout.add (std::make_unique<Float> (ID { "comp_makeup", 1 },   "Comp Makeup (dB)",    Intervallo (0.0f, 24.0f, 0.1f), 0.0f));
    }

    void prepara (const juce::dsp::ProcessSpec& spec)
    {
        frequenzaCampionamento = spec.sampleRate;
        riduzioneDb = 0.0f;
        makeupDb.reset (spec.sampleRate, 0.02);
        makeupDb.setCurrentAndTargetValue (isAttivo() ? makeup->load() : 0.0f);
    }

    void processa (juce::AudioBuffer<float>& buffer)
    {
        const bool  acceso     = isAttivo();
        const float sogliaDb   = soglia->load();
        const float pendenza   = 1.0f - 1.0f / rapporto->load();
        const float coeffAtt   = coefficiente (attacco->load());
        const float coeffRil   = coefficiente (rilascio->load());
        const int   numCanali  = buffer.getNumChannels();

        makeupDb.setTargetValue (acceso ? makeup->load() : 0.0f);

        float livelloMassimo = -120.0f, riduzioneMassima = 0.0f;

        for (int n = 0; n < buffer.getNumSamples(); ++n)
        {
            // 1. Livello: il picco piu' alto fra i canali, in dB
            float picco = 0.0f;
            for (int c = 0; c < numCanali; ++c)
                picco = juce::jmax (picco, std::abs (buffer.getSample (c, n)));

            const float livelloDb = juce::Decibels::gainToDecibels (picco, -120.0f);

            // 2. Curva: di quanti dB bisogna abbassare
            const float obiettivoDb = acceso ? calcolaRiduzione (livelloDb - sogliaDb, pendenza) : 0.0f;

            // 3. Attacco se la riduzione deve crescere, rilascio se deve calare
            const float coeff = obiettivoDb > riduzioneDb ? coeffAtt : coeffRil;
            riduzioneDb = obiettivoDb + coeff * (riduzioneDb - obiettivoDb);

            // 4. Applica lo stesso guadagno a tutti i canali
            const float guadagno = juce::Decibels::decibelsToGain (makeupDb.getNextValue() - riduzioneDb, -200.0f);
            for (int c = 0; c < numCanali; ++c)
                buffer.setSample (c, n, buffer.getSample (c, n) * guadagno);

            livelloMassimo   = juce::jmax (livelloMassimo, livelloDb);
            riduzioneMassima = juce::jmax (riduzioneMassima, riduzioneDb);
        }

        // Dati per l'interfaccia grafica
        livelloIngresso.registra (livelloMassimo);
        riduzioneAttuale.registra (riduzioneMassima);
    }

    static constexpr float ginocchioDb = 6.0f;   // larghezza della zona morbida intorno alla soglia

    // Curva del compressore, usata sia per l'audio sia per il grafico.
    // "eccesso" = di quanti dB il segnale supera la soglia (negativo se sta sotto)
    static float calcolaRiduzione (float eccesso, float pendenza)
    {
        if (eccesso <= -ginocchioDb * 0.5f)
            return 0.0f;

        if (eccesso >= ginocchioDb * 0.5f)
            return pendenza * eccesso;

        const float x = eccesso + ginocchioDb * 0.5f;
        return pendenza * x * x / (2.0f * ginocchioDb);
    }

    // Letti dall'interfaccia grafica
    Misuratore livelloIngresso  { -120.0f };
    Misuratore riduzioneAttuale { 0.0f };

private:
    bool isAttivo() const { return attivo->load() > 0.5f; }

    // Stessa legge della carica di un condensatore in un circuito RC: tau = R * C
    float coefficiente (float millisecondi) const
    {
        return std::exp (-1.0f / (millisecondi * 0.001f * (float) frequenzaCampionamento));
    }

    std::atomic<float>* attivo;
    std::atomic<float>* soglia;
    std::atomic<float>* rapporto;
    std::atomic<float>* attacco;
    std::atomic<float>* rilascio;
    std::atomic<float>* makeup;

    double frequenzaCampionamento = 44100.0;
    float  riduzioneDb = 0.0f;
    juce::SmoothedValue<float> makeupDb;
};

#pragma once
#include <array>
#include <cmath>
#include "PannelloEffetto.h"
#include "../Effetti/Equalizzatore.h"

/*  Risposta in frequenza: |H(f)| in dB da 20 Hz a 20 kHz (scala logaritmica, come l'orecchio).
    In arancione la curva totale, cioe' i quattro filtri messi in serie (in dB le risposte si sommano).
    In azzurro le curve dei singoli filtri. I pallini sono le frequenze di controllo: passa-alto, bassi, medi, alti.
    La curva si calcola con le stesse formule dell'audio (Equalizzatore::calcolaCoefficienti): e' quella che si sente.
*/
class PannelloEqualizzatore : public PannelloEffetto
{
public:
    PannelloEqualizzatore (APVTS& s, Equalizzatore& e)
        : PannelloEffetto (s, "Equalizzatore", "eq"), equalizzatore (e)
    {
    }

private:
    static constexpr double frequenzaMinima = 20.0, frequenzaMassima = 20000.0;
    static constexpr float  limiteDb = 15.0f;
    static constexpr int    punti = 256;

    Equalizzatore::Impostazioni leggiImpostazioni() const
    {
        Equalizzatore::Impostazioni s;
        s.passaAltoHz = valore ("passaalto");
        s.bassiHz = valore ("bassi_freq");  s.bassiDb = valore ("bassi_guadagno");
        s.mediHz  = valore ("medi_freq");   s.mediDb  = valore ("medi_guadagno");  s.mediQ = valore ("medi_q");
        s.altiHz  = valore ("alti_freq");   s.altiDb  = valore ("alti_guadagno");
        return s;
    }

    static juce::String nomeFrequenza (double f)
    {
        return f >= 1000.0 ? juce::String (f / 1000.0, 0) + "k" : juce::String (f, 0);
    }

    void disegnaGrafico (juce::Graphics& g, juce::Rectangle<float> area) override
    {
        const auto interno = disegnaRiquadro (g, area, "Risposta in frequenza (dB)");
        disegnaLegenda (g, area, "Bande", "Totale");

        // Spazio per i numeri degli assi
        auto traccia = interno;
        traccia.removeFromLeft (30.0f);
        traccia.removeFromBottom (16.0f);
        traccia.removeFromTop (6.0f);
        traccia.removeFromRight (6.0f);

        const double fs   = equalizzatore.getFrequenzaCampionamento();
        const double fMax = juce::jmin (frequenzaMassima, 0.49 * fs);
        const double logMin = std::log10 (frequenzaMinima), logMax = std::log10 (frequenzaMassima);

        auto x = [&] (double f)  { return juce::jmap ((float) std::log10 (f), (float) logMin, (float) logMax, traccia.getX(), traccia.getRight()); };
        auto y = [&] (double db) { return juce::jmap (juce::jlimit (-limiteDb, limiteDb, (float) db), -limiteDb, limiteDb, traccia.getBottom(), traccia.getY()); };

        // Griglia e numeri degli assi
        g.setFont (juce::FontOptions (11.0f));
        for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
        {
            g.setColour (Colori::griglia);
            g.drawVerticalLine (juce::roundToInt (x (f)), traccia.getY(), traccia.getBottom());
            g.setColour (Colori::testoSoft);
            g.drawText (nomeFrequenza (f), juce::Rectangle<float> (x (f) - 18.0f, traccia.getBottom() + 2.0f, 36.0f, 13.0f), juce::Justification::centred);
        }
        for (int db = -15; db <= 15; db += 5)
        {
            g.setColour (db == 0 ? Colori::testoSoft.withAlpha (0.55f) : Colori::griglia);
            g.drawHorizontalLine (juce::roundToInt (y (db)), traccia.getX(), traccia.getRight());
            g.setColour (Colori::testoSoft);
            g.drawText ((db > 0 ? "+" : "") + juce::String (db),
                        juce::Rectangle<float> (interno.getX(), y (db) - 7.0f, 27.0f, 14.0f), juce::Justification::centredRight);
        }

        // Le quattro sezioni: passa-alto, bassi, medi, alti
        const auto imp = leggiImpostazioni();
        const auto k   = Equalizzatore::calcolaCoefficienti (imp, fs);
        const bool acceso = isAcceso();

        const std::array<bool, 4> attiva {
            imp.passaAltoHz > Equalizzatore::minPassaAlto + 0.01f,
            std::abs (imp.bassiDb) > 0.05f, std::abs (imp.mediDb) > 0.05f, std::abs (imp.altiDb) > 0.05f };
        const std::array<bool, 4> evidenziata {
            staRegolando ("passaalto"),
            staRegolando ("bassi_freq") || staRegolando ("bassi_guadagno"),
            staRegolando ("medi_freq")  || staRegolando ("medi_guadagno") || staRegolando ("medi_q"),
            staRegolando ("alti_freq")  || staRegolando ("alti_guadagno") };

        std::array<juce::Path, 4> bande;
        juce::Path totale;

        for (int i = 0; i < punti; ++i)
        {
            const double f = frequenzaMinima * std::pow (fMax / frequenzaMinima, (double) i / (punti - 1));
            double somma = 0.0;

            for (size_t b = 0; b < 4; ++b)
            {
                const double db = Equalizzatore::moduloDb (k[b], f, fs);
                somma += db;

                if (i == 0) bande[b].startNewSubPath (x (f), y (db));
                else        bande[b].lineTo (x (f), y (db));
            }

            if (i == 0) totale.startNewSubPath (x (f), y (somma));
            else        totale.lineTo (x (f), y (somma));
        }

        {
            juce::Graphics::ScopedSaveState salva (g);
            g.reduceClipRegion (traccia.expanded (1.0f).toNearestInt());

            // Singoli filtri
            for (size_t b = 0; b < 4; ++b)
            {
                if (! attiva[b] && ! evidenziata[b])
                    continue;

                g.setColour (evidenziata[b] ? Colori::ingresso : Colori::ingresso.withAlpha (0.55f));
                g.strokePath (bande[b], juce::PathStrokeType (evidenziata[b] ? 2.5f : 1.5f));
            }

            // Curva totale, con la zona colorata tra la curva e la linea dei 0 dB
            juce::Path riempimento (totale);
            riempimento.lineTo (x (fMax), y (0.0));
            riempimento.lineTo (x (frequenzaMinima), y (0.0));
            riempimento.closeSubPath();

            g.setColour ((acceso ? Colori::uscita : Colori::testoSoft).withAlpha (0.18f));
            g.fillPath (riempimento);
            g.setColour (acceso ? Colori::uscita : Colori::testoSoft);
            g.strokePath (totale, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));
        }

        // Pallini sulle frequenze di controllo (sulla curva del filtro a cui appartengono)
        struct Maniglia { const char* nome; double frequenza; size_t banda; };
        const std::array<Maniglia, 4> maniglie {{
            { "HP",    imp.passaAltoHz, 0 }, { "Bassi", imp.bassiHz, 1 }, { "Medi", imp.mediHz, 2 }, { "Alti", imp.altiHz, 3 } }};

        g.setFont (juce::FontOptions (11.0f));
        for (const auto& m : maniglie)
        {
            if (! attiva[m.banda] && m.banda == 0)
                continue;                                              // passa-alto escluso: niente pallino

            const float px = x (m.frequenza);
            const float py = y (Equalizzatore::moduloDb (k[m.banda], m.frequenza, fs));
            const bool forte = evidenziata[m.banda];
            const auto pallino = juce::Rectangle<float> (forte ? 14.0f : 11.0f, forte ? 14.0f : 11.0f).withCentre ({ px, py });

            g.setColour (forte ? Colori::testo : Colori::grafico);
            g.fillEllipse (pallino);
            g.setColour (forte ? Colori::uscita : Colori::ingresso);
            g.drawEllipse (pallino, 2.5f);

            g.setColour (Colori::testoSoft);
            const float ty = py > traccia.getY() + 26.0f ? py - 22.0f : py + 9.0f;
            g.drawText (m.nome, juce::Rectangle<float> (px - 24.0f, ty, 48.0f, 13.0f), juce::Justification::centred);
        }
    }

    Equalizzatore& equalizzatore;
};

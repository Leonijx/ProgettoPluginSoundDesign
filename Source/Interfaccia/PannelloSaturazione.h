#pragma once
#include "PannelloEffetto.h"
#include "../Effetti/Saturazione.h"

/*  Sinistra: la curva di saturazione. La parte piena e' quella usata dal suono in questo momento.
    Destra: la forma d'onda prima e dopo l'effetto.
*/
class PannelloSaturazione : public PannelloEffetto
{
public:
    PannelloSaturazione (APVTS& s, Saturazione& effetto)
        : PannelloEffetto (s, "Saturazione", "sat"), saturazione (effetto)
    {
        prima.fill (0.0f);
        dopo.fill (0.0f);
    }

private:
    void aggiorna() override
    {
        if (saturazione.oscilloscopio.leggi (prima, dopo))
        {
            float nuovo = 0.0f;
            for (auto v : prima)
                nuovo = juce::jmax (nuovo, std::abs (v));

            picco = juce::jmax (nuovo, picco * 0.9f);
        }
    }

    void disegnaGrafico (juce::Graphics& g, juce::Rectangle<float> area) override
    {
        auto sinistra = area.removeFromLeft (juce::jmin (area.getHeight() * 1.15f, area.getWidth() * 0.45f));
        area.removeFromLeft (12.0f);
        disegnaCurva (g, sinistra);
        disegnaOnde (g, area);
    }

    void disegnaCurva (juce::Graphics& g, juce::Rectangle<float> riquadro)
    {
        const auto area = disegnaRiquadro (g, riquadro, "Ingresso > Uscita");
        const float drive = juce::Decibels::decibelsToGain (valore ("drive"));
        const float bias  = valore ("asimmetria") * 0.01f;
        const float mix   = valore ("mix") * 0.01f;
        const float out   = juce::Decibels::decibelsToGain (valore ("uscita"));
        const bool  acceso = isAcceso();

        auto x = [&] (float v) { return juce::jmap (v, -1.0f, 1.0f, area.getX(), area.getRight()); };
        auto y = [&] (float v) { return juce::jmap (v, -1.0f, 1.0f, area.getBottom(), area.getY()); };

        // Stessa formula usata per l'audio
        auto f = [&] (float v)
        {
            return acceso ? (v + mix * (Saturazione::curva (v, drive, bias) - v)) * out : v;
        };

        g.setColour (Colori::griglia);
        g.drawVerticalLine (juce::roundToInt (x (0.0f)), area.getY(), area.getBottom());
        g.drawHorizontalLine (juce::roundToInt (y (0.0f)), area.getX(), area.getRight());

        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (area.toNearestInt());

        // Diagonale: come sarebbe senza saturazione
        g.setColour (Colori::ingresso.withAlpha (0.6f));
        g.drawLine (x (-1.0f), y (-1.0f), x (1.0f), y (1.0f), 1.5f);

        auto traccia = [&] (float limite)
        {
            juce::Path p;
            for (int i = 0; i <= 200; ++i)
            {
                const float v = limite * ((float) i / 100.0f - 1.0f);
                if (i == 0) p.startNewSubPath (x (v), y (f (v)));
                else        p.lineTo (x (v), y (f (v)));
            }
            return p;
        };

        const auto colore = acceso ? Colori::uscita : Colori::testoSoft;
        g.setColour (colore.withAlpha (0.45f));
        g.strokePath (traccia (1.0f), juce::PathStrokeType (2.0f));

        if (picco > 0.001f)
        {
            g.setColour (colore);
            g.strokePath (traccia (juce::jmin (1.0f, picco)),
                          juce::PathStrokeType (4.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void disegnaOnde (juce::Graphics& g, juce::Rectangle<float> riquadro)
    {
        const auto area = disegnaRiquadro (g, riquadro, "Forma d'onda");
        disegnaLegenda (g, riquadro, "Prima", "Dopo");

        g.setColour (Colori::griglia);
        g.drawHorizontalLine (juce::roundToInt (area.getCentreY()), area.getX(), area.getRight());

        // Ingrandisce i suoni deboli. La scala e' la stessa per le due onde, che restano confrontabili.
        float massimo = 0.05f;
        for (size_t i = 0; i < prima.size(); ++i)
            massimo = juce::jmax (massimo, std::abs (prima[i]), std::abs (dopo[i]));

        // Si allarga subito, cosi' l'onda non esce mai dal riquadro, e si stringe con calma
        scala = massimo > scala ? massimo : scala + 0.1f * (massimo - scala);

        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (area.toNearestInt());

        auto disegna = [&] (const Oscilloscopio::Traccia& onda, juce::Colour colore, float spessore)
        {
            juce::Path p;
            for (size_t i = 0; i < onda.size(); ++i)
            {
                const float x = juce::jmap ((float) i, 0.0f, (float) (onda.size() - 1), area.getX(), area.getRight());
                const float y = area.getCentreY() - onda[i] / scala * area.getHeight() * 0.46f;
                if (i == 0) p.startNewSubPath (x, y);
                else        p.lineTo (x, y);
            }
            g.setColour (colore);
            g.strokePath (p, juce::PathStrokeType (spessore, juce::PathStrokeType::curved));
        };

        disegna (prima, Colori::ingresso, 1.8f);
        disegna (dopo, Colori::uscita, 2.5f);
    }

    Saturazione& saturazione;
    Oscilloscopio::Traccia prima, dopo;
    float picco = 0.0f, scala = 0.05f;
};

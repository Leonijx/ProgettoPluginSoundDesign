#pragma once
#include "PannelloEffetto.h"
#include "../Effetti/Compressore.h"

/*  Sinistra: curva ingresso/uscita. Il pallino e' il suono in questo momento.
    Destra: ultimi 6 secondi. In azzurro il livello in ingresso, in arancione i dB tolti:
            qui si vedono l'attacco e il rilascio.
*/
class PannelloCompressore : public PannelloEffetto
{
public:
    PannelloCompressore (APVTS& s, Compressore& c)
        : PannelloEffetto (s, "Compressione", "comp"), compressore (c)
    {
        storiaLivello.fill (minimoDb);
        storiaRiduzione.fill (0.0f);
    }

private:
    static constexpr float  minimoDb = -60.0f;
    static constexpr float  massimaRiduzioneDb = 24.0f;
    static constexpr size_t punti = 180;               // 6 secondi a 30 immagini al secondo

    void aggiorna() override
    {
        // Sale subito, scende con calma: altrimenti il pallino tremerebbe
        livelloDb   = juce::jmax (compressore.livelloIngresso.leggi(), livelloDb - 1.5f, minimoDb);
        riduzioneDb = compressore.riduzioneAttuale.leggi();

        storiaLivello[posizione]   = livelloDb;
        storiaRiduzione[posizione] = riduzioneDb;
        posizione = (posizione + 1) % punti;
    }

    void disegnaGrafico (juce::Graphics& g, juce::Rectangle<float> area) override
    {
        auto sinistra = area.removeFromLeft (juce::jmin (area.getHeight() * 1.15f, area.getWidth() * 0.45f));
        area.removeFromLeft (12.0f);
        disegnaCurva (g, sinistra);
        disegnaStoria (g, area);
    }

    void disegnaCurva (juce::Graphics& g, juce::Rectangle<float> riquadro)
    {
        const auto area = disegnaRiquadro (g, riquadro, "Ingresso > Uscita (dB)");
        const float soglia   = valore ("soglia");
        const float pendenza = 1.0f - 1.0f / valore ("rapporto");
        const float makeup   = valore ("makeup");
        const bool  acceso   = isAcceso();

        auto x = [&] (float db) { return juce::jmap (db, minimoDb, 0.0f, area.getX(), area.getRight()); };
        auto y = [&] (float db) { return juce::jmap (db, minimoDb, 0.0f, area.getBottom(), area.getY()); };

        g.setColour (Colori::griglia);
        for (float db = minimoDb; db <= 0.0f; db += 12.0f)
        {
            g.drawVerticalLine (juce::roundToInt (x (db)), area.getY(), area.getBottom());
            g.drawHorizontalLine (juce::roundToInt (y (db)), area.getX(), area.getRight());
        }

        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (area.expanded (6.0f).toNearestInt());

        // Diagonale: come sarebbe senza compressione
        g.setColour (Colori::ingresso.withAlpha (0.6f));
        g.drawLine (x (minimoDb), y (minimoDb), x (0.0f), y (0.0f), 1.5f);

        if (acceso)
        {
            const bool evidenzia = staRegolando ("soglia");
            const float tratti[] = { 4.0f, 4.0f };
            g.setColour (evidenzia ? Colori::testo : Colori::testoSoft);
            g.drawDashedLine ({ x (soglia), area.getY(), x (soglia), area.getBottom() }, tratti, 2, evidenzia ? 2.0f : 1.0f);
        }

        juce::Path curva;
        for (float db = minimoDb; db <= 0.0f; db += 0.5f)
        {
            // Stessa formula usata per l'audio
            const float uscita = acceso ? db - Compressore::calcolaRiduzione (db - soglia, pendenza) + makeup : db;

            if (db <= minimoDb) curva.startNewSubPath (x (db), y (uscita));
            else                curva.lineTo (x (db), y (uscita));
        }

        g.setColour (acceso ? Colori::uscita : Colori::testoSoft);
        g.strokePath (curva, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));

        if (livelloDb > minimoDb)
        {
            const float uscita = livelloDb - riduzioneDb + (acceso ? makeup : 0.0f);
            const auto pallino = juce::Rectangle<float> (13.0f, 13.0f)
                                     .withCentre ({ x (juce::jmin (0.0f, livelloDb)), y (juce::jlimit (minimoDb, 0.0f, uscita)) });
            g.setColour (Colori::testo);
            g.fillEllipse (pallino);
            g.setColour (Colori::uscita);
            g.drawEllipse (pallino, 3.0f);
        }
    }

    void disegnaStoria (juce::Graphics& g, juce::Rectangle<float> riquadro)
    {
        auto area = disegnaRiquadro (g, riquadro, "Ultimi 6 secondi");
        disegnaLegenda (g, riquadro, "Livello", "dB tolti");

        auto lettura = area.removeFromBottom (30.0f);
        area.removeFromBottom (4.0f);

        juce::Path livello, riduzione, bordo;
        livello.startNewSubPath (area.getBottomLeft());
        riduzione.startNewSubPath (area.getTopLeft());

        for (size_t i = 0; i < punti; ++i)
        {
            const size_t k = (posizione + i) % punti;
            const float  x = juce::jmap ((float) i, 0.0f, (float) (punti - 1), area.getX(), area.getRight());
            livello.lineTo (x, juce::jmap (juce::jmin (0.0f, storiaLivello[k]), minimoDb, 0.0f, area.getBottom(), area.getY()));

            const float y = juce::jmap (juce::jmin (massimaRiduzioneDb, storiaRiduzione[k]),
                                        0.0f, massimaRiduzioneDb, area.getY(), area.getBottom());
            riduzione.lineTo (x, y);
            if (i == 0) bordo.startNewSubPath (x, y);
            else        bordo.lineTo (x, y);
        }

        livello.lineTo (area.getBottomRight());
        livello.closeSubPath();
        riduzione.lineTo (area.getTopRight());
        riduzione.closeSubPath();

        g.setColour (Colori::ingresso.withAlpha (0.45f));
        g.fillPath (livello);
        g.setColour (Colori::uscita.withAlpha (0.35f));
        g.fillPath (riduzione);
        g.setColour (Colori::uscita);
        g.strokePath (bordo, juce::PathStrokeType (2.0f));

        g.setColour (Colori::testo);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText ("Riduzione: " + juce::String (riduzioneDb, 1) + " dB", lettura, juce::Justification::centredLeft);
    }

    Compressore& compressore;
    float livelloDb = minimoDb, riduzioneDb = 0.0f;
    std::array<float, punti> storiaLivello, storiaRiduzione;
    size_t posizione = 0;
};

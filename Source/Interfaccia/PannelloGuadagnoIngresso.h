#pragma once
#include "PannelloEffetto.h"
#include <optional>
#include "../Effetti/GuadagnoIngresso.h"

/*  Sinistra: retta ingresso/uscita. Il guadagno la sposta verso l'alto o verso il basso;
              la zona sopra 0 dBFS e' il fondo scala. Il pallino e' il suono in questo momento.
    Destra:   ultimi 6 secondi. In azzurro il livello in ingresso, in arancione quello in uscita.
              La linea tratteggiata e' la soglia del compressore, la prossima tappa della catena:
              si vede quanto segnale ci arriva sopra.
*/
class PannelloGuadagnoIngresso : public PannelloEffetto
{
public:
    PannelloGuadagnoIngresso (APVTS& s, GuadagnoIngresso& g)
        : PannelloEffetto (s, "Input Gain", "gain"), guadagnoIngresso (g)
    {
        storiaIngresso.fill (minimoDb);
        storiaUscita.fill (minimoDb);
    }

private:
    static constexpr float  minimoDb  = -60.0f;
    static constexpr float  massimoDb = 24.0f;         // = guadagno massimo: l'uscita non va oltre
    static constexpr size_t punti     = 180;           // 6 secondi a 30 immagini al secondo

    void aggiorna() override
    {
        // Sale subito, scende con calma: altrimenti il pallino tremerebbe
        livelloIngressoDb = juce::jmax (guadagnoIngresso.livelloIngresso.leggi(), livelloIngressoDb - 1.5f, minimoDb);
        livelloUscitaDb   = juce::jmax (guadagnoIngresso.livelloUscita.leggi(),   livelloUscitaDb - 1.5f,   minimoDb);

        storiaIngresso[posizione] = livelloIngressoDb;
        storiaUscita[posizione]   = livelloUscitaDb;
        posizione = (posizione + 1) % punti;
    }

    void disegnaGrafico (juce::Graphics& g, juce::Rectangle<float> area) override
    {
        auto sinistra = area.removeFromLeft (juce::jmin (area.getHeight() * 1.15f, area.getWidth() * 0.45f));
        area.removeFromLeft (12.0f);
        disegnaCurva (g, sinistra);
        disegnaStoria (g, area);
    }

    static juce::String conSegno (float db)
    {
        return (db > 0.0f ? "+" : "") + juce::String (db, 1);
    }

    void disegnaCurva (juce::Graphics& g, juce::Rectangle<float> riquadro)
    {
        const auto  area    = disegnaRiquadro (g, riquadro, "Ingresso > Uscita (dB)");
        const bool  acceso  = isAcceso();
        const float guadagnoDb = acceso ? valore ("guadagno") : 0.0f;

        // Asse orizzontale: ingresso da -60 a 0 dB. Asse verticale: uscita da -60 a +24 dB.
        auto x = [&] (float db) { return juce::jmap (db, minimoDb, 0.0f, area.getX(), area.getRight()); };
        auto y = [&] (float db) { return juce::jmap (db, minimoDb, massimoDb, area.getBottom(), area.getY()); };

        // Sopra 0 dBFS: l'audio digitale non puo' andare oltre senza tagliarsi
        g.setColour (Colori::uscita.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float> (area.getX(), y (massimoDb), area.getWidth(), y (0.0f) - y (massimoDb)));

        g.setColour (Colori::griglia);
        for (float db = minimoDb; db <= massimoDb; db += 12.0f)
        {
            g.drawHorizontalLine (juce::roundToInt (y (db)), area.getX(), area.getRight());

            if (db <= 0.0f)
                g.drawVerticalLine (juce::roundToInt (x (db)), area.getY(), area.getBottom());
        }

        juce::Graphics::ScopedSaveState salva (g);
        g.reduceClipRegion (area.expanded (6.0f).toNearestInt());

        // Linea del fondo scala
        const float tratti[] = { 4.0f, 4.0f };
        g.setColour (Colori::testoSoft);
        g.drawDashedLine ({ area.getX(), y (0.0f), area.getRight(), y (0.0f) }, tratti, 2, 1.0f);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("0 dBFS", juce::Rectangle<float> (area.getX() + 4.0f, y (0.0f) - 16.0f, 60.0f, 14.0f),
                    juce::Justification::centredLeft);

        // Diagonale: come sarebbe senza guadagno (uscita = ingresso)
        g.setColour (Colori::ingresso.withAlpha (0.6f));
        g.drawLine (x (minimoDb), y (minimoDb), x (0.0f), y (0.0f), 1.5f);

        // Segmento che mostra di quanto il guadagno sposta la retta
        const bool evidenzia = staRegolando ("guadagno");
        if (acceso && std::abs (guadagnoDb) > 0.05f)
        {
            const float riferimento = -30.0f;
            const float xs = x (riferimento);
            g.setColour (evidenzia ? Colori::testo : Colori::testoSoft);
            g.drawLine (xs, y (riferimento), xs, y (riferimento + guadagnoDb), evidenzia ? 2.5f : 1.5f);

            // Etichetta su fondo scuro, cosi' si legge anche sopra le linee
            const float meta = y (riferimento + guadagnoDb * 0.5f);
            const juce::Rectangle<float> etichetta (xs + 6.0f, meta - 9.0f, 64.0f, 18.0f);
            g.setColour (Colori::grafico.withAlpha (0.85f));
            g.fillRoundedRectangle (etichetta, 3.0f);
            g.setColour (evidenzia ? Colori::testo : Colori::testoSoft);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawText (conSegno (guadagnoDb) + " dB", etichetta, juce::Justification::centred);
        }

        // Retta uscita = ingresso + guadagno (stessa formula dell'audio)
        juce::Path retta;
        retta.startNewSubPath (x (minimoDb), y (minimoDb + guadagnoDb));
        retta.lineTo (x (0.0f), y (0.0f + guadagnoDb));

        g.setColour (acceso ? Colori::uscita : Colori::testoSoft);
        g.strokePath (retta, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved));

        if (livelloIngressoDb > minimoDb)
        {
            const auto pallino = juce::Rectangle<float> (13.0f, 13.0f)
                                     .withCentre ({ x (juce::jmin (0.0f, livelloIngressoDb)),
                                                    y (juce::jlimit (minimoDb, massimoDb, livelloUscitaDb)) });
            g.setColour (Colori::testo);
            g.fillEllipse (pallino);
            g.setColour (Colori::uscita);
            g.drawEllipse (pallino, 3.0f);
        }
    }

    void disegnaStoria (juce::Graphics& g, juce::Rectangle<float> riquadro)
    {
        auto area = disegnaRiquadro (g, riquadro, "Ultimi 6 secondi (dBFS)");
        disegnaLegenda (g, riquadro, "Ingresso", "Uscita");

        auto lettura = area.removeFromBottom (30.0f);
        area.removeFromBottom (4.0f);

        auto y = [&] (float db)
        {
            return juce::jmap (juce::jlimit (minimoDb, massimoDb, db), minimoDb, massimoDb, area.getBottom(), area.getY());
        };

        // Soglia del compressore, se esiste ed e' acceso: e' li' che il segnale comincia a essere trattato
        std::optional<float> sogliaCompressore;
        auto* sogliaComp  = stato.getRawParameterValue ("comp_soglia");
        auto* compAttivo  = stato.getRawParameterValue ("comp_attivo");
        if (sogliaComp != nullptr && (compAttivo == nullptr || compAttivo->load() > 0.5f))
            sogliaCompressore = sogliaComp->load();

        g.setColour (Colori::griglia);
        for (float db = minimoDb; db <= massimoDb; db += 12.0f)
            g.drawHorizontalLine (juce::roundToInt (y (db)), area.getX(), area.getRight());

        const float tratti[] = { 4.0f, 4.0f };

        // Fondo scala
        g.setColour (Colori::testoSoft);
        g.drawDashedLine ({ area.getX(), y (0.0f), area.getRight(), y (0.0f) }, tratti, 2, 1.0f);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("0 dBFS", juce::Rectangle<float> (area.getX() + 4.0f, y (0.0f) - 16.0f, 60.0f, 14.0f),
                    juce::Justification::centredLeft);

        if (sogliaCompressore.has_value())
        {
            g.setColour (Colori::ingresso.withAlpha (0.8f));
            g.drawDashedLine ({ area.getX(), y (*sogliaCompressore), area.getRight(), y (*sogliaCompressore) }, tratti, 2, 1.0f);
            g.drawText ("Soglia comp.", juce::Rectangle<float> (area.getRight() - 94.0f, y (*sogliaCompressore) - 16.0f, 90.0f, 14.0f),
                        juce::Justification::centredRight);
        }

        juce::Path ingresso, uscita, bordoUscita;
        ingresso.startNewSubPath (area.getBottomLeft());
        uscita.startNewSubPath (area.getBottomLeft());

        for (size_t i = 0; i < punti; ++i)
        {
            const size_t k  = (posizione + i) % punti;
            const float  xi = juce::jmap ((float) i, 0.0f, (float) (punti - 1), area.getX(), area.getRight());

            ingresso.lineTo (xi, y (storiaIngresso[k]));
            uscita.lineTo (xi, y (storiaUscita[k]));

            if (i == 0) bordoUscita.startNewSubPath (xi, y (storiaUscita[k]));
            else        bordoUscita.lineTo (xi, y (storiaUscita[k]));
        }

        ingresso.lineTo (area.getBottomRight());
        ingresso.closeSubPath();
        uscita.lineTo (area.getBottomRight());
        uscita.closeSubPath();

        g.setColour (Colori::ingresso.withAlpha (0.45f));
        g.fillPath (ingresso);
        g.setColour (Colori::uscita.withAlpha (0.20f));
        g.fillPath (uscita);
        g.setColour (Colori::uscita);
        g.strokePath (bordoUscita, juce::PathStrokeType (2.0f));

        // Lettura numerica: guadagno a sinistra, picco in uscita a destra
        const bool acceso = isAcceso();
        g.setColour (Colori::testo);
        g.setFont (juce::FontOptions (18.0f, juce::Font::bold));
        g.drawText ("Guadagno: " + conSegno (acceso ? valore ("guadagno") : 0.0f) + " dB", lettura, juce::Justification::centredLeft);

        const bool oltre = livelloUscitaDb > 0.0f;
        g.setColour (oltre ? Colori::uscita : Colori::testo);
        g.drawText ("Picco: " + (livelloUscitaDb <= minimoDb ? juce::String ("--") : juce::String (livelloUscitaDb, 1)) + " dBFS",
                    lettura, juce::Justification::centredRight);
    }

    GuadagnoIngresso& guadagnoIngresso;
    float livelloIngressoDb = minimoDb, livelloUscitaDb = minimoDb;
    std::array<float, punti> storiaIngresso, storiaUscita;
    size_t posizione = 0;
};

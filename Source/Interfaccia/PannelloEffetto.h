#pragma once
#include <JuceHeader.h>
#include "Stile.h"

/*  Base comune dei pannelli dei sei effetti.

    I controlli nascono da soli: il pannello cerca tutti i parametri il cui ID inizia con il
    prefisso dell'effetto (es. "comp_") e crea manopole, interruttori e menu.
    Il parametro "<prefisso>_attivo" diventa l'interruttore in alto a destra.

    Per aggiungere un grafico bastano due funzioni:
        aggiorna()          legge i dati nuovi, 30 volte al secondo
        disegnaGrafico()    disegna nell'area sopra le manopole
*/
class PannelloEffetto : public juce::Component,
                        private juce::Timer
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    PannelloEffetto (APVTS& statoPlugin, const juce::String& titoloEffetto, const juce::String& prefissoID)
        : stato (statoPlugin), titolo (titoloEffetto), prefisso (prefissoID)
    {
        for (auto* p : stato.processor.getParameters())
            if (auto* parametro = dynamic_cast<juce::RangedAudioParameter*> (p))
                if (parametro->paramID.startsWith (prefisso + "_"))
                    creaControllo (*parametro);
    }

    bool haInterruttore() const   { return stato.getRawParameterValue (prefisso + "_attivo") != nullptr; }
    bool isAcceso() const         { return haInterruttore() ? valore ("attivo") > 0.5f : ! controlli.empty(); }

    void paint (juce::Graphics& g) override
    {
        g.setColour (Colori::pannello);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

        g.setColour (Colori::testo);
        g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
        g.drawText (titolo, areaTitolo, juce::Justification::centredLeft);

        disegnaGrafico (g, areaGrafico.toFloat());
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (18, 12);
        areaTitolo = area.removeFromTop (32);

        if (interruttore != nullptr)
            interruttore->setBounds (areaTitolo.removeFromRight (74));

        area.removeFromTop (8);

        // Le manopole stanno in basso, al massimo 8 per riga
        const int numero = (int) controlli.size();
        const int righe  = (numero + 7) / 8;
        auto zona = area.removeFromBottom (righe * 118);

        for (int r = 0; r < righe; ++r)
        {
            auto riga = zona.removeFromTop (118);
            const int inRiga = juce::jmin (8, numero - r * 8);
            const int larghezza = juce::jmin (130, riga.getWidth() / inRiga);
            riga = riga.withSizeKeepingCentre (larghezza * inRiga, riga.getHeight());

            for (int i = 0; i < inRiga; ++i)
            {
                auto& c = *controlli[(size_t) (r * 8 + i)];
                auto cella = riga.removeFromLeft (larghezza).reduced (4, 0);
                c.etichetta.setBounds (cella.removeFromTop (22));

                if (dynamic_cast<juce::Slider*> (c.componente.get()) != nullptr)
                    c.componente->setBounds (cella);
                else
                    c.componente->setBounds (cella.withSizeKeepingCentre (cella.getWidth(), 28));
            }
        }

        area.removeFromBottom (righe > 0 ? 10 : 0);
        areaGrafico = area;
    }

protected:
    virtual void aggiorna() {}

    virtual void disegnaGrafico (juce::Graphics& g, juce::Rectangle<float> area)
    {
        g.setColour (Colori::grafico);
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (Colori::testoSoft);
        g.setFont (juce::FontOptions (15.0f));
        g.drawText (controlli.empty() ? "Effetto da completare" : "Grafico da completare",
                    area, juce::Justification::centred);
    }

    // Valore attuale di un parametro, senza prefisso: valore ("soglia")
    float valore (const juce::String& nome) const
    {
        return stato.getRawParameterValue (prefisso + "_" + nome)->load();
    }

    // Vero mentre l'utente trascina quella manopola: utile per evidenziarla nel grafico
    bool staRegolando (const juce::String& nome) const
    {
        for (auto& c : controlli)
            if (c->id == prefisso + "_" + nome)
                return c->componente->isMouseButtonDown();

        return false;
    }

    // Riquadro con titolo, usato dai grafici. Restituisce l'area libera all'interno.
    static juce::Rectangle<float> disegnaRiquadro (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& nome)
    {
        g.setColour (Colori::grafico);
        g.fillRoundedRectangle (area, 6.0f);
        auto interno = area.reduced (12.0f, 8.0f);
        g.setColour (Colori::testoSoft);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (nome, interno.removeFromTop (18.0f), juce::Justification::centredLeft);
        interno.removeFromTop (6.0f);
        return interno;
    }

    static void disegnaLegenda (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& prima, const juce::String& dopo)
    {
        auto riga = area.reduced (12.0f, 8.0f).removeFromTop (18.0f);
        g.setFont (juce::FontOptions (13.0f));

        auto voce = [&] (const juce::String& nome, juce::Colour colore)
        {
            auto testo = riga.removeFromRight (62.0f);
            g.setColour (colore);
            g.drawText (nome, testo, juce::Justification::centredLeft);
            auto segno = riga.removeFromRight (16.0f);
            g.fillRect (segno.withSizeKeepingCentre (10.0f, 3.0f));
            riga.removeFromRight (6.0f);
        };

        voce (dopo, Colori::uscita);
        voce (prima, Colori::ingresso);
    }

    APVTS& stato;

private:
    struct Controllo
    {
        juce::String id;
        juce::Label etichetta;
        std::unique_ptr<juce::Component> componente;

        // Collegano il controllo al parametro. Stanno in fondo perche' vanno distrutti per primi.
        std::unique_ptr<APVTS::SliderAttachment>   legameSlider;
        std::unique_ptr<APVTS::ButtonAttachment>   legameBottone;
        std::unique_ptr<APVTS::ComboBoxAttachment> legameMenu;
    };

    void creaControllo (juce::RangedAudioParameter& parametro)
    {
        const auto id = parametro.paramID;

        if (id == prefisso + "_attivo")
        {
            interruttore = std::make_unique<juce::ToggleButton> ("Attivo");
            addAndMakeVisible (*interruttore);
            legameInterruttore = std::make_unique<APVTS::ButtonAttachment> (stato, id, *interruttore);
            return;
        }

        auto c = std::make_unique<Controllo>();
        c->id = id;

        // "Comp Soglia (dB)" nella DAW diventa "Soglia (dB)" nel pannello
        auto nome = parametro.getName (64);
        if (nome.startsWithIgnoreCase (prefisso + " "))
            nome = nome.substring (prefisso.length() + 1);

        c->etichetta.setText (nome, juce::dontSendNotification);
        c->etichetta.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (c->etichetta);

        if (auto* scelta = dynamic_cast<juce::AudioParameterChoice*> (&parametro))
        {
            auto menu = std::make_unique<juce::ComboBox>();
            menu->addItemList (scelta->choices, 1);
            c->legameMenu = std::make_unique<APVTS::ComboBoxAttachment> (stato, id, *menu);
            c->componente = std::move (menu);
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (&parametro) != nullptr)
        {
            auto bottone = std::make_unique<juce::ToggleButton>();
            c->legameBottone = std::make_unique<APVTS::ButtonAttachment> (stato, id, *bottone);
            c->componente = std::move (bottone);
        }
        else
        {
            auto manopola = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag,
                                                            juce::Slider::TextBoxBelow);
            manopola->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20);
            manopola->setTooltip ("Doppio clic per tornare al valore iniziale");
            c->legameSlider = std::make_unique<APVTS::SliderAttachment> (stato, id, *manopola);
            c->componente = std::move (manopola);
        }

        addAndMakeVisible (*c->componente);
        controlli.push_back (std::move (c));
    }

    // Il timer lavora solo per il pannello aperto
    void visibilityChanged() override
    {
        if (isVisible())
            startTimerHz (30);
        else
            stopTimer();
    }

    void timerCallback() override
    {
        aggiorna();
        repaint (areaGrafico);
    }

    const juce::String titolo, prefisso;
    juce::Rectangle<int> areaTitolo, areaGrafico;

    std::unique_ptr<juce::ToggleButton> interruttore;
    std::unique_ptr<APVTS::ButtonAttachment> legameInterruttore;
    std::vector<std::unique_ptr<Controllo>> controlli;
};

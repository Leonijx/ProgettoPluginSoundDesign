#include "PluginEditor.h"

#include "Interfaccia/PannelloGuadagnoIngresso.h"
#include "Interfaccia/PannelloEqualizzatore.h"
#include "Interfaccia/PannelloCompressore.h"
#include "Interfaccia/PannelloSaturazione.h"
#include "Interfaccia/PannelloRitardo.h"
#include "Interfaccia/PannelloRiverbero.h"

PluginDistorsioneAudioProcessorEditor::PluginDistorsioneAudioProcessorEditor (PluginDistorsioneAudioProcessor& p)
    : AudioProcessorEditor (&p), processore (p)
{
    setLookAndFeel (&stile);

    // Stesso ordine in cui l'audio attraversa gli effetti
    auto& s = p.parametri;
    aggiungi ("Input Gain",  std::make_unique<PannelloGuadagnoIngresso> (s, p.guadagnoIngresso));
    aggiungi ("EQ",          std::make_unique<PannelloEqualizzatore> (s, p.equalizzatore));
    aggiungi ("Compressore", std::make_unique<PannelloCompressore> (s, p.compressore));
    aggiungi ("Saturazione", std::make_unique<PannelloSaturazione> (s, p.saturazione));
    aggiungi ("Delay",       std::make_unique<PannelloRitardo> (s, p.ritardo));
    aggiungi ("Riverbero",   std::make_unique<PannelloRiverbero> (s, p.riverbero));

    setResizable (true, true);
    setResizeLimits (860, 520, 1600, 1100);
    setSize (920, 580);

    apriPannello (p.pannelloAperto);
    timerCallback();
    startTimerHz (10);
}

PluginDistorsioneAudioProcessorEditor::~PluginDistorsioneAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void PluginDistorsioneAudioProcessorEditor::aggiungi (const juce::String& nome, std::unique_ptr<PannelloEffetto> pannello)
{
    const int indice = (int) caselle.size();

    auto casella = std::make_unique<Casella> (nome);
    casella->onClick = [this, indice] { apriPannello (indice); };
    addAndMakeVisible (*casella);
    addChildComponent (*pannello);   // aggiunto ma nascosto

    caselle.push_back (std::move (casella));
    pannelli.push_back (std::move (pannello));
}

void PluginDistorsioneAudioProcessorEditor::apriPannello (int indice)
{
    processore.pannelloAperto = indice;

    for (int i = 0; i < (int) pannelli.size(); ++i)
    {
        pannelli[(size_t) i]->setVisible (i == indice);
        caselle[(size_t) i]->setToggleState (i == indice, juce::dontSendNotification);
    }
}

// Tiene aggiornate le spie, anche quando e' la DAW a cambiare un parametro
void PluginDistorsioneAudioProcessorEditor::timerCallback()
{
    for (size_t i = 0; i < caselle.size(); ++i)
    {
        const bool acceso = pannelli[i]->isAcceso();

        if (caselle[i]->acceso != acceso)
        {
            caselle[i]->acceso = acceso;
            caselle[i]->repaint();
        }
    }
}

void PluginDistorsioneAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colori::sfondo);

    // Linea del segnale che collega le caselle
    if (! caselle.empty())
    {
        const auto y = (float) caselle.front()->getBounds().getCentreY();
        g.setColour (Colori::testoSoft);
        g.drawLine (0.0f, y, (float) getWidth(), y, 2.0f);
    }
}

void PluginDistorsioneAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    auto catena = area.removeFromTop (48);
    area.removeFromTop (14);

    const int spazio = 14;
    const int numero = (int) caselle.size();
    const int larghezza = (catena.getWidth() - spazio * (numero - 1)) / numero;

    for (auto& c : caselle)
    {
        c->setBounds (catena.removeFromLeft (larghezza));
        catena.removeFromLeft (spazio);
    }

    for (auto& p : pannelli)
        p->setBounds (area);
}

void PluginDistorsioneAudioProcessorEditor::Casella::paintButton (juce::Graphics& g, bool mouseSopra, bool)
{
    const auto area = getLocalBounds().toFloat().reduced (1.0f);
    const bool scelta = getToggleState();

    g.setColour (scelta || mouseSopra ? Colori::griglia : Colori::pannello);
    g.fillRoundedRectangle (area, 6.0f);
    g.setColour (scelta ? Colori::uscita : Colori::griglia);
    g.drawRoundedRectangle (area, 6.0f, scelta ? 2.0f : 1.0f);

    const auto spia = juce::Rectangle<float> (8.0f, 8.0f).withCentre ({ area.getX() + 16.0f, area.getCentreY() });
    g.setColour (Colori::uscita);
    if (acceso) g.fillEllipse (spia);
    else        g.drawEllipse (spia, 1.5f);

    g.setColour (acceso ? Colori::testo : Colori::testoSoft);
    g.setFont (juce::FontOptions (15.0f));
    g.drawText (getName(), area.withTrimmedLeft (28.0f).withTrimmedRight (6.0f), juce::Justification::centredLeft);
}

#pragma once
#include <JuceHeader.h>

// Colori e aspetto comuni a tutto il plugin: per cambiare look basta modificare questo file.
namespace Colori
{
    const juce::Colour sfondo    { 0xff1b1f23 };
    const juce::Colour pannello  { 0xff252a30 };
    const juce::Colour grafico   { 0xff15181b };
    const juce::Colour griglia   { 0xff323941 };
    const juce::Colour testo     { 0xffe8e6e1 };
    const juce::Colour testoSoft { 0xffa3abb3 };
    const juce::Colour ingresso  { 0xff7fb8d1 };   // sempre il segnale PRIMA dell'effetto
    const juce::Colour uscita    { 0xfff2a541 };   // sempre il segnale DOPO l'effetto
}

class Stile : public juce::LookAndFeel_V4
{
public:
    Stile()
    {
        setColour (juce::Slider::textBoxTextColourId,       Colori::testo);
        setColour (juce::Slider::textBoxOutlineColourId,    juce::Colours::transparentBlack);
        setColour (juce::Label::textColourId,               Colori::testoSoft);
        setColour (juce::ToggleButton::textColourId,        Colori::testo);
        setColour (juce::ToggleButton::tickColourId,        Colori::uscita);
        setColour (juce::ToggleButton::tickDisabledColourId, Colori::testoSoft);
        setColour (juce::ComboBox::backgroundColourId,      Colori::grafico);
        setColour (juce::ComboBox::outlineColourId,         Colori::griglia);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float posizione,
                           float angoloInizio, float angoloFine, juce::Slider& slider) override
    {
        const auto  area   = juce::Rectangle<int> (x, y, w, h).toFloat();
        const auto  centro = area.getCentre();
        const float raggio = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f - 5.0f;
        const float angolo = angoloInizio + posizione * (angoloFine - angoloInizio);
        const bool  premuto = slider.isMouseButtonDown();

        const juce::PathStrokeType tratto (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        juce::Path sfondoArco, arco;
        sfondoArco.addCentredArc (centro.x, centro.y, raggio, raggio, 0.0f, angoloInizio, angoloFine, true);
        g.setColour (Colori::griglia);
        g.strokePath (sfondoArco, tratto);

        arco.addCentredArc (centro.x, centro.y, raggio, raggio, 0.0f, angoloInizio, angolo, true);
        g.setColour (Colori::uscita);
        g.strokePath (arco, tratto);

        const float corpo = raggio - 8.0f;
        g.setColour (premuto ? Colori::griglia.brighter (0.25f) : Colori::griglia);
        g.fillEllipse (juce::Rectangle<float> (corpo * 2.0f, corpo * 2.0f).withCentre (centro));

        g.setColour (Colori::testo);
        g.drawLine ({ centro.getPointOnCircumference (corpo * 0.45f, angolo),
                      centro.getPointOnCircumference (corpo - 2.0f, angolo) }, 3.0f);
    }
};

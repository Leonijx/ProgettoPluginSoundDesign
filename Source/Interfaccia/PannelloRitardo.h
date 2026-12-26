#pragma once
#include "PannelloEffetto.h"
#include "../Effetti/Ritardo.h"

/*  Pannello dell'effetto Delay.
    I parametri con ID che inizia per "delay_" compaiono qui da soli come manopole.
    Per il grafico, prendere PannelloCompressore.h come esempio e scrivere qui
    aggiorna() e disegnaGrafico().
*/
class PannelloRitardo : public PannelloEffetto
{
public:
    PannelloRitardo (APVTS& s, Ritardo& effetto)
        : PannelloEffetto (s, "Delay", "delay")
    {
        juce::ignoreUnused (effetto);
    }
};

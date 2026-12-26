#pragma once
#include "PannelloEffetto.h"
#include "../Effetti/GuadagnoIngresso.h"

/*  Pannello dell'effetto Input Gain.
    I parametri con ID che inizia per "gain_" compaiono qui da soli come manopole.
    Per il grafico, prendere PannelloCompressore.h come esempio e scrivere qui
    aggiorna() e disegnaGrafico().
*/
class PannelloGuadagnoIngresso : public PannelloEffetto
{
public:
    PannelloGuadagnoIngresso (APVTS& s, GuadagnoIngresso& effetto)
        : PannelloEffetto (s, "Input Gain", "gain")
    {
        juce::ignoreUnused (effetto);
    }
};

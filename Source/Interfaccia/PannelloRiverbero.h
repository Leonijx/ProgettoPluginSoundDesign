#pragma once
#include "PannelloEffetto.h"
#include "../Effetti/Riverbero.h"

/*  Pannello dell'effetto Riverbero.
    I parametri con ID che inizia per "riv_" compaiono qui da soli come manopole.
    Per il grafico, prendere PannelloCompressore.h come esempio e scrivere qui
    aggiorna() e disegnaGrafico().
*/
class PannelloRiverbero : public PannelloEffetto
{
public:
    PannelloRiverbero (APVTS& s, Riverbero& effetto)
        : PannelloEffetto (s, "Riverbero", "riv")
    {
        juce::ignoreUnused (effetto);
    }
};

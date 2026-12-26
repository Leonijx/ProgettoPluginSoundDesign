#pragma once
#include "PannelloEffetto.h"
#include "../Effetti/Equalizzatore.h"

/*  Pannello dell'effetto Equalizzazione.
    I parametri con ID che inizia per "eq_" compaiono qui da soli come manopole.
    Per il grafico, prendere PannelloCompressore.h come esempio e scrivere qui
    aggiorna() e disegnaGrafico().
*/
class PannelloEqualizzatore : public PannelloEffetto
{
public:
    PannelloEqualizzatore (APVTS& s, Equalizzatore& effetto)
        : PannelloEffetto (s, "Equalizzazione", "eq")
    {
        juce::ignoreUnused (effetto);
    }
};

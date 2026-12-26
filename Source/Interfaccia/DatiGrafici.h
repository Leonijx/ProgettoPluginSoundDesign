#pragma once
#include <JuceHeader.h>

/*  Passaggio di dati dall'audio alla grafica.
    L'audio gira in un thread che non deve mai aspettare: per questo qui non ci sono
    blocchi (mutex), solo variabili atomiche.
*/

// Conserva il valore piu' alto registrato dall'ultima lettura.
class Misuratore
{
public:
    explicit Misuratore (float valoreMinimo) : minimo (valoreMinimo), valore (valoreMinimo) {}

    void registra (float nuovo)      // chiamata dall'audio
    {
        if (nuovo > valore.load())
            valore.store (nuovo);
    }

    float leggi()                    // chiamata dalla grafica
    {
        return valore.exchange (minimo);
    }

private:
    const float minimo;
    std::atomic<float> valore;
};

// Cattura un breve tratto di segnale prima e dopo un effetto, come un oscilloscopio.
class Oscilloscopio
{
public:
    static constexpr int lunghezza = 512;
    using Traccia = std::array<float, (size_t) lunghezza>;

    void registra (float prima, float dopo)      // chiamata dall'audio
    {
        // La grafica non ha ancora letto la cattura precedente: non sovrascriverla
        if (pronta.load (std::memory_order_acquire))
            return;

        if (posizione == 0)
        {
            // Trigger: si parte quando il segnale sale attraverso lo zero, cosi' il disegno
            // resta fermo. Se non succede (silenzio) si parte comunque dopo un po'.
            const bool sale = precedente <= 0.0f && prima > 0.0f;
            precedente = prima;

            if (! sale && ++attesa < 2048)
                return;

            attesa = 0;
        }

        ingresso[(size_t) posizione] = prima;
        uscita[(size_t) posizione]   = dopo;

        if (++posizione == lunghezza)
        {
            posizione = 0;
            precedente = prima;
            pronta.store (true, std::memory_order_release);
        }
    }

    bool leggi (Traccia& prima, Traccia& dopo)   // chiamata dalla grafica
    {
        if (! pronta.load (std::memory_order_acquire))
            return false;

        prima = ingresso;
        dopo  = uscita;
        pronta.store (false, std::memory_order_release);
        return true;
    }

private:
    Traccia ingresso {}, uscita {};
    int posizione = 0, attesa = 0;
    float precedente = 0.0f;
    std::atomic<bool> pronta { false };
};

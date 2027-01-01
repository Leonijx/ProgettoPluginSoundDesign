#pragma once
#include <JuceHeader.h>
#include <array>
#include <cmath>
#include <complex>

/*  EQUALIZZAZIONE
    Quattro filtri in serie, ognuno regolabile in modo indipendente (slide 28: "un collegamento in
    serie di filtri shelving e di picco"):

        ingresso ---> [ passa-alto ] ---> [ shelf bassi ] ---> [ picco medi ] ---> [ shelf alti ] ---> uscita

    Ogni filtro e' una sezione del secondo ordine nella forma canonica (slide 7):

        xh(n) = x(n) - a1*xh(n-1) - a2*xh(n-2)
        y(n)  = b0*xh(n) + b1*xh(n-1) + b2*xh(n-2)          H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2)

    Cosa cambia da un filtro all'altro sono solo i cinque coefficienti. Tutti dipendono da
        K  = tan(pi*fc/fs)           (slide 8, fc = frequenza di taglio, fs = frequenza di campionamento)
        V0 = 10^(G/20)               (G = guadagno in dB: lo stesso passaggio dB -> lineare dell'Input Gain)

    - Passa-alto: 2 poli, Q = 1/sqrt(2), la risposta piu' piatta possibile (slide 9). Taglia 12 dB per ottava.
    - Shelving bassi e alti: tabella 2.3 della slide 26 (secondo ordine, quattro casi: boost/cut per bassi/alti).
    - Picco: H(z) = 1 + H0/2 * [1 - A2(z)] con H0 = V0 - 1 (slide 27). A2 e' un passa-tutto del secondo ordine:
          A2(z) = (-c + d(1-c) z^-1 + z^-2) / (1 + d(1-c) z^-1 - c z^-2)
      d = -cos(2*pi*fc/fs) sceglie la frequenza centrale, c la larghezza di banda fb = fc/Q (slide 9):
          boost: c = (tan(pi*fb/fs) - 1) / (tan(pi*fb/fs) + 1)       cut: c = (tan(pi*fb/fs) - V0) / (tan(pi*fb/fs) + V0)
      Sviluppando il conto si ottiene direttamente la forma canonica:
          b0 = 1 + H0/2 (1+c)   b1 = d(1-c)   b2 = -c - H0/2 (1+c)   a1 = d(1-c)   a2 = -c

    A guadagno 0 dB tutti i filtri diventano trasparenti (b = a). Il passa-alto al minimo (20 Hz) e' escluso,
    cosi' con le manopole nella posizione iniziale il suono non cambia.

    Per non sentire fruscii quando si muove una manopola, i parametri inseguono il valore scelto in 30 ms
    e i coefficienti si ricalcolano ogni 32 campioni mentre si muovono. Da spento l'effetto sfuma
    verso il segnale originale in 30 ms (niente click).
*/
class Equalizzatore
{
public:
    using APVTS = juce::AudioProcessorValueTreeState;

    // Intervalli delle manopole (usati sia dai parametri sia dal calcolo)
    static constexpr float minPassaAlto = 20.0f,    maxPassaAlto = 500.0f;
    static constexpr float minBassi     = 40.0f,    maxBassi     = 500.0f;
    static constexpr float minMedi      = 100.0f,   maxMedi      = 10000.0f;
    static constexpr float minAlti      = 2000.0f,  maxAlti      = 16000.0f;
    static constexpr float minQ         = 0.3f,     maxQ         = 10.0f;
    static constexpr float maxGuadagnoDb = 12.0f;   // slide 30: i comandi di un equalizzatore variano di circa 12 dB

    // Cinque coefficienti di una sezione (doppia precisione: con frequenze basse i poli sono vicinissimi a z = 1)
    struct Coefficienti { double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0; };

    // Le otto manopole
    struct Impostazioni
    {
        float passaAltoHz = minPassaAlto;
        float bassiHz = 120.0f, bassiDb = 0.0f;
        float mediHz = 1000.0f, mediDb = 0.0f, mediQ = 1.0f;
        float altiHz = 6000.0f, altiDb = 0.0f;
    };

    explicit Equalizzatore (APVTS& stato)
        : attivo     (stato.getRawParameterValue ("eq_attivo")),
          passaAlto  (stato.getRawParameterValue ("eq_passaalto")),
          bassiHz    (stato.getRawParameterValue ("eq_bassi_freq")),
          bassiDb    (stato.getRawParameterValue ("eq_bassi_guadagno")),
          mediHz     (stato.getRawParameterValue ("eq_medi_freq")),
          mediDb     (stato.getRawParameterValue ("eq_medi_guadagno")),
          mediQ      (stato.getRawParameterValue ("eq_medi_q")),
          altiHz     (stato.getRawParameterValue ("eq_alti_freq")),
          altiDb     (stato.getRawParameterValue ("eq_alti_guadagno"))
    {
    }

    static void aggiungiParametri (APVTS::ParameterLayout& layout)
    {
        using Intervallo = juce::NormalisableRange<float>;
        using Float      = juce::AudioParameterFloat;
        using ID         = juce::ParameterID;

        // Frequenze e Q: scala logaritmica (centro della manopola = valore indicato)
        auto logaritmico = [] (float minimo, float massimo, float centro, float passo)
        {
            Intervallo r (minimo, massimo, passo);
            r.setSkewForCentre (centro);
            return r;
        };

        layout.add (std::make_unique<juce::AudioParameterBool> (ID { "eq_attivo", 1 }, "EQ Attivo", true));
        layout.add (std::make_unique<Float> (ID { "eq_passaalto",       1 }, "EQ Passa-alto (Hz)", logaritmico (minPassaAlto, maxPassaAlto, 80.0f, 1.0f), minPassaAlto));
        layout.add (std::make_unique<Float> (ID { "eq_bassi_freq",      1 }, "EQ Bassi (Hz)",      logaritmico (minBassi, maxBassi, 140.0f, 1.0f), 120.0f));
        layout.add (std::make_unique<Float> (ID { "eq_bassi_guadagno",  1 }, "EQ Bassi (dB)",      Intervallo (-maxGuadagnoDb, maxGuadagnoDb, 0.1f), 0.0f));
        layout.add (std::make_unique<Float> (ID { "eq_medi_freq",       1 }, "EQ Medi (Hz)",       logaritmico (minMedi, maxMedi, 1000.0f, 1.0f), 1000.0f));
        layout.add (std::make_unique<Float> (ID { "eq_medi_guadagno",   1 }, "EQ Medi (dB)",       Intervallo (-maxGuadagnoDb, maxGuadagnoDb, 0.1f), 0.0f));
        layout.add (std::make_unique<Float> (ID { "eq_medi_q",          1 }, "EQ Medi Q",          logaritmico (minQ, maxQ, 1.2f, 0.01f), 1.0f));
        layout.add (std::make_unique<Float> (ID { "eq_alti_freq",       1 }, "EQ Alti (Hz)",       logaritmico (minAlti, maxAlti, 6000.0f, 1.0f), 6000.0f));
        layout.add (std::make_unique<Float> (ID { "eq_alti_guadagno",   1 }, "EQ Alti (dB)",       Intervallo (-maxGuadagnoDb, maxGuadagnoDb, 0.1f), 0.0f));
    }

    // ------------------------------------------------------------------------------------------
    // Formule dei filtri. Sono pubbliche e statiche: le usa l'audio e le usa anche il grafico,
    // cosi' la curva disegnata e' esattamente quella che si sente.
    // ------------------------------------------------------------------------------------------

    // Passa-alto del secondo ordine, Q = 1/sqrt(2)
    static Coefficienti calcolaPassaAlto (double fc, double fs)
    {
        const double K = std::tan (juce::MathConstants<double>::pi * limita (fc, fs) / fs);
        const double r2 = std::sqrt (2.0);
        const double d = 1.0 + r2 * K + K * K;

        Coefficienti c;
        c.b0 = 1.0 / d;
        c.b1 = -2.0 / d;
        c.b2 = 1.0 / d;
        c.a1 = 2.0 * (K * K - 1.0) / d;
        c.a2 = (1.0 - r2 * K + K * K) / d;
        return c;
    }

    // Shelving dei bassi: tabella 2.3 (slide 26), righe "LF boost" e "LF cut"
    static Coefficienti calcolaShelfBassi (double fc, double guadagnoDb, double fs)
    {
        const double K = std::tan (juce::MathConstants<double>::pi * limita (fc, fs) / fs);
        const double V0 = std::pow (10.0, guadagnoDb / 20.0);
        const double r2 = std::sqrt (2.0), r2V = std::sqrt (2.0 * V0);
        const double K2 = K * K;

        Coefficienti c;
        if (guadagnoDb >= 0.0)
        {
            const double d = 1.0 + r2 * K + K2;
            c.b0 = (1.0 + r2V * K + V0 * K2) / d;
            c.b1 = 2.0 * (V0 * K2 - 1.0) / d;
            c.b2 = (1.0 - r2V * K + V0 * K2) / d;
            c.a1 = 2.0 * (K2 - 1.0) / d;
            c.a2 = (1.0 - r2 * K + K2) / d;
        }
        else
        {
            const double d = V0 + r2V * K + K2;
            c.b0 = V0 * (1.0 + r2 * K + K2) / d;
            c.b1 = 2.0 * V0 * (K2 - 1.0) / d;
            c.b2 = V0 * (1.0 - r2 * K + K2) / d;
            c.a1 = 2.0 * (K2 - V0) / d;
            c.a2 = (V0 - r2V * K + K2) / d;
        }
        return c;
    }

    // Shelving degli alti: tabella 2.3 (slide 26), righe "HF boost" e "HF cut"
    static Coefficienti calcolaShelfAlti (double fc, double guadagnoDb, double fs)
    {
        const double K = std::tan (juce::MathConstants<double>::pi * limita (fc, fs) / fs);
        const double V0 = std::pow (10.0, guadagnoDb / 20.0);
        const double r2 = std::sqrt (2.0), r2V = std::sqrt (2.0 * V0);
        const double K2 = K * K;

        Coefficienti c;
        if (guadagnoDb >= 0.0)
        {
            const double d = 1.0 + r2 * K + K2;
            c.b0 = (V0 + r2V * K + K2) / d;
            c.b1 = 2.0 * (K2 - V0) / d;
            c.b2 = (V0 - r2V * K + K2) / d;
            c.a1 = 2.0 * (K2 - 1.0) / d;
            c.a2 = (1.0 - r2 * K + K2) / d;
        }
        else
        {
            const double d = 1.0 + r2V * K + V0 * K2;
            c.b0 = V0 * (1.0 + r2 * K + K2) / d;
            c.b1 = 2.0 * V0 * (K2 - 1.0) / d;
            c.b2 = V0 * (1.0 - r2 * K + K2) / d;
            c.a1 = 2.0 * (V0 * K2 - 1.0) / d;
            c.a2 = (1.0 - r2V * K + V0 * K2) / d;
        }
        return c;
    }

    // Filtro di picco del secondo ordine (slide 27)
    static Coefficienti calcolaPicco (double fc, double guadagnoDb, double q, double fs)
    {
        const double pi = juce::MathConstants<double>::pi;
        const double V0 = std::pow (10.0, guadagnoDb / 20.0);
        const double H0 = V0 - 1.0;
        const double t  = std::tan (pi * limita (fc / q, fs) / fs);        // larghezza di banda fb = fc / Q
        const double c  = guadagnoDb >= 0.0 ? (t - 1.0) / (t + 1.0)         // boost
                                            : (t - V0) / (t + V0);          // cut
        const double d  = -std::cos (2.0 * pi * limita (fc, fs) / fs);      // frequenza centrale
        const double alfa = d * (1.0 - c);

        Coefficienti k;
        k.b0 = 1.0 + 0.5 * H0 * (1.0 + c);
        k.b1 = alfa;
        k.b2 = -c - 0.5 * H0 * (1.0 + c);
        k.a1 = alfa;
        k.a2 = -c;
        return k;
    }

    // I quattro filtri in serie, nell'ordine della catena
    static std::array<Coefficienti, 4> calcolaCoefficienti (const Impostazioni& s, double fs)
    {
        std::array<Coefficienti, 4> k;
        k[0] = s.passaAltoHz > minPassaAlto + 0.01f ? calcolaPassaAlto (s.passaAltoHz, fs) : Coefficienti {};
        k[1] = calcolaShelfBassi (s.bassiHz, s.bassiDb, fs);
        k[2] = calcolaPicco (s.mediHz, s.mediDb, s.mediQ, fs);
        k[3] = calcolaShelfAlti (s.altiHz, s.altiDb, fs);
        return k;
    }

    // |H(f)| in dB di una sezione: si valuta H(z) sulla circonferenza unitaria, z = e^(j 2 pi f / fs)
    static double moduloDb (const Coefficienti& c, double f, double fs)
    {
        const double w = 2.0 * juce::MathConstants<double>::pi * f / fs;
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const auto num = c.b0 + c.b1 * z1 + c.b2 * z2;
        const auto den = 1.0 + c.a1 * z1 + c.a2 * z2;
        return 20.0 * std::log10 (std::max (std::abs (num / den), 1.0e-9));
    }

    // ------------------------------------------------------------------------------------------

    void prepara (const juce::dsp::ProcessSpec& spec)
    {
        frequenzaCampionamento.store (spec.sampleRate);

        for (auto* v : { &sPassaAlto, &sBassiHz, &sMediHz, &sAltiHz })
            v->reset (spec.sampleRate, 0.03);
        sMediQ.reset (spec.sampleRate, 0.03);
        for (auto* v : { &sBassiDb, &sMediDb, &sAltiDb, &sMix })
            v->reset (spec.sampleRate, 0.03);

        const auto s = leggiParametri();
        sPassaAlto.setCurrentAndTargetValue (s.passaAltoHz);
        sBassiHz.setCurrentAndTargetValue (s.bassiHz);   sBassiDb.setCurrentAndTargetValue (s.bassiDb);
        sMediHz.setCurrentAndTargetValue (s.mediHz);     sMediDb.setCurrentAndTargetValue (s.mediDb);   sMediQ.setCurrentAndTargetValue (s.mediQ);
        sAltiHz.setCurrentAndTargetValue (s.altiHz);     sAltiDb.setCurrentAndTargetValue (s.altiDb);
        sMix.setCurrentAndTargetValue (attivo->load() > 0.5f ? 1.0f : 0.0f);

        for (auto& sezione : sezioni)
            sezione.azzera();

        ricalcolaCoefficienti();
    }

    void processa (juce::AudioBuffer<float>& buffer)
    {
        const auto s = leggiParametri();
        sPassaAlto.setTargetValue (s.passaAltoHz);
        sBassiHz.setTargetValue (s.bassiHz);   sBassiDb.setTargetValue (s.bassiDb);
        sMediHz.setTargetValue (s.mediHz);     sMediDb.setTargetValue (s.mediDb);   sMediQ.setTargetValue (s.mediQ);
        sAltiHz.setTargetValue (s.altiHz);     sAltiDb.setTargetValue (s.altiDb);
        sMix.setTargetValue (attivo->load() > 0.5f ? 1.0f : 0.0f);

        const int numCampioni = buffer.getNumSamples();
        const int numCanali   = juce::jmin (buffer.getNumChannels(), maxCanali);

        for (int inizio = 0; inizio < numCampioni; inizio += passo)
        {
            const int n = juce::jmin (passo, numCampioni - inizio);

            // Mentre una manopola si muove, i parametri avanzano e i coefficienti si ricalcolano
            if (inMovimento())
            {
                for (auto* v : { &sPassaAlto, &sBassiHz, &sMediHz, &sAltiHz }) v->skip (n);
                sMediQ.skip (n);
                for (auto* v : { &sBassiDb, &sMediDb, &sAltiDb }) v->skip (n);
                ricalcolaCoefficienti();
            }

            std::array<float, passo> mix;
            for (int i = 0; i < n; ++i)
                mix[(size_t) i] = sMix.getNextValue();

            for (int c = 0; c < numCanali; ++c)
            {
                float* dati = buffer.getWritePointer (c) + inizio;

                for (int i = 0; i < n; ++i)
                {
                    const double x = dati[i];
                    double y = x;

                    for (auto& sezione : sezioni)
                        y = sezione.processa (c, y);

                    // Da spento mix = 0: il segnale filtrato non si sente, ma i filtri restano "caldi"
                    dati[i] = (float) (x + (double) mix[(size_t) i] * (y - x));
                }
            }
        }
    }

    double getFrequenzaCampionamento() const   { return frequenzaCampionamento.load(); }

private:
    static constexpr int maxCanali = 2;
    static constexpr int passo     = 32;

    // Frequenze troppo vicine a fs/2 farebbero esplodere tan(): le teniamo sotto 0,45 fs
    static double limita (double f, double fs)   { return juce::jlimit (10.0, 0.45 * fs, f); }

    // Una sezione del secondo ordine in forma canonica (slide 7), con lo stato di ogni canale
    struct Sezione
    {
        Coefficienti k;
        std::array<double, maxCanali> xh1 {}, xh2 {};

        void azzera()   { xh1.fill (0.0); xh2.fill (0.0); }

        double processa (int canale, double x) noexcept
        {
            const auto c = (size_t) canale;
            const double xh = x - k.a1 * xh1[c] - k.a2 * xh2[c];
            const double y  = k.b0 * xh + k.b1 * xh1[c] + k.b2 * xh2[c];
            xh2[c] = xh1[c];
            xh1[c] = xh;
            return y;
        }
    };

    Impostazioni leggiParametri() const
    {
        Impostazioni s;
        s.passaAltoHz = passaAlto->load();
        s.bassiHz = bassiHz->load();  s.bassiDb = bassiDb->load();
        s.mediHz  = mediHz->load();   s.mediDb  = mediDb->load();   s.mediQ = mediQ->load();
        s.altiHz  = altiHz->load();   s.altiDb  = altiDb->load();
        return s;
    }

    bool inMovimento() const
    {
        return sPassaAlto.isSmoothing() || sBassiHz.isSmoothing() || sBassiDb.isSmoothing()
            || sMediHz.isSmoothing() || sMediDb.isSmoothing() || sMediQ.isSmoothing()
            || sAltiHz.isSmoothing() || sAltiDb.isSmoothing();
    }

    void ricalcolaCoefficienti()
    {
        Impostazioni s;
        s.passaAltoHz = sPassaAlto.getCurrentValue();
        s.bassiHz = sBassiHz.getCurrentValue();  s.bassiDb = sBassiDb.getCurrentValue();
        s.mediHz  = sMediHz.getCurrentValue();   s.mediDb  = sMediDb.getCurrentValue();   s.mediQ = sMediQ.getCurrentValue();
        s.altiHz  = sAltiHz.getCurrentValue();   s.altiDb  = sAltiDb.getCurrentValue();

        const auto k = calcolaCoefficienti (s, frequenzaCampionamento.load());
        for (size_t i = 0; i < sezioni.size(); ++i)
            sezioni[i].k = k[i];
    }

    std::atomic<float>* attivo;
    std::atomic<float>* passaAlto;
    std::atomic<float>* bassiHz;
    std::atomic<float>* bassiDb;
    std::atomic<float>* mediHz;
    std::atomic<float>* mediDb;
    std::atomic<float>* mediQ;
    std::atomic<float>* altiHz;
    std::atomic<float>* altiDb;

    using Moltiplicativo = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>;
    using Lineare        = juce::SmoothedValue<float>;
    Moltiplicativo sPassaAlto { minPassaAlto }, sBassiHz { 120.0f }, sMediHz { 1000.0f }, sMediQ { 1.0f }, sAltiHz { 6000.0f };
    Lineare        sBassiDb { 0.0f }, sMediDb { 0.0f }, sAltiDb { 0.0f }, sMix { 1.0f };

    std::array<Sezione, 4> sezioni;
    std::atomic<double> frequenzaCampionamento { 48000.0 };
};

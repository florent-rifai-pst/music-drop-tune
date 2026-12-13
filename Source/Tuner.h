// Tuner.h — détecteur de hauteur monophonique (YIN), sans dépendance JUCE.
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>

class Tuner
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        decim = std::max (1, (int) std::lround (sr / 12000.0));
        fs = sr / decim;
        tauMin = (int) (fs / 700.0);          // ~700 Hz max
        tauMax = (int) (fs / 55.0) + 1;       // ~55 Hz min (La grave)
        win = 512;
        ring.assign (1024, 0.f);
        d.assign ((size_t) tauMax + 2, 0.f);
        reset();
    }

    void reset() { std::fill (ring.begin(), ring.end(), 0.f); wpos = 0; acc = 0; accN = 0; sinceRun = 0; heldHz = 0; sinceGood = 1 << 30; }

    // Pousse des échantillons mono ; renvoie la fréquence détectée (Hz) ou 0 si rien de fiable.
    float process (const float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            acc += x[i];
            if (++accN == decim)
            {
                ring[(size_t) (wpos++ & 1023)] = (float) (acc / decim);
                acc = 0; accN = 0;
                if (++sinceRun >= 480) { sinceRun = 0; analyse(); } // ~40 ms
            }
        }
        sinceGood += n;
        return (sinceGood < (int) (0.35 * sr)) ? heldHz : 0.f;
    }

private:
    void analyse()
    {
        const int N = win;
        auto s = [this] (int back) { return ring[(size_t) ((wpos - 1 - back) & 1023)]; }; // back=0 : plus récent
        double energy = 0; for (int j = 0; j < N; ++j) energy += (double) s (j) * s (j);
        if (std::sqrt (energy / N) < 0.004) return; // trop faible

        // YIN : différence, moyenne cumulée normalisée
        d[0] = 1.f; double run = 0;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double sum = 0;
            for (int j = 0; j < N; ++j) { const double df = (double) s (j) - s (j + tau); sum += df * df; }
            run += sum;
            d[(size_t) tau] = (float) (run > 0 ? sum * tau / run : 1.0);
        }
        int best = -1;
        for (int tau = std::max (2, tauMin); tau < tauMax; ++tau)
            if (d[(size_t) tau] < 0.15f)
            {
                while (tau + 1 < tauMax && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0) return;
        // interpolation parabolique
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const double den = a - 2 * b + c;
        const double tauF = best + (std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
        const float hz = (float) (fs / tauF);
        // lissage léger (médian-ish) : on ignore un saut d'octave isolé
        heldHz = (heldHz > 0 && sinceGood < (int) (0.2 * sr)) ? 0.6f * heldHz + 0.4f * hz : hz;
        sinceGood = 0;
    }

    double sr = 48000, fs = 12000;
    int decim = 4, tauMin = 17, tauMax = 220, win = 512;
    std::vector<float> ring, d;
    long long wpos = 0;
    double acc = 0; int accN = 0, sinceRun = 0, sinceGood = 1 << 30;
    float heldHz = 0;
};

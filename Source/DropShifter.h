// DropShifter.h — pitch-shifter temporel polyphonique, faible latence, sans dépendance JUCE.
//
// Principe : ligne à retard à lecture variable (effet Doppler) -> la hauteur obtenue est
// EXACTEMENT le rapport 2^(demi-tons/12), sans estimation de fréquence (donc polyphonique).
// Deux grains en recouvrement (fenêtre sin², somme = 1). A chaque nouveau grain, le point de
// lecture est choisi par corrélation (type WSOLA) sur l'HISTORIQUE déjà joué, afin que la
// jonction soit en phase pour les signaux périodiques (cordes graves comprises).
#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

class DropShifter
{
public:
    // grainMs : taille de grain (25 = réactif, 60 = plus lisse sur les accords)
    void prepare (double sampleRate, int numChannels, double grainMs)
    {
        sr = sampleRate;
        nch = std::max (1, std::min (numChannels, 2));
        const double k = sr / 48000.0;
        searchRange = (int) std::lround (700 * k);     // ±14.6 ms : couvre la période d'un Mi grave (12 ms)
        corrLen     = (int) std::lround (768 * k);     // ~16 ms d'historique comparé
        bufSize = 1; while (bufSize < (int) (sr * 1.5)) bufSize <<= 1;
        mask = bufSize - 1;
        for (auto& b : buf) b.assign ((size_t) bufSize, 0.f);
        setGrainMs (grainMs);
        reset();
    }

    void setGrainMs (double ms)
    {
        hop = std::max (256, (int) std::lround (ms * 0.001 * sr * 0.5));
        grain = 2 * hop;
    }

    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
        writeIdx = 0; hopCounter = 0; nextVoice = 0;
        for (auto& v : voices) v = {};
        ratio = ratioTarget;
    }

    // semitones : fractionnaire autorisé (réglage fin en demi-tons /100)
    void setSemitones (double semitones) { ratioTarget = std::pow (2.0, semitones / 12.0); }

    // Retard moyen (échantillons) pour la compensation de latence de l'hôte
    int getLatencySamples() const
    {
        const double r = ratioTarget;
        return (int) std::lround (nominalDelay (r) + (1.0 - r) * hop);
    }

    // Traitement en place. channels[c] : pointeurs des canaux (nch canaux)
    void process (float* const* channels, int numSamples)
    {
        const double rateSlew = 1.0 - std::exp (-1.0 / (0.01 * sr)); // lissage du changement de hauteur ~10 ms
        for (int i = 0; i < numSamples; ++i)
        {
            ratio += (ratioTarget - ratio) * rateSlew;

            for (int c = 0; c < nch; ++c) buf[c][(size_t) (writeIdx & mask)] = channels[c][i];
            const int64_t newest = writeIdx; // indice du dernier échantillon écrit
            ++writeIdx;

            if (hopCounter <= 0) { startGrain (newest); hopCounter = hop; }
            --hopCounter;

            float out[2] = { 0.f, 0.f };
            for (auto& v : voices)
            {
                if (! v.active) continue;
                const double w = std::sin (pi * (double) v.age / (double) grain);
                const float win = (float) (w * w);
                const double pos = (double) newest - v.delay;
                const int64_t ip = (int64_t) std::floor (pos);
                const float fr = (float) (pos - (double) ip);
                for (int c = 0; c < nch; ++c)
                    out[c] += win * hermite (c, ip, fr);

                v.delay += 1.0 - ratio;
                v.delay = std::max (v.delay, (double) margin);
                v.delay = std::min (v.delay, (double) (bufSize - 8));
                if (++v.age >= grain) v.active = false;
            }
            for (int c = 0; c < nch; ++c) channels[c][i] = out[c];
        }
    }

private:
    struct Voice { bool active = false; double delay = 0; int age = 0; };

    static constexpr int margin = 4; // sécurité d'interpolation (causalité)
    static constexpr double pi = 3.14159265358979323846; // M_PI absent sous MSVC

    double nominalDelay (double r) const
    {
        return margin + searchRange + std::max (0.0, r - 1.0) * grain;
    }

    inline float hermite (int c, int64_t ip, float f) const
    {
        const float* b = buf[c].data();
        const float y0 = b[(ip - 1) & mask], y1 = b[ip & mask], y2 = b[(ip + 1) & mask], y3 = b[(ip + 2) & mask];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    inline float mono (int64_t idx) const
    {
        float s = buf[0][idx & mask];
        if (nch > 1) s += buf[1][idx & mask];
        return s;
    }

    void startGrain (int64_t newest)
    {
        const double D0 = nominalDelay (ratio);
        double d0 = D0;

        // Voix précédente encore audible ? -> on aligne le nouveau grain sur son historique
        const Voice* prev = nullptr;
        for (auto& v : voices) if (v.active) prev = &v;

        if (prev != nullptr && newest > (int64_t) (corrLen + 2 * searchRange + 64))
        {
            const int64_t refEnd = newest - (int64_t) std::llround (prev->delay);
            const int stride = 2;
            double Ea = 0; for (int j = 0; j < corrLen; j += stride) { const float a = mono (refEnd - j); Ea += (double) a * a; }
            if (Ea > 1e-9)
            {
                double bestScore = -1e30; int bestLag = 0;
                const int lo = (int) std::lround (D0) - searchRange, hi = (int) std::lround (D0) + searchRange;
                for (int lag = std::max (lo, margin); lag <= hi; ++lag)
                {
                    const int64_t candEnd = newest - lag;
                    double num = 0, Eb = 0;
                    for (int j = 0; j < corrLen; j += stride)
                    {
                        const float b = mono (candEnd - j);
                        num += (double) mono (refEnd - j) * b;
                        Eb  += (double) b * b;
                    }
                    const double score = num / std::sqrt (Eb * 1.0 + 1e-9)
                                         - 1e-4 * std::abs (lag - D0) / searchRange * std::sqrt (Ea); // léger rappel vers le centre
                    if (score > bestScore) { bestScore = score; bestLag = lag; }
                }
                d0 = bestLag;
            }
        }

        Voice& v = voices[nextVoice];
        v.active = true; v.age = 0; v.delay = d0;
        nextVoice ^= 1;
    }

    double sr = 48000;
    int nch = 2, bufSize = 0, mask = 0, searchRange = 700, corrLen = 768, hop = 960, grain = 1920;
    std::vector<float> buf[2];
    int64_t writeIdx = 0;
    int hopCounter = 0, nextVoice = 0;
    Voice voices[2];
    double ratio = 1.0, ratioTarget = 1.0;
};

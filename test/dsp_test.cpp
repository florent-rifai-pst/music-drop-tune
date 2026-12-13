// Test hors JUCE du moteur : justesse (cents), niveau, latence, discontinuités.
#include "../Source/DropShifter.h"
#include <cstdio>
#include <complex>
static double measure(const std::vector<float>& x, int start, int L, double sr, double target) {
    double best = 0, bf = 0;
    for (double q = target - 4; q <= target + 4; q += 0.02) { std::complex<double> a = 0;
        for (int n = 0; n < L; n++) { double w = 0.5 - 0.5*std::cos(2*M_PI*n/L); a += w*x[start+n]*std::polar(1.0, -2*M_PI*q*n/sr); }
        if (std::abs(a) > best) { best = std::abs(a); bf = q; } }
    return bf;
}
int main() {
    const double sr = 48000; const int N = (int)(sr * 3), B = 256;
    struct Case { const char* name; std::vector<double> notes; };
    std::vector<Case> cases = { {"Mi grave seul (E2)", {82.41}}, {"Power chord E2+B2+E3", {82.41, 123.47, 164.81}}, {"Accord ouvert E2 B2 E3 G#3 B3 E4", {82.41,123.47,164.81,207.65,246.94,329.63}} };
    for (auto& cs : cases) {
        std::vector<float> in(N);
        for (int i = 0; i < N; i++) { double s = 0; for (double f : cs.notes) for (int h = 1; h <= 8; h++) s += std::sin(2*M_PI*f*h*i/sr + f) / (h * cs.notes.size());
            in[i] = (float)(0.6 * s); }
        std::printf("== %s\n", cs.name);
        for (double grainMs : {25.0, 40.0, 60.0}) for (double semis : {-2.0, -5.0, -7.0, 5.0}) {
            DropShifter sh; sh.prepare(sr, 1, grainMs); sh.setSemitones(semis); sh.reset();
            std::vector<float> out = in; for (int p = 0; p + B <= N; p += B) { float* ch = out.data() + p; sh.process(&ch, B); }
            double ratio = std::pow(2, semis/12), maxErr = 0;
            // erreur max sur les harmoniques 1..4 de chaque note (en cents)
            for (double f : cs.notes) for (int h = 1; h <= 4; h++) { double t = f*h*ratio; if (t < 40) continue;
                double bf = measure(out, (int)(1.5*sr), (int)sr, sr, t); maxErr = std::max(maxErr, std::abs(1200*std::log2(bf/t))); }
            double ein=0,eout=0,maxjump=0; for (int i=(int)(1.5*sr); i<(int)(2.5*sr); i++){ ein+=in[i]*in[i]; eout+=out[i]*out[i]; maxjump=std::max(maxjump,(double)std::abs(out[i]-out[i-1])); }
            std::printf("grain %2.0f ms  %+3.0f st  latence %5.1f ms  erreur max %5.2f cents  niveau %+.1f dB  saut max %.3f\n", grainMs, semis, 1000.0*sh.getLatencySamples()/sr, maxErr, 10*std::log10(eout/ein), maxjump);
        }
    }
}

#include "../Source/Tuner.h"
#include <cstdio>
int main() {
    const double sr = 48000; Tuner t;
    struct N { const char* n; double f; }; N notes[] = {{"E2",82.41},{"A2",110.0},{"D3",146.83},{"G3",196.0},{"B3",246.94},{"E4",329.63},{"E2 -20c",82.41*std::pow(2,-20/1200.0)},{"E4 +30c",329.63*std::pow(2,30/1200.0)}};
    for (int mode = 0; mode < 2; mode++) for (auto& nt : notes) {
        t.prepare(sr); std::vector<float> x((int)(sr*1.0)); float hz = 0;
        for (int i = 0; i < (int)x.size(); i++) { double s = 0; for (int h = (mode?2:1); h <= 8; h++) s += std::sin(2*M_PI*nt.f*h*i/sr)/h * std::exp(-i/(0.5*sr)); x[i] = (float)(0.3*s); }
        for (size_t p = 0; p + 256 <= x.size(); p += 256) hz = t.process(x.data()+p, 256);
        std::printf("%s%-8s attendu %7.2f Hz -> %7.2f Hz (%+.1f cents)\n", mode?"[sans fondamentale] ":"", nt.n, nt.f, hz, hz>0?1200*std::log2(hz/nt.f):0.0);
    }
    // silence
    t.prepare(sr); std::vector<float> z(48000, 0.f); float hz = 1; for (size_t p=0;p+256<=z.size();p+=256) hz=t.process(z.data()+p,256); std::printf("silence -> %.1f Hz\n", hz);
}

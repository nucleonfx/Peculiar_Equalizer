// Tests of the sound engine, without JUCE.
#include <chrono>
#include <complex>
#include <cstdio>
#include <vector>
#include "../Source/dsp/Engine.h"
#include "reference.h"
using namespace plug;
static int bad = 0, count = 0;
static void check (bool ok, const char* what, double got)
{
    ++count;
    bad += !ok;
    std::printf ("%s %-58s %.4g\n", ok ? "ok  " : "FAIL", what, got);
}
static std::vector<float> sine (double f, double fs, double amp, int n)
{
    std::vector<float> x ((size_t)n);
    for (int i = 0; i < n; ++i)
        x[(size_t)i] = (float)(amp * std::sin (2 * kPi * f * i / fs));
    return x;
}
static double levelAt (const std::vector<float>& x, double f, double fs, int from)
{ // Hann window
    std::complex<double> s;
    double sum = 0;
    const int n = (int)x.size() - from;
    for (int i = 0; i < n; ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (2 * kPi * i / n);
        s += h * x[(size_t)(from + i)] * std::polar (1.0, -2 * kPi * f * i / fs);
        sum += h;
    }
    return 2 * std::abs (s) / sum;
}
static void run (Engine& e, std::vector<float>& x)
{
    float* p[] = { x.data() };
    e.process (p, 1, (int)x.size());
}
static double dB (double v)
{
    return 20 * std::log10 (std::max (v, 1e-12));
}

int main()
{
    check (Circuit().complete(), "parts list complete", 1);
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        double worst = 0, where = 0;
        for (const auto& r : kReference)
        {
            if (r.hz > 10000 && fs < 50000)
                continue;
            ParamValues v;
            v[pLevel] = r.level, v[pPresence] = r.presence, v[pLow] = r.low, v[pMid] = r.mid, v[pHigh] = r.high;
            v[pMidFreq] = r.midF, v[pHighFreq] = r.highF;
            Engine e;
            e.setParams (v);
            e.prepare (fs);
            auto x = sine (r.hz, fs, 0.01, (int)(fs * 0.6));
            run (e, x);
            const double off = dB (levelAt (x, r.hz, fs, (int)(fs * 0.3)) / 0.01) - r.dB;
            if (std::abs (off) > std::abs (worst))
                worst = off, where = r.hz;
        }
        char t[96];
        std::snprintf (t, sizeof t, "reference at %.0f, largest error in dB (at %.0f Hz)", fs, where);
        check (std::abs (worst) < 0.2, t, worst);
    }
    const double fs = 48000;
    { // clean up to the end of the swing, and no further
        ParamValues v;
        v[pLevel] = 1;
        Engine e;
        e.setParams (v);
        e.prepare (fs);
        auto top = [&] (double amp)
        {
            auto x = sine (200, fs, amp, 48000);
            run (e, x);
            double most = 0;
            for (int i = 24000; i < 48000; ++i)
                most = std::max (most, (double)std::abs (x[(size_t)i]));
            return most;
        };
        const double clean = top (0.1), limited = top (1.0);
        check (std::abs (clean - 0.1 * 7.667) < 0.02, "Level at +18 dB, below the limit", clean);
        check (limited > 3.9 && limited < 5.6, "and driven far over it", limited);
    }
    { // everything up, very loud, all frequencies moving: stays finite and comes back to rest
        ParamValues v;
        Engine e;
        e.setParams (v);
        e.prepare (fs);
        double top = 0;
        unsigned seed = 1;
        for (int b = 0; b < 3000; ++b)
        {
            for (auto id : { pPresence, pLow, pMid, pHigh, pLevel, pMidFreq, pHighFreq })
            {
                seed = seed * 1664525u + 1013904223u;
                v[id] = kParams[id].lo + (kParams[id].hi - kParams[id].lo) * ((seed >> 8) & 1023) / 1023.0;
            }
            e.setParams (v);
            std::vector<float> x (64);
            for (auto& s : x)
            {
                seed = seed * 1664525u + 1013904223u;
                s = (float)((double)(seed >> 8) / 8388608.0 - 1.0) * 3.0f;
            }
            run (e, x);
            for (float s : x)
                top = std::isfinite (s) ? std::max (top, (double)std::abs (s)) : 1e9;
        }
        check (top < 8, "random knobs and loud noise, highest output", top);
        std::vector<float> quiet (96000);
        run (e, quiet);
        check (std::abs (quiet.back()) < 1e-3, "and rest after two seconds of silence", quiet.back());
    }
    { // unrelated tones when clipping
        ParamValues v;
        v[pLevel] = 1;
        Engine e;
        e.setParams (v);
        e.prepare (fs);
        const double f = 5003;
        auto x = sine (f, fs, 1.16, 96000); // 7 dB over the limit
        run (e, x);
        const double main = levelAt (x, f, fs, 48000);
        double worst = 0;
        for (int k = 5; k < 40; k += 2)
        {
            double a = std::fmod (k * f, fs);
            a = a > fs / 2 ? fs - a : a;
            worst = std::max (worst, levelAt (x, a, fs, 48000));
        }
        check (dB (worst / main) < -40, "loudest alias, 5 kHz driven 7 dB into clipping, dB", dB (worst / main));
    }
    { // stereo: each side by itself, and the same as mono
        ParamValues v;
        v[pMid] = 0.8, v[pLow] = -0.5, v[pLevel] = 0.7;
        auto l = sine (330, fs, 0.4, 20000), r = sine (1234, fs, 0.2, 20000), m = l, n = r;
        Engine a, b, c;
        for (auto* e : { &a, &b, &c })
            e->setParams (v), e->prepare (fs);
        float* p[] = { l.data(), r.data() };
        a.process (p, 2, 20000);
        run (b, m);
        run (c, n);
        check (l == m && r == n, "stereo is two times mono, bit for bit", 1);
    }
    for (double f : { 44100.0, 96000.0, 192000.0 })
    { // bypass
        ParamValues v;
        v[pBypass] = 1, v[pLow] = 1;
        Engine e;
        e.setParams (v);
        e.prepare (f);
        auto x = sine (500, f, 0.5, 5000), y = x;
        run (e, y);
        bool same = true;
        for (int i = 0; i < 5000; ++i)
            same &= y[(size_t)i] == x[(size_t)i];
        check (same, "bypass is the input, bit for bit, at rate", f);
    }
    for (double f : { 44100.0, 48000.0, 96000.0, 192000.0 })
    { // an impulse comes out at once, and its centre of gravity is a few samples later at most
        Engine e;
        e.prepare (f);
        std::vector<float> x (4000);
        x[100] = 0.5f;
        run (e, x);
        auto phase = [&] (double hz)
        {
            std::complex<double> s;
            for (int i = 0; i < 4000; ++i)
                s += (double)x[(size_t)i] * std::polar (1.0, -2 * kPi * hz * (i - 100) / f);
            return std::arg (s);
        };
        const double late = -(phase (2100) - phase (1900)) / (2 * kPi * 200);
        check (std::abs (x[100]) > 1e-5 && late * f < 4, "output in the same sample; delay at 2 kHz in microseconds",
               late * 1e6);
    }
    { // fast knob turn: how rough
        ParamValues v;
        v[pLevel] = -1;
        Engine e;
        e.setParams (v);
        e.prepare (fs);
        auto x = sine (100, fs, 0.05, 24000);
        std::vector<float> a (x.begin(), x.begin() + 12000), b (x.begin() + 12000, x.end());
        run (e, a);
        v[pLevel] = 1;
        e.setParams (v);
        run (e, b);
        double jump = 0;
        for (size_t i = 2; i < b.size(); ++i)
            jump = std::max (jump, (double)std::abs (b[i] - 2 * b[i - 1] + b[i - 2]));
        check (jump < 0.02, "full turn in one step, largest kink", jump);
    }
    for (int moving = 0; moving < 3; ++moving)
    { // speed
        ParamValues v;
        v[pLevel] = 1;
        Engine e;
        e.setParams (v);
        e.prepare (fs);
        const auto t0 = std::chrono::steady_clock::now();
        auto l = sine (330, fs, moving == 2 ? 0.8 : 0.05, 480), r = l;
        const auto l0 = l;
        for (int b = 0; b < 500; ++b)
        {
            if (moving == 1)
                v[pMidFreq] = b % 2, e.setParams (v);
            l = l0, r = l0;
            float* p[] = { l.data(), r.data() };
            e.process (p, 2, 480);
        }
        const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 5 * 100;
        check (t < 60,
               moving == 1 ? "stereo, percent of one core, knob moving"
               : moving    ? "same, clipping hard"
                           : "stereo, percent of one core",
               t);
    }
    std::printf ("%d checks, %d failed\n", count, bad);
    return bad > 0;
}

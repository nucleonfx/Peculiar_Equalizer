// The equalizer circuit, solved as a whole for every sample: 9 op amps with limited output swing. JUCE-free.
//
// Capacitors use the trapezoidal rule: current = g * voltage - memory. That leaves a linear network whose inputs are
// the memories, the signal, and one error voltage per op amp. The error is zero while an op amp is in control of its
// feedback. At the end of its swing the output stays put instead, and the error follows from that.
// Turning a knob changes a few resistors only, so the solved network is corrected for those (Woodbury), not redone.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <utility>
#include <vector>
#include "Params.h"

namespace plug
{

class Circuit
{
public:
    static constexpr int kCaps = 22, kAmps = 9, kIns = kCaps + 1 + kAmps, kOuts = kCaps + kAmps + 1, kPorts = 26;

    struct State
    {
        double memory[kCaps]{};
        int limit[kAmps]{}; // -1, 0, 1: which op amps were at the end of their swing
    };

    Circuit() { build(); }

    void prepare (double rate)
    {
        solveBase (rate);
        setKnobs (ParamValues());
    }

    // Uses the seven knobs of the pedal only
    void setKnobs (const ParamValues& p)
    {
        double g[kPorts];
        int at = 0;
        auto add = [&] (double r) { g[at++] = 1.0 / std::max (r, 1.0); };
        const double x = 0.5 + 0.5 * p[pLevel];
        add (10.0e3 * x);
        add (10.0e3 * (1.0 - x));
        for (auto id : { pPresence, pLow, pHigh, pMid })
        { // 100k with a grounded centre tap: first half cuts, second half boosts
            const double d = std::abs (p[id]), half = 50.0e3;
            const bool boost = p[id] >= 0;
            const double toEnd = 1.0 / std::max (half * (1.0 - d), 1.0);
            g[at++] = boost ? 1.0 / half : 0.0; // cut end to tap
            g[at++] = boost ? 0.0 : 1.0 / half; // tap to boost end
            g[at++] = boost ? 0.0 : toEnd;      // cut end to wiper
            g[at++] = boost ? toEnd : 0.0;      // wiper to boost end
            add (half * d);                     // wiper to tap
        }
        for (auto id : { pHighFreq, pMidFreq })
            for (int k = 0; k < 2; ++k)
                add (freqResistance (p[id]));
        correct (g);
    }

    double tick (State& s, double in, double swing) const
    {
        alignas (32) double y[kOuts]{};
        for (int j = 0; j < kCaps; ++j)
            axpy (y, w[j], s.memory[j]);
        axpy (y, w[kCaps], in);
        double top = 0.0;
        for (int i = 0; i < kAmps; ++i)
            top = std::max (top, std::abs (y[kCaps + i]));
        if (top > swing)
            limit (s, y, swing);
        for (int j = 0; j < kCaps; ++j)
            s.memory[j] = 2.0 * capG[j] * y[j] - s.memory[j];
        return y[kCaps + kAmps];
    }

private:
    struct Two
    {
        int a, b;
        double v;
    };
    struct Amp
    {
        int p, m, o;
    };
    int node (const std::string& n)
    {
        if (n == "0")
            return -1;
        return names.emplace (n, (int)names.size()).first->second;
    }
    void R (const char* a, const char* b, double v) { fixed.push_back ({ node (a), node (b), 1.0 / v }); }
    void C (const char* a, const char* b, double v) { caps.push_back ({ node (a), node (b), v }); }
    void op (const char* p, const char* m, const char* o) { amps.push_back ({ node (p), node (m), node (o) }); }
    void follower (const char* in, const char* out) { followers.push_back ({ node (in), node (out), node (out) }); }
    void port (const char* a, const char* b) { ports.push_back ({ node (a), node (b), 1.0 / 25.0e3 }); }
    void pot (const char* wiper)
    {
        port ("cut", "tap");
        port ("tap", "boost");
        port ("cut", wiper);
        port (wiper, "boost");
        port (wiper, "tap");
    }

    // clang-format off
    void build()
    {
        // input buffer Q1
        R ("in", "1", 10e3);  C ("1", "2", 0.047e-6);  R ("2", "0", 1e6);  follower ("2", "3");      // R7 C1 R3
        // Level, IC1
        C ("3", "4", 10e-6);  R ("4", "0", 1e6);  R ("4", "5", 10e3);                                // C2 R5 R11
        port ("5", "6");  port ("6", "7");                                                           // Level 10k
        R ("6", "8", 1.5e3);  C ("8", "0", 10e-6);  R ("7", "9", 10e3);  op ("5", "7", "9");         // R56 C33 R10
        // first inverting stage, IC5: the bands cut here
        C ("9", "10", 10e-6);  C ("10", "11", 1.2e-9);  R ("11", "cut", 10e3);  R ("10", "cut", 47e3); // C6 C7 R42 R12
        R ("cut", "A", 47e3);  C ("cut", "A", 47e-12);  op ("0", "cut", "A");                        // R41 C21
        // second inverting stage, IC5: the bands boost here
        R ("A", "boost", 47e3);  R ("boost", "B", 47e3);  C ("boost", "B", 47e-12);                  // R43 R46 C25
        C ("boost", "12", 1.2e-9);  R ("12", "B", 10e3);  op ("0", "boost", "B");                    // C26 R47
        C ("tap", "0", 47e-6);                                                                       // C32
        // Presence, Q6
        C ("A", "13", 2.2e-9);  R ("13", "0", 10e3);  follower ("13", "14");                         // C20 R39
        C ("14", "15", 1e-6);  R ("15", "wP", 4.7e3);  pot ("wP");                                   // C22 R44
        // Low, Q5
        R ("A", "16", 18e3);  C ("16", "0", 0.1e-6);  follower ("16", "17");                         // R38 C19
        C ("17", "18", 1e-6);  R ("18", "wL", 4.7e3);  pot ("wL");                                   // C23 R45
        // High (IC1, IC2) and Middle (IC3, IC4): state variable filters
        band ("h", kHighCap, "wH");
        band ("m", kMidCap, "wM");
        for (const char* q : { "h", "m" })
        {
            const std::string n (q);
            port ((n + "1").c_str(), (n + "3").c_str());
            port ((n + "4").c_str(), (n + "5").c_str());
        }
        // output buffer Q9
        C ("B", "19", 1e-6);  R ("19", "0", 1e6);  R ("19", "0", 1e6);  C ("19", "20", 1e-6);        // C27 R49 R51 C29
        R ("20", "0", 100e3);  follower ("20", "21");  C ("21", "out", 10e-6);  R ("out", "0", 100e3); // R52 C30 R54
    }
    void band (const std::string& n, double cap, const char* wiper)
    {
        auto s = [&] (const char* k) { return n + k; };
        R ("A", s ("i").c_str(), 22e3);
        R (s ("i").c_str(), s ("1").c_str(), 22e3);
        R (s ("6").c_str(), s ("i").c_str(), 22e3);
        R (s ("4").c_str(), s ("q").c_str(), 22e3);
        R (s ("q").c_str(), "0", 10e3);
        op (s ("q").c_str(), s ("i").c_str(), s ("1").c_str());
        C (s ("3").c_str(), s ("4").c_str(), cap);
        op ("0", s ("3").c_str(), s ("4").c_str());
        C (s ("5").c_str(), s ("6").c_str(), cap);
        op ("0", s ("5").c_str(), s ("6").c_str());
        C (s ("4").c_str(), s ("7").c_str(), 1e-6);
        R (s ("7").c_str(), wiper, 6.8e3);
        pot (wiper);
    }
    // clang-format on

    void solveBase (double rate)
    {
        const int n = (int)names.size(), m = n + kAmps + (int)followers.size() + 1, cols = m + kIns + kPorts;
        std::vector<std::vector<double>> a ((size_t)m, std::vector<double> ((size_t)cols));
        auto at = [&] (int r, int c) -> double& { return a[(size_t)r][(size_t)c]; };
        auto between = [&] (int p, int q, double g)
        {
            if (p >= 0)
                at (p, p) += g;
            if (q >= 0)
                at (q, q) += g;
            if (p >= 0 && q >= 0)
            {
                at (p, q) -= g;
                at (q, p) -= g;
            }
        };
        for (const auto& r : fixed)
            between (r.a, r.b, r.v);
        for (const auto& r : ports)
            between (r.a, r.b, r.v);
        for (int k = 0; k < (int)caps.size(); ++k)
        {
            const auto& c = caps[(size_t)k];
            capG[k] = 2.0 * rate * c.v;
            between (c.a, c.b, capG[k]);
            if (c.a >= 0)
                at (c.a, m + k) += 1.0;
            if (c.b >= 0)
                at (c.b, m + k) -= 1.0;
        }
        int row = n;
        auto amplifier = [&] (const Amp& u)
        {
            at (u.o, row) += 1.0;
            if (u.p >= 0)
                at (row, u.p) += 1.0;
            if (u.m >= 0)
                at (row, u.m) -= 1.0;
            ++row;
        };
        for (int k = 0; k < kAmps; ++k)
        {
            at (row, m + kCaps + 1 + k) = 1.0;
            amplifier (amps[(size_t)k]);
        }
        for (const auto& f : followers)
            amplifier (f);
        const int in = names.at ("in");
        at (in, row) = 1.0;
        at (row, in) = 1.0;
        at (row, m + kCaps) = 1.0;
        for (int k = 0; k < kPorts; ++k)
        {
            const auto& p = ports[(size_t)k];
            if (p.a >= 0)
                at (p.a, m + kIns + k) += 1.0;
            if (p.b >= 0)
                at (p.b, m + kIns + k) -= 1.0;
        }
        for (int c = 0; c < m; ++c)
        { // Gauss-Jordan with pivoting
            int best = c;
            for (int r = c + 1; r < m; ++r)
                if (std::abs (at (r, c)) > std::abs (at (best, c)))
                    best = r;
            std::swap (a[(size_t)c], a[(size_t)best]);
            const double inv = 1.0 / at (c, c);
            for (int k = c; k < cols; ++k)
                at (c, k) *= inv;
            for (int r = 0; r < m; ++r)
                if (const double f = at (r, c); r != c && f != 0.0)
                    for (int k = c; k < cols; ++k)
                        at (r, k) -= f * at (c, k);
        }
        auto volts = [&] (int p, int q, int col)
        { return (p >= 0 ? at (p, m + col) : 0.0) - (q >= 0 ? at (q, m + col) : 0.0); };
        auto readOut = [&] (double* to, int col)
        {
            for (int k = 0; k < kCaps; ++k)
                to[k] = volts (caps[(size_t)k].a, caps[(size_t)k].b, col);
            for (int k = 0; k < kAmps; ++k)
                to[kCaps + k] = volts (amps[(size_t)k].o, -1, col);
            to[kCaps + kAmps] = volts (names.at ("out"), -1, col);
        };
        for (int j = 0; j < kIns; ++j)
        {
            readOut (w0[j], j);
            for (int k = 0; k < kPorts; ++k)
                portIn[k][j] = volts (ports[(size_t)k].a, ports[(size_t)k].b, j);
        }
        for (int j = 0; j < kPorts; ++j)
        {
            readOut (portOut[j], kIns + j);
            for (int k = 0; k < kPorts; ++k)
                portZ[k][j] = volts (ports[(size_t)k].a, ports[(size_t)k].b, kIns + j);
        }
    }

    // w = w0 - portOut (1 + d portZ)^-1 d portIn, with d the change of each port's conductance
    void correct (const double* g)
    {
        double a[kPorts][kPorts + kIns];
        for (int r = 0; r < kPorts; ++r)
        {
            const double d = g[r] - ports[(size_t)r].v;
            for (int c = 0; c < kPorts; ++c)
                a[r][c] = d * portZ[r][c] + (r == c ? 1.0 : 0.0);
            for (int c = 0; c < kIns; ++c)
                a[r][kPorts + c] = d * portIn[r][c];
        }
        solve<kPorts, kIns> (a, kPorts);
        for (int j = 0; j < kIns; ++j)
        {
            std::memcpy (w[j], w0[j], sizeof w[j]);
            for (int k = 0; k < kPorts; ++k)
                axpy (w[j], portOut[k], -a[k][kPorts + j]);
        }
    }

    // Gaussian elimination with pivoting; the answer replaces the right-hand columns
    template <int N, int Right>
    static void solve (double (&a)[N][N + Right], int n)
    {
        for (int c = 0; c < n; ++c)
        {
            int best = c;
            for (int r = c + 1; r < n; ++r)
                if (std::abs (a[r][c]) > std::abs (a[best][c]))
                    best = r;
            if (best != c)
                std::swap (a[c], a[best]);
            const double inv = 1.0 / a[c][c];
            for (int r = c + 1; r < n; ++r)
                if (const double f = a[r][c] * inv; f != 0.0)
                    for (int k = c; k < N + Right; ++k)
                        a[r][k] -= f * a[c][k];
        }
        for (int c = n - 1; c >= 0; --c)
        {
            const double inv = 1.0 / a[c][c];
            for (int k = N; k < N + Right; ++k)
                a[c][k] *= inv;
            for (int r = 0; r < c; ++r)
                if (const double f = a[r][c]; f != 0.0)
                    for (int k = N; k < N + Right; ++k)
                        a[r][k] -= f * a[c][k];
        }
    }

    // Finds which op amps are at the end of their swing. The set of the previous sample is the first guess.
    void limit (State& s, double* y, double swing) const
    {
        double error[kAmps]{};
        for (int round = 0; round < 24; ++round)
        {
            int id[kAmps], n = 0;
            for (int i = 0; i < kAmps; ++i)
                if (s.limit[i] != 0)
                    id[n++] = i;
            double a[kAmps][kAmps + 1];
            for (int r = 0; r < n; ++r)
            {
                for (int c = 0; c < n; ++c)
                    a[r][c] = w[kCaps + 1 + id[c]][kCaps + id[r]];
                a[r][kAmps] = s.limit[id[r]] * swing - y[kCaps + id[r]];
            }
            solve<kAmps, 1> (a, n);
            std::fill (error, error + kAmps, 0.0);
            for (int r = 0; r < n; ++r)
                error[id[r]] = a[r][kAmps];
            bool settled = true;
            for (int i = 0; i < kAmps; ++i)
            {
                if (s.limit[i] != 0)
                { // the input must still push towards that end
                    if (error[i] * s.limit[i] < 0.0)
                    {
                        s.limit[i] = 0;
                        settled = false;
                    }
                    continue;
                }
                double v = y[kCaps + i];
                for (int r = 0; r < n; ++r)
                    v += w[kCaps + 1 + id[r]][kCaps + i] * error[id[r]];
                if (std::abs (v) > swing * (1.0 + 1.0e-9))
                {
                    s.limit[i] = v > 0 ? 1 : -1;
                    settled = false;
                    if (round > 8)
                        break; // one at a time when they chase each other
                }
            }
            if (settled)
                break;
        }
        for (int i = 0; i < kAmps; ++i)
            if (error[i] != 0.0)
                axpy (y, w[kCaps + 1 + i], error[i]);
    }

    static inline void axpy (double* y, const double* x, double f)
    {
        for (int i = 0; i < kOuts; ++i)
            y[i] += f * x[i];
    }

    std::map<std::string, int> names;
    std::vector<Two> fixed, caps, ports;
    std::vector<Amp> amps, followers;
    double capG[kCaps]{};
    alignas (32) double w0[kIns][kOuts]{}, w[kIns][kOuts]{}, portOut[kPorts][kOuts]{};
    double portIn[kPorts][kIns]{}, portZ[kPorts][kPorts]{};

public:
    bool complete() const
    {
        return (int)caps.size() == kCaps && (int)amps.size() == kAmps && (int)ports.size() == kPorts;
    }
};

} // namespace plug

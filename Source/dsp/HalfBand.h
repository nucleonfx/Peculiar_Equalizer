// Recursive half-band filters for sampling at twice the rate, without a delay line. JUCE-free.
// Two chains of all-pass filters (elliptic design). The level stays exact below the transition; only the phase turns.
#pragma once
#include <array>

namespace plug
{

// Passes 20 kHz at 44.1 kHz and stops 63 dB
struct Steep
{
    static constexpr int size = 6;
    static constexpr double c[size] = { 0.0894860955, 0.3022493436, 0.5343847334,
                                        0.7223017690, 0.8565230949, 0.9553848104 };
};
// For the rates above that, where there is more room: stops 60 dB
struct Gentle
{
    static constexpr int size = 3;
    static constexpr double c[size] = { 0.1086769260, 0.3841835347, 0.7606252698 };
};

template <class Design>
class HalfBand
{
public:
    void up (double x, double& first, double& second)
    {
        first = chain<0> (upState, x);
        second = chain<1> (upState, x);
    }
    double down (double first, double second)
    {
        return 0.5 * (chain<0> (downState, second) + chain<1> (downState, first));
    }

private:
    struct State
    {
        std::array<double, Design::size> x{}, y{};
    };
    template <int Start>
    static double chain (State& s, double v)
    {
        for (int i = Start; i < Design::size; i += 2)
        {
            const auto k = (size_t)i;
            const double out = Design::c[i] * (v - s.y[k]) + s.x[k];
            s.x[k] = v;
            s.y[k] = out;
            v = out;
        }
        return v;
    }
    State upState, downState;
};

} // namespace plug

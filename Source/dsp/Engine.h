// The sound engine: levels, oversampling, knob smoothing and bypass around the circuit. JUCE-free.
// Every channel goes through its own copy of the pedal, so mono stays mono and stereo stays stereo.
// Nothing looks ahead: a sample that goes in counts in the same sample that comes out.
#pragma once
#include <array>
#include <cmath>
#include "Circuit.h"
#include "HalfBand.h"

namespace plug
{

inline constexpr double kVoltsPerFullScale = 2.0; // 0 dBFS = 2 V peak at the jack (estimate, a hot guitar)
// How far the op amps can swing to each side: about 1 V from the rails of an 18 V supply (estimate). The pedal runs on
// 9 V. Below its limit both sound exactly the same; the higher one leaves room for tracks at studio level.
inline constexpr double kSwing = 7.9;

class Engine
{
public:
    static constexpr int kMaxChannels = 2, kStep = 16; // knobs move in steps of 16 samples

    void setParams (const ParamValues& p) { target = p; }

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        factor = rate < 60000.0 ? 4 : rate < 120000.0 ? 2 : 1;
        circuit.prepare (rate * factor);
        now = target;
        circuit.setKnobs (now);
        inGain = gain (pInput);
        outGain = gain (pOutput);
        wet = target[pBypass] > 0.5 ? 0.0 : 1.0;
        for (auto& c : channels)
            c = Channel();
        phase = 0;
    }

    void process (float* const* audio, int numChannels, int length)
    {
        numChannels = std::min (numChannels, kMaxChannels);
        const double knobSmooth = 1.0 - std::exp (-kStep / (0.015 * rate)),
                     smooth = 1.0 - std::exp (-1.0 / (0.01 * rate));
        const double toIn = gain (pInput), toOut = gain (pOutput), toWet = target[pBypass] > 0.5 ? 0.0 : 1.0,
                     fade = 1.0 / (0.008 * rate);
        for (int i = 0; i < length; ++i)
        {
            if (phase == 0)
                moveKnobs (knobSmooth);
            phase = (phase + 1) % kStep;
            inGain += smooth * (toIn - inGain);
            outGain += smooth * (toOut - outGain);
            wet += std::clamp (toWet - wet, -fade, fade);
            for (int c = 0; c < numChannels; ++c)
            {
                auto& ch = channels[(size_t)c];
                const float dry = std::isfinite (audio[c][i]) ? audio[c][i] : 0.0f;
                const double out = run (ch, dry * inGain * kVoltsPerFullScale) * outGain / kVoltsPerFullScale;
                audio[c][i] = wet >= 1.0 ? (float)out : wet <= 0.0 ? dry : (float)(dry + wet * (out - dry));
            }
        }
    }

private:
    struct Channel
    {
        Circuit::State state;
        HalfBand<Steep> steep;   // 44.1 and 48 kHz: to twice the rate
        HalfBand<Gentle> gentle; // from there, or from 88.2 and 96 kHz, to twice that
    };

    double gain (ParamId id) const { return std::pow (10.0, target[id] / 20.0); }

    void moveKnobs (double amount)
    {
        bool moved = false;
        for (auto id : { pPresence, pLow, pMid, pMidFreq, pHigh, pHighFreq, pLevel })
            if (const double d = target[id] - now[id]; d != 0.0)
            {
                now[id] = std::abs (d) < 1.0e-5 ? target[id] : now[id] + amount * d;
                moved = true;
            }
        if (moved)
            circuit.setKnobs (now);
    }

    double run (Channel& c, double x)
    {
        if (factor == 1)
            return circuit.tick (c.state, x, kSwing);
        if (factor == 2)
            return twice (c, x);
        double a, b;
        c.steep.up (x, a, b);
        a = twice (c, a);
        b = twice (c, b);
        return c.steep.down (a, b);
    }
    double twice (Channel& c, double x)
    {
        double a, b;
        c.gentle.up (x, a, b);
        a = circuit.tick (c.state, a, kSwing);
        b = circuit.tick (c.state, b, kSwing);
        return c.gentle.down (a, b);
    }

    double rate = 48000.0, inGain = 1.0, outGain = 1.0, wet = 1.0;
    int factor = 4, phase = 0;
    ParamValues target, now;
    Circuit circuit;
    std::array<Channel, kMaxChannels> channels;
};

} // namespace plug

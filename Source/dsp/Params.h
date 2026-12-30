// The parameter table, and what each control position means in dB or Hz. JUCE-free.
// IDs are permanent once a plugin has shipped. New parameters go at the end with since = 2 or higher.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace plug
{

enum ParamId
{
    pPresence,
    pLow,
    pMid,
    pMidFreq,
    pHigh,
    pHighFreq,
    pLevel,
    pInput,
    pOutput,
    pBypass,
    kNumParams
};
enum class Kind
{
    Gain, // knob position -1..1, flat in the middle
    Freq, // knob position 0..1
    Trim, // dB
    Bool
};
struct ParamDef
{
    ParamId index;
    const char* id;
    const char* name;
    Kind kind;
    double lo, hi, def;
    int since = 1;
};

// clang-format off
inline constexpr ParamDef kParams[kNumParams] = {
    { pPresence, "presence", "Presence",         Kind::Gain,    -1,  1, 0 },
    { pLow,      "low",      "Low",              Kind::Gain,    -1,  1, 0 },
    { pMid,      "mid",      "Middle Level",     Kind::Gain,    -1,  1, 0 },
    { pMidFreq,  "midfreq",  "Middle Frequency", Kind::Freq,     0,  1, 0.5 },
    { pHigh,     "high",     "High Level",       Kind::Gain,    -1,  1, 0 },
    { pHighFreq, "highfreq", "High Frequency",   Kind::Freq,     0,  1, 0.5 },
    { pLevel,    "level",    "Level",            Kind::Gain,    -1,  1, 0 },
    { pInput,    "input",    "Input Trim",       Kind::Trim,   -24, 24, 0 },
    { pOutput,   "output",   "Output Trim",      Kind::Trim,   -24, 24, 0 },
    { pBypass,   "bypass",   "Bypass",           Kind::Bool,     0,  1, 0 },
};
// clang-format on

struct ParamValues
{
    double v[kNumParams];
    ParamValues()
    {
        for (const auto& p : kParams)
            v[p.index] = p.def;
    }
    double& operator[] (ParamId i) { return v[i]; }
    double operator[] (ParamId i) const { return v[i]; }
};

inline constexpr double kPi = 3.14159265358979323846;
inline constexpr double kFreqPot = 50.0e3, kFreqStop = 2.7e3; // the ganged pot and R18, R19, R32, R34
inline constexpr double kMidCap = 33.0e-9, kHighCap = 6.8e-9; // C16, C17 and C8, C10

// "50k-C": reverse logarithmic. Halfway, 15 % of the resistance is left (estimate, usual for this taper).
inline double freqResistance (double turn)
{
    const double base = 32.1;
    return kFreqStop + kFreqPot * (std::pow (base, 1.0 - turn) - 1.0) / (base - 1.0);
}
inline double bandHertz (ParamId id, double turn)
{
    return 1.0 / (2.0 * kPi * freqResistance (turn) * (id == pMidFreq ? kMidCap : kHighCap));
}

// Largest boost or cut of a band at this knob position, from the resistors around its pot
inline double bandDecibels (ParamId id, double turn)
{
    const double d = std::abs (turn), sign = turn < 0 ? -1.0 : 1.0;
    if (id == pLevel)
    {
        const double x = 0.5 + 0.5 * turn, through = 1.5e3 + 10.0e3 * x * (1.0 - x);
        return 20.0 * std::log10 ((1.0 + 10.0e3 * x / through) / (1.0 + 10.0e3 * (1.0 - x) / through));
    }
    const bool shelf = id == pLow || id == pPresence;
    const double source = shelf ? 4.7e3 : 6.8e3;                            // R44, R45 or R9, R48
    const double peak = id == pLow ? 0.72 : id == pPresence ? 0.93 : 1.072; // of the filter itself
    return sign * 20.0 * std::log10 (1.0 + peak * 47.0e3 * d / (source + 50.0e3 * d * (1.0 - d)));
}

inline std::string valueText (ParamId id, double v)
{
    char s[32];
    const auto kind = kParams[id].kind;
    if (kind == Kind::Freq)
    {
        const double hz = bandHertz (id, v);
        if (hz >= 1000.0)
            std::snprintf (s, sizeof s, "%.2f kHz", hz / 1000.0);
        else
            std::snprintf (s, sizeof s, "%.0f Hz", hz);
        return s;
    }
    double db = kind == Kind::Gain ? bandDecibels (id, v) : v;
    if (std::abs (db) < 0.05)
        db = 0.0;
    std::snprintf (s, sizeof s, db > 0 ? "+%.1f dB" : "%.1f dB", db);
    return s;
}

// The knob position for a typed value: the value rises with the position, so halving finds it.
inline double positionFor (ParamId id, double shown)
{
    const auto& d = kParams[id];
    if (d.kind == Kind::Trim)
        return std::clamp (shown, d.lo, d.hi);
    double a = d.lo, b = d.hi;
    for (int i = 0; i < 40; ++i)
    {
        const double m = 0.5 * (a + b);
        ((d.kind == Kind::Freq ? bandHertz (id, m) : bandDecibels (id, m)) < shown ? a : b) = m;
    }
    return 0.5 * (a + b);
}

} // namespace plug

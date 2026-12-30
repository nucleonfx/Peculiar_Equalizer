#!/usr/bin/env python3
"""Writes tests/reference.h: the response of the circuit, calculated separately, by frequency instead of by sample.
python3 tools/reference.py tests/reference.h        (needs NumPy)"""

import sys

import numpy as np


def parallel(a, b):
    return a * b / (a + b)


def solve(f, level=0.5, presence=0.5, low=0.5, high=0.5, middle=0.5, high_track=0.5, middle_track=0.5):
    """Output for 1 V at the input. Pots from 0 to 1. Ideal op amps, transistor buffers with a gain of 1."""
    s = 2j * np.pi * f
    nodes, admittances, amps = {}, [], []

    def n(name):
        return -1 if name == "0" else nodes.setdefault(name, len(nodes))

    def R(a, b, value):
        admittances.append((n(a), n(b), 1 / value))

    def C(a, b, value):
        admittances.append((n(a), n(b), s * value))

    def op(plus, minus, out):
        amps.append((n(plus), n(minus), n(out)))

    def follower(a, out):
        op(a, out, out)

    def pot(wiper, x):  # 100k with a grounded centre tap
        half = 50e3
        if x < 0.5:
            R("cut", wiper, max(half * 2 * x, 1))
            R(wiper, "tap", max(half * (1 - 2 * x), 1))
            R("tap", "boost", half)
        else:
            R("cut", "tap", half)
            R("tap", wiper, max(half * (2 * x - 1), 1))
            R(wiper, "boost", max(half * (2 - 2 * x), 1))

    # Level
    C("in", "a", 10e-6)
    R("a", "0", 1e6)
    R("a", "p", 10e3)
    R("p", "w", max(10e3 * level, 1))
    R("w", "m", max(10e3 * (1 - level), 1))
    R("w", "g", 1.5e3)
    C("g", "0", 10e-6)
    R("m", "o", 10e3)
    op("p", "m", "o")
    # the two inverting stages
    C("o", "c", 10e-6)
    C("c", "x", 1.2e-9)
    R("x", "cut", 10e3)
    R("c", "cut", 47e3)
    R("cut", "A", 47e3)
    C("cut", "A", 47e-12)
    op("0", "cut", "A")
    R("A", "boost", 47e3)
    R("boost", "out", 47e3)
    C("boost", "out", 47e-12)
    C("boost", "y", 1.2e-9)
    R("y", "out", 10e3)
    op("0", "boost", "out")
    C("tap", "0", 47e-6)
    # Presence and Low
    C("A", "pb", 2.2e-9)
    R("pb", "0", 10e3)
    follower("pb", "pe")
    C("pe", "pc", 1e-6)
    R("pc", "pw", 4.7e3)
    pot("pw", presence)
    R("A", "lb", 18e3)
    C("lb", "0", 0.1e-6)
    follower("lb", "le")
    C("le", "lc", 1e-6)
    R("lc", "lw", 4.7e3)
    pot("lw", low)

    def band(t, cap, x, track):
        series = 2.7e3 + 50e3 * (1 - track)
        R("A", t + "i", 22e3)
        R(t + "i", t + "h", 22e3)
        R(t + "l", t + "i", 22e3)
        R(t + "b", t + "q", 22e3)
        R(t + "q", "0", 10e3)
        op(t + "q", t + "i", t + "h")
        R(t + "h", t + "1", series)
        C(t + "1", t + "b", cap)
        op("0", t + "1", t + "b")
        R(t + "b", t + "2", series)
        C(t + "2", t + "l", cap)
        op("0", t + "2", t + "l")
        C(t + "b", t + "c", 1e-6)
        R(t + "c", t + "w", 6.8e3)
        pot(t + "w", x)

    band("H", 6.8e-9, high, high_track)
    band("M", 33e-9, middle, middle_track)

    k = len(nodes)
    size = k + len(amps) + 1
    m, z = np.zeros((size, size), complex), np.zeros(size, complex)
    for a, b, g in admittances:
        if a >= 0:
            m[a, a] += g
        if b >= 0:
            m[b, b] += g
        if a >= 0 and b >= 0:
            m[a, b] -= g
            m[b, a] -= g
    for i, (plus, minus, out) in enumerate(amps):
        m[out, k + i] += 1
        if plus >= 0:
            m[k + i, plus] += 1
        if minus >= 0:
            m[k + i, minus] -= 1
    m[nodes["in"], -1] = m[-1, nodes["in"]] = z[-1] = 1
    gain = np.linalg.solve(m, z)[nodes["out"]]

    # input and output coupling, between buffers
    gain *= 1e6 / (1e6 + 1 / (s * 0.047e-6) + 10e3)
    c = 1 / (s * 1e-6)
    r = parallel(5e5, c + 100e3)
    gain *= r / (r + c) * 100e3 / (100e3 + c)
    return gain * 100e3 / (100e3 + 1 / (s * 10e-6))


def track(turn):
    """Share of the reverse logarithmic pot that is left out of the circuit at this turn"""
    return 1 - (32.1 ** (1 - turn) - 1) / 31.1


def half(position):
    return 0.5 + 0.5 * position


# level, presence, low, middle, middle frequency, high, high frequency, as the plugin counts them
SETTINGS = [
    (0, 0, 0, 0, 0.5, 0, 0.5),
    (1, 0, 0, 0, 0.5, 0, 0.5),
    (-0.6, 0, 0, 0, 0.5, 0, 0.5),
    (0, 1, 0, 0, 0.5, 0, 0.5),
    (0, -1, 0, 0, 0.5, 0, 0.5),
    (0, 0, 1, 0, 0.5, 0, 0.5),
    (0, 0, -1, 0, 0.5, 0, 0.5),
    (0, 0, 0, 1, 0, 0, 0.5),
    (0, 0, 0, -1, 0.5, 0, 0.5),
    (0, 0, 0, 0.5, 1, 0, 0.5),
    (0, 0, 0, 0, 0.5, 1, 0),
    (0, 0, 0, 0, 0.5, -1, 0.5),
    (0, 0, 0, 0, 0.5, 0.7, 1),
    (0.4, 0.5, -0.7, 0.8, 0.3, -0.6, 0.8),
    (-0.3, -0.4, 0.9, -0.9, 0.6, 0.8, 0.4),
]

if __name__ == "__main__":
    with open(sys.argv[1], "w") as out:
        out.write(
            "// Written by tools/reference.py. The response of the circuit, calculated separately.\n#pragma once\n"
        )
        out.write("struct Reference { double level, presence, low, mid, midF, high, highF, hz, dB; };\n")
        out.write("inline constexpr Reference kReference[] = {\n")
        for v in SETTINGS:
            for hz in (60, 95, 200, 475, 1000, 2300, 5000, 8600, 15000):
                g = solve(hz, half(v[0]), half(v[1]), half(v[2]), half(v[5]), half(v[3]), track(v[6]), track(v[4]))
                out.write("    { %s, %d, %.4f },\n" % (", ".join("%g" % x for x in v), hz, 20 * np.log10(abs(g))))
        out.write("};\n")

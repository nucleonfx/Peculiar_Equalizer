// The pedal as a lit surface: shapes with height, one soft light from above, shadows. Calculated once, no picture
// files. Knobs are calculated for the angle they stand at, so the light stays in place while they turn.
#pragma once
#include <juce_graphics/juce_graphics.h>

namespace relief
{

constexpr int kScale = 2; // pixels per window unit
struct Disc
{
    float x, y, r;
};
struct Places
{
    float width, height;
    juce::Rectangle<float> housing, lid, plate, foot, button;
    Disc knobs[4];
};
juce::Image body (const Places&);
juce::Image lamp (float radius, bool on); // a square of 4 radii

struct KnobShape
{
    float radius, foot, top; // foot and top: how far the lower and upper edge are shifted up the window by their height
    float flare;             // how much narrower the upper edge is
    float crater;            // radius of the hole that another knob comes out of, or 0
    float pointerFrom, pointerTo;
    int teeth;
    bool deep; // stands in the crater of another knob: dark towards its foot
};
juce::Image knob (const KnobShape&, float cell, float degrees, bool lit);

} // namespace relief

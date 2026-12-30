#include "Relief.h"
#include <array>
#include <cmath>

namespace relief
{
namespace
{
struct V3
{
    float x = 0, y = 0, z = 0;
};
V3 operator+ (V3 a, V3 b)
{
    return { a.x + b.x, a.y + b.y, a.z + b.z };
}
V3 operator* (V3 a, float f)
{
    return { a.x * f, a.y * f, a.z * f };
}
float dot (V3 a, V3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
V3 unit (V3 a)
{
    return a * (1.0f / std::sqrt (dot (a, a)));
}
float mix (float a, float b, float t)
{
    return a + (b - a) * t;
}
V3 mix (V3 a, V3 b, float t)
{
    return a * (1.0f - t) + b * t;
}
float step (float a, float b, float x)
{
    const float t = juce::jlimit (0.0f, 1.0f, (x - a) / (b - a));
    return t * t * (3.0f - 2.0f * t);
}

float hash (int x, int y)
{
    auto h = (juce::uint32)x * 374761393u + (juce::uint32)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
}
float noise (float x, float y)
{
    const float fx = std::floor (x), fy = std::floor (y);
    const int ix = (int)fx, iy = (int)fy;
    const float tx = step (0, 1, x - fx), ty = step (0, 1, y - fy);
    return mix (mix (hash (ix, iy), hash (ix + 1, iy), tx), mix (hash (ix, iy + 1), hash (ix + 1, iy + 1), tx), ty);
}
// Uneven paint or moulded grain: a small tilt of the surface
void grain (V3& n, float x, float y, float size, float amount)
{
    n.x += amount * (noise (x / size, y / size) - 0.5f);
    n.y += amount * (noise (x / size + 57.0f, y / size + 31.0f) - 0.5f);
}

// Distance to a rounded rectangle, negative inside, and the direction outwards
struct Edge
{
    float d, x, y;
};
Edge rounded (juce::Rectangle<float> r, float corner, float x, float y)
{
    const float cx = r.getCentreX(), cy = r.getCentreY(), sx = x < cx ? -1.0f : 1.0f, sy = y < cy ? -1.0f : 1.0f;
    const float qx = std::abs (x - cx) - r.getWidth() / 2 + corner, qy = std::abs (y - cy) - r.getHeight() / 2 + corner;
    if (qx > 0 && qy > 0)
    {
        const float l = std::sqrt (qx * qx + qy * qy);
        return { l - corner, sx * qx / l, sy * qy / l };
    }
    return qx > qy ? Edge{ qx - corner, sx, 0 } : Edge{ qy - corner, 0, sy };
}
// Surface of a rounded-over edge: w wide, flat further in
V3 bevel (const Edge& e, float w, float steep = 0.92f)
{
    const float t = steep * juce::jlimit (0.0f, 1.0f, 1.0f + e.d / w);
    return { e.x * t, e.y * t, std::sqrt (1.0f - t * t) };
}

// One large soft light above the top of the pedal, a weak one from below left, and light from all round
V3 shade (V3 albedo, V3 normal, float gloss, float sharp, float open)
{
    static const V3 key = unit ({ -0.30f, -0.62f, 0.95f }), fill = unit ({ -0.4f, 0.75f, 0.55f }),
                    half = unit (key + V3{ 0, 0, 1 }), halfFill = unit (fill + V3{ 0, 0, 1 });
    const V3 n = unit (normal);
    const float wrap = (dot (n, key) + 0.25f) / 1.25f;
    const float light = 0.36f + 0.84f * juce::jmax (0.0f, wrap) + 0.13f * juce::jmax (0.0f, dot (n, fill));
    // only what a tilted surface reflects more than a flat one, so that black stays black
    auto extra = [sharp] (float now, float flat)
    { return juce::jmax (0.0f, std::pow (juce::jmax (0.0f, now), sharp) - std::pow (flat, sharp)); };
    const float shine = gloss * (extra (dot (n, half), half.z) + 0.6f * extra (dot (n, halfFill), halfFill.z));
    return (albedo * light + V3{ 1.0f, 0.99f, 0.96f } * shine) * open;
}

juce::uint8 toByte (float v)
{
    return (juce::uint8)juce::jlimit (0.0f, 255.0f, 255.0f * std::pow (juce::jmax (0.0f, v), 1.0f / 2.2f) + 0.5f);
}
juce::Colour colour (V3 c, float alpha)
{
    return juce::Colour (toByte (c.x), toByte (c.y), toByte (c.z), (juce::uint8)juce::roundToInt (255.0f * alpha));
}
template <class F>
juce::Image paint (float width, float height, F&& at)
{
    juce::Image image (juce::Image::ARGB, juce::roundToInt (width * kScale), juce::roundToInt (height * kScale), true,
                       juce::SoftwareImageType());
    juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
    for (int j = 0; j < image.getHeight(); ++j)
        for (int i = 0; i < image.getWidth(); ++i)
            data.setPixelColour (i, j, at (((float)i + 0.5f) / kScale, ((float)j + 0.5f) / kScale));
    return image;
}

const V3 kPaint{ 0.560f, 0.530f, 0.462f }, kPlate{ 0.0125f, 0.0135f, 0.015f }, kRubber{ 0.024f, 0.027f, 0.030f },
    kPlastic{ 0.0085f, 0.0090f, 0.0100f }, kWhite{ 0.74f, 0.72f, 0.66f };

// Very light wear: a few hairline scratches, and paint rubbed thin on the edges
struct Scratch
{
    float x, y, dx, dy, length, bend, depth;
};
std::array<Scratch, 26> scratches (float width, float height)
{
    std::array<Scratch, 26> all;
    for (int i = 0; i < (int)all.size(); ++i)
    {
        auto pick = [i] (int k) { return hash (i * 7 + 3, k * 13 + 5); };
        const float a = juce::MathConstants<float>::twoPi * pick (1), l = 14 + 85 * pick (2) * pick (3);
        all[(size_t)i] = { width * pick (4),           50 + (height - 50) * pick (5), std::cos (a), std::sin (a), l,
                           0.004f * (pick (6) - 0.5f), 0.25f + 0.75f * pick (7) };
    }
    return all;
}
float wornAt (const std::array<Scratch, 26>& all, float x, float y)
{
    float sum = 0;
    for (const auto& s : all)
    {
        const float ax = x - s.x, ay = y - s.y, along = ax * s.dx + ay * s.dy;
        if (along < 0 || along > s.length)
            continue;
        const float off = std::abs (ax * s.dy - ay * s.dx + s.bend * along * along);
        if (off < 0.6f)
            sum += s.depth * (1 - off / 0.6f) * std::sin (juce::MathConstants<float>::pi * along / s.length);
    }
    return juce::jmin (1.0f, sum);
}
} // namespace

juce::Image body (const Places& p)
{
    const auto marks = scratches (p.width, p.height);
    return paint (
        p.width, p.height,
        [&p, &marks] (float x, float y)
        {
            const float worn = wornAt (marks, x, y);
            V3 c{ 0.0100f, 0.0108f, 0.0120f }; // what the pedal lies on
            const auto house = rounded (p.housing, 17, x, y);
            c = c * (1.0f - 0.75f * std::exp (-juce::jmax (0.0f, house.d) / 7.0f));
            const float mottle = 0.965f + 0.07f * noise (x / 38, y / 38), falloff = 1.05f - 0.13f * y / p.height;
            auto painted = [&] (V3 n, float open)
            {
                grain (n, x, y, 1.3f, 0.055f);
                return shade (kPaint * (mottle * falloff * (1.0f - 0.13f * worn)), n, 0.16f, 14, open);
            };
            if (house.d < 0.5f)
            { // housing, darker where the lid begins
                const float gap = p.lid.getY() - y;
                const float open = 1.0f - 0.72f * std::exp (-juce::jmax (0.0f, gap) / 9.0f);
                c = mix (c, painted (bevel (house, 13), open), step (0.5f, -0.5f, house.d));
            }
            const auto plate = rounded (p.plate, 9, x, y);
            if (plate.d < 6 && y < p.lid.getY())
            {
                const float below = rounded (p.plate.translated (0.4f, 1.2f), 9, x, y).d; // it lies on the paint
                c = c * (1.0f - 0.36f * std::exp (-juce::jmax (0.0f, below) / 1.3f));
                if (plate.d < 0.5f)
                {
                    V3 n = bevel (plate, 1.5f, 0.75f);
                    grain (n, x, y, 0.9f, 0.05f);
                    float open = 1.0f;
                    for (const auto& k : p.knobs)
                    { // long soft shadow away from the light, and a dark contact edge
                        const float dx = x - k.x, dy = y - k.y;
                        const float along = juce::jlimit (0.0f, 1.0f, (dx * 7 + dy * 19) / (7.0f * 7 + 19 * 19));
                        const float d = std::hypot (dx - 7 * along, dy - 19 * along) - k.r;
                        open *= 1.0f - (0.86f - 0.46f * along) * step (3 + 11 * along, -4, d);
                        open *= 1.0f - 0.45f * std::exp (-juce::jmax (0.0f, std::hypot (dx, dy) - k.r) / 4.5f);
                    }
                    const float sheen =
                        0.017f * step (430, 40, y + 0.55f * x) + 0.0015f; // the light in the satin print
                    const V3 lit = shade (kPlate + V3{ 0.022f, 0.022f, 0.023f } * worn, n, 0.07f, 6, open) +
                                   V3{ 0.93f, 0.97f, 1.05f } * (sheen * open);
                    c = mix (c, lit, step (0.5f, -0.5f, plate.d));
                }
            }
            const auto lid = rounded (p.lid, 11, x, y);
            if (lid.d < 0.6f)
            {
                float open = 1.0f;
                V3 n = bevel (lid, 6);
                const float down = y - p.lid.getY(); // the front slopes up from the controls, then levels out
                n.y -= 0.95f * step (27, 19, down) * step (0, 5, down);
                open = 1.0f - 0.30f * step (9, 0, down);
                const auto well = rounded (p.foot.expanded (4.5f), 12, x, y);
                if (well.d < 5)
                { // the paint turns down into the well around the rubber
                    const auto turned = bevel (well, 5, 0.75f);
                    if (well.d > 0)
                    {
                        const float t = 0.5f * (1 - well.d / 5);
                        n = unit (n + V3{ -well.x * t, -well.y * t, 0 });
                    }
                    else
                    {
                        n = { -turned.x, -turned.y, turned.z };
                        open = 0.62f - 0.50f * step (0, -4.5f, well.d);
                    }
                }
                c = mix (c, painted (n, open), step (0.6f, -0.4f, lid.d));
            }
            const auto pad = rounded (p.foot, 9, x, y);
            if (pad.d < 0.5f)
            {
                V3 n = bevel (pad, 7);
                float open = 1.0f;
                const auto key = rounded (p.button, 7, x, y); // the switch: a raised block in a narrow groove
                if (key.d < 0)
                    n = bevel (key, 6);
                else if (key.d < 3.5f)
                    open = 0.22f;
                else
                {
                    const float lip = 0.6f * step (6.5f, 3.5f, key.d);
                    n.x -= key.x * lip;
                    n.y -= key.y * lip;
                }
                grain (n, x, y, 0.75f, 0.30f);
                grain (n, x, y, 2.1f, 0.10f);
                const V3 rubber = shade (kRubber * (0.9f + 0.2f * mottle), n, 0.050f, 7, open * falloff);
                c = mix (c, rubber, step (0.5f, -0.5f, pad.d));
            }
            return colour (c, 1.0f);
        });
}

juce::Image lamp (float r, bool on)
{
    return paint (4 * r, 4 * r,
                  [r, on] (float x, float y)
                  {
                      const float dx = x - 2 * r, dy = y - 2 * r, d = std::hypot (dx, dy), ux = dx / (d + 1e-4f),
                                  uy = dy / (d + 1e-4f);
                      const float collar = r * 1.36f;
                      if (d > collar)
                      { // a little of its light on the plate, or the contact shadow
                          const float a =
                              on ? 0.42f * std::pow (juce::jmax (0.0f, 1 - (d - collar) / (0.64f * r)), 2.0f)
                                 : 0.5f * juce::jmax (0.0f, 1 - (d - collar) / (0.4f * r));
                          return colour (on ? V3{ 0.45f, 0.02f, 0.01f } : V3{}, a);
                      }
                      if (d > r)
                      {
                          const float t = 2 * (d - r) / (collar - r) - 1;
                          const V3 c = shade (kPlastic, { ux * t * 0.85f, uy * t * 0.85f, 0.6f }, 0.05f, 9, 1.0f);
                          return colour (c + (on ? V3{ 0.10f * (1 - t), 0.004f, 0.002f } : V3{}),
                                         juce::jlimit (0.0f, 1.0f, (collar - d) * kScale));
                      }
                      const float t = d / r;
                      const V3 n{ ux * t * 0.9f, uy * t * 0.9f, std::sqrt (1 - 0.81f * t * t) };
                      const V3 glass = shade (on ? V3{ 0.62f, 0.022f, 0.012f } : V3{ 0.10f, 0.007f, 0.006f }, n,
                                              on ? 0.30f : 0.16f, 60, 1.0f);
                      const V3 glow = on ? V3{ 0.62f, 0.05f, 0.02f } * (1 - 0.72f * t * t) : V3{};
                      return colour (glass + glow, 1.0f);
                  });
}

juce::Image knob (const KnobShape& k, float cell, float degrees, bool lit)
{
    const float turn = juce::degreesToRadians (degrees), sinT = std::sin (turn), cosT = std::cos (turn);
    const float high = k.top - k.foot, gain = lit ? 1.45f : 1.0f;
    return paint (cell, cell,
                  [&] (float px, float py)
                  {
                      const float dx = px - cell / 2, dy = py - cell / 2;
                      const float outer = k.radius + high + 2;
                      if (std::abs (dx) > outer || std::abs (dy + 0.5f * (k.top + k.foot)) > outer)
                          return juce::Colour();
                      float best = -1e9f;
                      const int steps = juce::jmax (1, (int)std::ceil (high * 3));
                      for (int s = 0; s <= steps; ++s)
                      { // from the top down: the first height at which the knob covers this pixel
                          const float up = k.top - high * (float)s / (float)steps;
                          const float qx = dx, qy = dy + up, r = std::sqrt (qx * qx + qy * qy) + 1e-4f;
                          if (r > k.radius + 1)
                              continue;
                          const float around = (float)k.teeth * (std::atan2 (qx, -qy) - turn);
                          const float tooth = 0.5f - 0.5f * std::cos (around),
                                      wide = k.radius - k.flare * (up - k.foot) / high, edge = wide - 1.25f * tooth;
                          best = juce::jmax (best, edge - r);
                          if (r > edge)
                              continue;
                          // along and across the pointer
                          const float along = qx * sinT - qy * cosT, across = std::abs (qx * cosT + qy * sinT);
                          const bool top = s == 0;
                          V3 n;
                          float open = 1.0f, paintAmount = (top ? 1.0f : 0.0f) * step (1.75f, 1.25f, across) *
                                                           step (k.pointerFrom - 0.5f, k.pointerFrom + 0.3f, along) *
                                                           step (k.pointerTo + 0.5f, k.pointerTo - 0.3f, along);
                          const float ux = qx / r, uy = qy / r, slant = 0.75f * std::sin (around);
                          if (top)
                          {
                              const float round = juce::jlimit (0.0f, 1.0f, (r - (wide - 3.6f)) / 3.2f);
                              const float tilt = 0.20f * r / k.radius + 0.66f * round * round;
                              n = { ux * tilt, uy * tilt, std::sqrt (juce::jmax (0.05f, 1 - tilt * tilt)) };
                              n.x += round * slant * -uy * 0.5f;
                              n.y += round * slant * ux * 0.5f;
                              if (k.crater > 0)
                              { // the rim rounds over inwards, then drops into the hole around the inner knob
                                  const float across01 = juce::jlimit (0.0f, 1.0f, (r - k.crater) / (wide - k.crater));
                                  const float lean = r > k.crater ? -0.62f + 1.40f * across01 : -0.85f;
                                  const float flat = juce::jlimit (-0.88f, 0.88f, lean);
                                  n = { ux * flat, uy * flat, std::sqrt (1 - flat * flat) };
                                  n.x += round * slant * -uy * 0.5f;
                                  n.y += round * slant * ux * 0.5f;
                                  open = r > k.crater ? 1.0f : 0.04f + 0.46f * std::exp ((r - k.crater) / 1.3f);
                              }
                              grain (n, qx * cosT + qy * sinT + 90, along + 90, 0.8f, 0.09f);
                          }
                          else
                          {
                              n = { ux - slant * uy, uy + slant * ux, 0.30f + 0.05f * k.flare };
                              const float up01 = (up - k.foot) / high;
                              open = k.deep ? up01 * up01 * 0.95f + 0.05f : 0.45f + 0.55f * up01;
                          }
                          open *= 1.0f - 0.40f * tooth * (top ? step (wide - 4, wide - 1, r) : 1.0f);
                          V3 c = shade (kPlastic * gain, n, (top ? 0.075f : 0.040f) * gain, top ? 9.0f : 5.0f, open);
                          c = mix (c, shade (kWhite, n, 0.02f, 10, 0.4f + 0.6f * open), paintAmount);
                          return colour (
                              c, juce::jlimit (0.0f, 1.0f, (edge - r) * kScale + (top && qy > 0 ? 1.0f : 0.35f)));
                      }
                      return juce::Colour();
                  });
}

} // namespace relief

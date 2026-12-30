#include "PluginEditor.h"
#include "Relief.h"
#include <BinaryData.h>

using namespace plug;
using Box = juce::Rectangle<float>;
using Spot = juce::Point<float>;

namespace
{
constexpr float kKnobY = 175.0f, kKnobX[4]{ 70.0f, 158.0f, 246.0f, 337.0f };
constexpr float kLampSize = 6.5f, kCell = 104.0f;
constexpr float kRing = 35.0f, kCap = 18.0f, kSingle = 30.0f, kSweep = 150.0f; // degrees to each side
const Box kHousing{ 13, 51, 382, 600 }, kLid{ 9, 291, 390, 600 }, kPlate{ 24, 62, 360, 216 }, kFoot{ 26, 449, 356, 93 },
    kButton{ 109, 465, 190, 61 }, kInfoButton{ 373, 9, 27, 26 };
const Spot kLamp{ 204, 92 };

const juce::Colour kInk{ 0xff23282c }, kDark{ 0xff17191b }, kPrint{ 0xfff0eee8 }, kAccent{ 0xffffb02e };

void put (juce::Graphics& g, const juce::Font& f, const juce::String& s, Box r, juce::Colour c,
          juce::Justification j = juce::Justification::centred)
{
    g.setColour (c);
    g.setFont (f);
    g.drawText (s, r, j, false);
}
float textWidth (const juce::Font& f, const char* s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}
Box around (Spot c, float r)
{
    return Box (2 * r, 2 * r).withCentre (c);
}
Spot onCircle (Spot c, float r, float degrees)
{
    return c.getPointOnCircumference (r, juce::degreesToRadians (degrees));
}
void arrow (juce::Graphics& g, Spot tip, juce::Colour c)
{ // points left, as the signal goes; round ends
    juce::Path p;
    p.startNewSubPath (tip.translated (18, 0));
    p.lineTo (tip.translated (2, 0));
    p.startNewSubPath (tip.translated (7, -5));
    p.quadraticTo (tip.translated (5, -1), tip.translated (2, 0));
    p.quadraticTo (tip.translated (5, 1), tip.translated (7, 5));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (4.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}
// The little sign for "inner knob" or "outer ring"
void sign (juce::Graphics& g, Spot c, bool ring)
{
    g.setColour (kPrint.withAlpha (ring ? 1.0f : 0.45f));
    g.drawEllipse (around (c, 5.0f), ring ? 2.2f : 1.0f);
    g.setColour (kPrint.withAlpha (ring ? 0.45f : 1.0f));
    g.fillEllipse (around (c, ring ? 1.4f : 2.7f));
}
} // namespace

Type::Type()
{
    using namespace BinaryData;
    textFace = juce::Typeface::createSystemTypefaceFor (PanelText_ttf, (size_t)PanelText_ttfSize);
    modelFace = juce::Typeface::createSystemTypefaceFor (PanelModel_ttf, (size_t)PanelModel_ttfSize);
    nameFace = juce::Typeface::createSystemTypefaceFor (PanelName_ttf, (size_t)PanelName_ttfSize);
}

//============================================================================== knob
Knob::Knob (PlugProcessor& p, int param, Shape s)
    : id (param),
      shape (s),
      link (*p.param (param), *this)
{
    setSliderStyle (RotaryVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setTitle (kParams[id].name);
    onValueChange = [this]
    {
        repaint();
        if (auto* parent = getParentComponent())
            parent->repaint();
    };
}
float Knob::radius() const
{
    return shape == ring ? kRing : shape == cap ? kCap : kSingle;
}
bool Knob::hitTest (int x, int y)
{ // the cap reaches up over the ring, towards the top of the window
    const auto c = getLocalBounds().toFloat().getCentre().translated (0, shape == cap ? -4.0f : 0.0f);
    return Spot ((float)x, (float)y).getDistanceFrom (c) <= radius() + (shape == cap ? 2.5f : 1.0f);
}
void Knob::mouseEnter (const juce::MouseEvent&)
{
    if (onTouch)
        onTouch (this);
}
void Knob::mouseExit (const juce::MouseEvent&)
{
    if (onTouch && drag == nullptr)
        onTouch (nullptr);
}
void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (!e.mods.isLeftButtonDown())
        return;
    drag = std::make_unique<ScopedDragNotification> (*this);
    lastY = e.position.y;
    position = valueToProportionOfLength (getValue());
    if (std::abs (position - 0.5) < 1.0e-6)
        position = 0.5;
    held = 0.0;
}
void Knob::mouseDrag (const juce::MouseEvent& e)
{
    if (drag == nullptr)
        return;
    const bool fine = e.mods.isShiftDown();
    double by = (lastY - e.position.y) / (fine ? 2000.0 : 220.0);
    if (hasCentre())
    { // stays at 12 o'clock until the mouse has moved on a little
        const double grip = fine ? 0.003 : 0.03, middle = 0.5;
        if (juce::approximatelyEqual (position, middle))
        {
            held += by;
            by = held > grip ? held - grip : held < -grip ? held + grip : 0.0;
            if (by != 0.0)
                held = 0.0;
        }
        else if ((position - middle) * (position + by - middle) <= 0.0)
        {
            held = position + by - middle;
            by = middle - position;
        }
        position = std::abs (position + by - middle) < 1.0e-9 ? middle : position + by;
    }
    else
        position += by;
    position = juce::jlimit (0.0, 1.0, position);
    lastY = e.position.y;
    setValue (proportionOfLengthToValue (position), juce::sendNotificationSync);
}
bool Knob::hasCentre() const
{
    return id == pPresence || id == pLow || id == pMid || id == pHigh;
}
double Knob::snapValue (double attempted, DragMode)
{ // the mouse wheel stops at 12 o'clock as well
    return hasCentre() && getValue() * attempted < 0.0 ? 0.0 : attempted;
}
void Knob::mouseUp (const juce::MouseEvent& e)
{
    drag = nullptr;
    if (onTouch && !hitTest (e.x, e.y))
        onTouch (nullptr);
}
void Knob::mouseDoubleClick (const juce::MouseEvent&)
{
    const ScopedDragNotification once (*this);
    setValue (kParams[id].def, juce::sendNotificationSync);
}
void Knob::paint (juce::Graphics& g)
{
    // radius, height of the lower and upper edge, flare, crater, pointer from and to, teeth, deep
    static constexpr relief::KnobShape shapes[]{ { kCap, -2.5f, 7.5f, 0.6f, 0.0f, 3.0f, kCap - 4.5f, 28, true },
                                                 { kRing, -2.5f, 3.0f, 3.6f, 23.8f, 23.8f, kRing + 1.0f, 46, false },
                                                 { kSingle, -4.0f, 5.0f, 0.6f, 0.0f, 11.0f, kSingle - 5.0f, 42,
                                                   false } };
    const float turn = kSweep * (2.0f * (float)valueToProportionOfLength (getValue()) - 1.0f);
    const bool lit = isMouseOverOrDragging();
    if (face.isNull() || std::abs (turn - drawnTurn) > 0.05f || lit != drawnLit)
    {
        face = relief::knob (shapes[shape], kCell, turn, lit);
        drawnTurn = turn;
        drawnLit = lit;
    }
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (face, getLocalBounds().toFloat());
}

//============================================================================== bar
Trim::Trim (PlugProcessor& p, int param, const char* l, const Type& t)
    : id (param),
      label (l),
      type (t),
      link (*p.param (param), *this)
{
    setSliderStyle (RotaryVerticalDrag);
    setTextBoxStyle (NoTextBox, true, 0, 0);
    setMouseDragSensitivity (220);
    setTitle (kParams[id].name);
    onValueChange = [this] { repaint(); };
}
void Trim::mouseDoubleClick (const juce::MouseEvent&)
{
    const ScopedDragNotification once (*this);
    setValue (kParams[id].def, juce::sendNotificationSync);
}
void Trim::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (isMouseOverOrDragging() ? 0xff34383c : 0xff292c2f));
    g.fillRoundedRectangle (r, 4);
    r.reduce (8, 0);
    put (g, type.text (14), label, r, juce::Colour (0xffa9adb0), juce::Justification::centredLeft);
    put (g, type.text (15), valueText ((ParamId)id, getValue()), r, kPrint, juce::Justification::centredRight);
}

Toggle::Toggle (PlugProcessor& p, int param,
                std::function<void (juce::Graphics&, juce::Rectangle<float>, bool, bool)> f)
    : juce::Button (kParams[param].name),
      draw (std::move (f)),
      link (*p.param (param), *this)
{
    setClickingTogglesState (true);
}

//============================================================================== pedal
Pedal::Pedal (PlugProcessor& p)
    : proc (p),
      low (p, pLow, Knob::ring),
      presence (p, pPresence, Knob::cap),
      midFreq (p, pMidFreq, Knob::ring),
      mid (p, pMid, Knob::cap),
      highFreq (p, pHighFreq, Knob::ring),
      high (p, pHigh, Knob::cap),
      level (p, pLevel, Knob::single),
      input (p, pInput, "IN", type),
      output (p, pOutput, "OUT", type),
      foot (p, pBypass,
            [] (juce::Graphics& g, Box r, bool, bool over)
            {
                if (over)
                {
                    g.setColour (juce::Colours::white.withAlpha (0.025f));
                    g.fillRoundedRectangle (r, 9);
                }
            })
{
    setOpaque (true);
    Knob* knobs[]{ &low, &presence, &midFreq, &mid, &highFreq, &high, &level };
    for (int i = 0; i < 7; ++i)
    {
        addAndMakeVisible (knobs[i]);
        knobs[i]->setBounds (around ({ kKnobX[i / 2], kKnobY }, kCell / 2).toNearestInt());
        knobs[i]->onTouch = [this] (Knob* k)
        {
            touched = k;
            repaint();
        };
    }
    for (juce::Component* c : { (juce::Component*)&input, (juce::Component*)&output, (juce::Component*)&foot })
        addAndMakeVisible (c);
    addChildComponent (info);
    input.setBounds (8, 9, 177, 26);
    output.setBounds (190, 9, 178, 26);
    foot.setBounds (kFoot.toNearestInt());
    relief::Places places{ (float)width, (float)height, kHousing, kLid, kPlate, kFoot, kButton, {} };
    for (int i = 0; i < 4; ++i)
        places.knobs[i] = { kKnobX[i], kKnobY, i == 3 ? kSingle : kRing };
    surface = relief::body (places);
    lampOn = relief::lamp (kLampSize, true);
    lampOff = relief::lamp (kLampSize, false);
    info.setBounds (0, 0, width, height);
    setSize (width, height);
    startTimerHz (30);
}

void Pedal::drawBody (juce::Graphics& g) const
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (surface, getLocalBounds().toFloat());
    g.drawImage (power ? lampOn : lampOff, around (kLamp, 2 * kLampSize));

    const char* titles[4]{ "/LOW", "MIDDLE", "HIGH", "LEVEL" };
    const char* ends[4][2]{ { "-18", "+18" }, { "100", "1.6k" }, { "500", "8k" }, { "-18", "+18" } };
    const char* parts[4][2]{ { "PRESENCE", "LOW" }, { "LEVEL", "FREQ" }, { "LEVEL", "FREQ" }, { "", "" } };
    for (int i = 0; i < 4; ++i)
    {
        const Spot c{ kKnobX[i], kKnobY };
        put (g, type.text (17), titles[i], Box (100, 20).withCentre ({ c.x, 122 }), kPrint);
        if (i == 0)
            put (g, type.text (17), "PRESENCE", Box (100, 20).withCentre ({ c.x, 107 }), kPrint);
        const float r = i == 3 ? kSingle + 9 : kRing + 7;
        for (int k = 0; k < 11; ++k)
        {
            const float a = kSweep * (float)(k - 5) / 5.0f;
            const bool main = k % 5 == 0;
            g.setColour (kPrint.withAlpha (main ? 1.0f : 0.5f));
            g.fillEllipse (around (onCircle (c, r, a), main ? 2.4f : 1.2f));
        }
        for (int k = 0; k < 2; ++k)
            put (g, type.text (14), juce::String (ends[i][k]).replace ("-", juce::String::fromUTF8 ("\xe2\x88\x92")),
                 Box (36, 16).withCentre ({ c.x + (k == 0 ? -29.0f : 29.0f), 222 }), kPrint);
        if (i < 3)
        { // both lines together stand centred under the knob
            const float gap = 9, dot = 5.5f,
                        wide = juce::jmax (textWidth (type.text (14), parts[i][0]),
                                           textWidth (type.text (14), parts[i][1]));
            const float left = c.x - (2 * dot + gap - dot + wide) / 2;
            for (int k = 0; k < 2; ++k)
            {
                const float y = 241.0f + 17.0f * (float)k;
                sign (g, { left + dot, y }, k == 1);
                put (g, type.text (14), parts[i][k], Box (left + dot + gap, y - 9, wide + 4, 18), kPrint,
                     juce::Justification::centredLeft);
            }
        }
    }

    put (g, type.text (14), "CHECK", Box (60, 16).withCentre ({ kLamp.x, 74 }), kPrint);

    // name
    const juce::Colour ink = kInk.withAlpha (0.94f);
    arrow (g, { 25, 331 }, ink);
    put (g, type.text (18), "OUTPUT", Box (50, 321, 80, 20), ink, juce::Justification::centredLeft);
    put (g, type.text (18), "INPUT", Box (276, 321, 82, 20), ink, juce::Justification::centredRight);
    arrow (g, { 364, 331 }, ink);
    // staggered between the words above, with the model number in the open corner
    put (g, type.name (55), about::kLines[0], Box (48, 342, 320, 52), ink, juce::Justification::centredLeft);
    put (g, type.name (55), about::kLines[1], Box (38, 388, 320.5f, 52), ink, juce::Justification::centredRight);
    put (g, type.model (31), about::kModel, Box (238, 353, 122, 44), ink, juce::Justification::centredRight);
    put (g, type.text (20), "BYPASS", kButton, kPrint.withAlpha (0.92f));
}

void Pedal::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1a1b1d));
    drawBody (g);
    g.setColour (juce::Colour (0xff292c2f));
    g.fillRoundedRectangle (kInfoButton, 4);
    put (g, type.text (16), "i", kInfoButton, kPrint);
}

// The value of the knob under the mouse: above its title, as high as the lamp with its label
void Pedal::paintOverChildren (juce::Graphics& g)
{
    if (touched == nullptr || info.isVisible())
        return;
    const juce::String text (valueText ((ParamId)touched->id, touched->getValue()));
    auto box = Box (42, 29).withCentre ({ (float)touched->getBounds().getCentreX(), 84 });
    g.setColour (kAccent);
    g.fillRoundedRectangle (box, 4);
    box.removeFromTop (1);
    put (g, type.text (18), text.upToFirstOccurrenceOf (" ", false, false), box.removeFromTop (16), kDark);
    put (g, type.text (13), text.fromFirstOccurrenceOf (" ", false, false), box.removeFromTop (11), kDark);
}
void Pedal::mouseUp (const juce::MouseEvent& e)
{
    if (kInfoButton.contains (e.position))
        showInfo (true);
}
void Pedal::touch (int param)
{
    for (auto* k : { &low, &presence, &midFreq, &mid, &highFreq, &high, &level })
        if (k->id == param)
            touched = k;
}
void Pedal::timerCallback()
{
    if (const bool on = !proc.isOn (pBypass); on != power)
    {
        power = on;
        repaint();
    }
}

static Box infoCard()
{
    return Box (0, 0, Pedal::width, Pedal::height).withSizeKeepingCentre (320, 246);
}
static Box infoLink()
{
    return infoCard().withTrimmedBottom (12).removeFromBottom (24);
}
void Pedal::Info::paint (juce::Graphics& g)
{
    using namespace plug::about;
    const juce::Colour soft{ 0xffb9bdc0 };
    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    auto r = infoCard();
    g.setColour (juce::Colour (0xff24272a));
    g.fillRoundedRectangle (r, 6);
    r.removeFromTop (14);
    put (g, type.name (24), kProduct, r.removeFromTop (32), kPrint);
    put (g, type.text (17), kTagline, r.removeFromTop (30), kPrint);
    put (g, type.text (17), kCredit, r.removeFromTop (24), kPrint);
    put (g, type.text (17), kTool, r.removeFromTop (28), kPrint);
    put (g, type.text (15),
         "Version " + juce::String (JucePlugin_VersionString).upToLastOccurrenceOf (".0", false, false) +
             juce::String::fromUTF8 (" \xc2\xb7 \xc2\xa9 ") + kCopyright,
         r.removeFromTop (22), soft);
    put (g, type.text (15), kLicence, r.removeFromTop (20), soft);
    put (g, type.text (15), kNotice, r.removeFromTop (20), soft);
    put (g, type.text (15), "Source code and licence", infoLink(), kAccent);
}
void Pedal::Info::mouseUp (const juce::MouseEvent& e)
{
    if (infoLink().contains (e.position))
        juce::URL (about::kSourceUrl).launchInDefaultBrowser();
    else
        setVisible (false);
}

//============================================================================== window
PlugEditor::PlugEditor (PlugProcessor& p)
    : AudioProcessorEditor (p),
      proc (p),
      pedal (p)
{
    addAndMakeVisible (pedal);
    const float scale = juce::jlimit (0.6f, 2.5f, (float)proc.apvts.state.getProperty ("scale", 1.0f));
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double)Pedal::width / Pedal::height);
    getConstrainer()->setSizeLimits (Pedal::width * 6 / 10, Pedal::height * 6 / 10, Pedal::width * 5 / 2,
                                     Pedal::height * 5 / 2);
    setSize (juce::roundToInt (scale * Pedal::width), juce::roundToInt (scale * Pedal::height));
}
void PlugEditor::resized()
{
    const float s = (float)getWidth() / Pedal::width;
    pedal.setTransform (juce::AffineTransform::scale (s));
    proc.apvts.state.setProperty ("scale", s, nullptr);
}

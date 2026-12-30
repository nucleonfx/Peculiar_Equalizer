// The window: the pedal, and a bar above it with what the pedal doesn't have. Everything is drawn, nothing is a
// picture.
#pragma once
#include <functional>
#include <memory>
#include "PluginProcessor.h"

struct Type
{
    Type();
    juce::Font text (float size) const { return juce::Font (juce::FontOptions (textFace).withHeight (size)); }
    juce::Font name (float size) const { return juce::Font (juce::FontOptions (nameFace).withHeight (size)); }
    juce::Font model (float size) const
    {
        return juce::Font (juce::FontOptions (modelFace).withHeight (size)).withExtraKerningFactor (0.06f);
    }
    juce::Typeface::Ptr textFace, nameFace, modelFace;
};

// One turning part. A concentric pair is two of these on the same centre: the cap lies on top of the ring.
class Knob : public juce::Slider
{
public:
    enum Shape
    {
        cap,   // the small one on top
        ring,  // the wide one below it
        single // a whole knob
    };
    Knob (PlugProcessor&, int param, Shape);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void (Knob*)> onTouch; // with the knob under the mouse, or nullptr
    const int id;

private:
    float radius() const;
    const Shape shape;
    juce::SliderParameterAttachment link;
    std::unique_ptr<ScopedDragNotification> drag;
    double snapValue (double attempted, DragMode) override;
    bool hasCentre() const; // the pots that click at 12 o'clock
    float lastY = 0.0f;
    double position = 0.0, held = 0.0;
    juce::Image face; // for the angle and highlight below
    float drawnTurn = 1.0e9f;
    bool drawnLit = false;
};

// A value in the bar: drag up or down
class Trim : public juce::Slider
{
public:
    Trim (PlugProcessor&, int param, const char* label, const Type&);
    void paint (juce::Graphics&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    const int id;
    const juce::String label;
    const Type& type;
    juce::SliderParameterAttachment link;
};

class Toggle : public juce::Button
{
public:
    Toggle (PlugProcessor&, int param,
            std::function<void (juce::Graphics&, juce::Rectangle<float>, bool on, bool over)>);
    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        draw (g, getLocalBounds().toFloat(), getToggleState(), over);
    }

private:
    std::function<void (juce::Graphics&, juce::Rectangle<float>, bool, bool)> draw;
    juce::ButtonParameterAttachment link;
};

class Pedal : public juce::Component, private juce::Timer
{
public:
    static constexpr int width = 408, height = 556; // the shared size of the pedal series
    explicit Pedal (PlugProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void showInfo (bool on) { info.setVisible (on); }
    void touch (int param); // shows the value of a control, for the pictures in the documents

private:
    void timerCallback() override;
    void drawBody (juce::Graphics&) const;
    PlugProcessor& proc;
    Type type;
    Knob low, presence, midFreq, mid, highFreq, high, level;
    Trim input, output;
    Toggle foot;
    juce::Image surface, lampOn, lampOff;
    Knob* touched = nullptr;
    bool power = true;
    struct Info : juce::Component
    {
        explicit Info (const Type& t)
            : type (t)
        {
        }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        const Type& type;
    } info{ type };
};

class PlugEditor : public juce::AudioProcessorEditor
{
public:
    explicit PlugEditor (PlugProcessor&);
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1a1b1d)); }
    Pedal& getPedal() { return pedal; }

private:
    PlugProcessor& proc;
    Pedal pedal;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlugEditor)
};

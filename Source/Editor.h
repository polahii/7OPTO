#pragma once
#include "Plugin.h"

// Koordinat memakai ukuran gambar asli (1774 x 887).
class SevenOptoEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SevenOptoEditor (SevenOptoProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    using Point = juce::Point<float>;
    void timerCallback() override;
    Point toImage (Point p) const    { return p * (1774.0f / (float) getWidth()); }
    int knobAt (Point) const;
    void setParam (const char* id, float v);
    void showMenu();

    SevenOptoProcessor& proc;
    juce::Image background, inOn, outOff;
    juce::RangedAudioParameter* dragged = nullptr;
    float dragStart = 0.0f, needle = -38.0f;
};

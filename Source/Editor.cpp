#include "Editor.h"
#include <BinaryData.h>

namespace
{
    using R = juce::Rectangle<float>;
    using P = juce::Point<float>;

    struct Knob { const char* id; float x, y; bool big; float from, to; };
    const Knob knobs[] = {
        { "input",  292, 333, true,  -133, 133 }, { "output",    642, 333, true,  -133, 133 },
        { "attack", 278, 665, false, -135, 135 }, { "release",   613, 665, false, -135, 135 },
        { "ratio",  933, 665, false,    0,   0 }, { "threshold", 1281, 665, false, -90, 90 },
    };
    constexpr int numKnobs = 6;
    const float ratioAngles[] = { -50, 0, 50, 96, 135 };   // posisi ke-5 = ALL

    float needleAngle (float db)
    {
        const float d[] = { -40, -20, -10, -7, -5, -3, -1,  0,  1,  3,  4 };
        const float a[] = { -43, -38, -30, -21, -13, -1.4f, 11, 18, 25.5f, 39, 43 };
        if (db <= d[0]) return a[0];
        for (int i = 1; i < 11; ++i)
            if (db <= d[i]) return juce::jmap (db, d[i - 1], d[i], a[i - 1], a[i]);
        return a[10];
    }
}

SevenOptoEditor::SevenOptoEditor (SevenOptoProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    background = juce::ImageCache::getFromMemory (BinaryData::background_png, BinaryData::background_pngSize);
    inOn  = juce::ImageCache::getFromMemory (BinaryData::in_on_png,   BinaryData::in_on_pngSize);
    outOff = juce::ImageCache::getFromMemory (BinaryData::out_off_png, BinaryData::out_off_pngSize);
    setResizable (true, true);
    setResizeLimits (710, 355, 1774, 887);
    getConstrainer()->setFixedAspectRatio (2.0);
    setSize (1064, 532);
    startTimerHz (30);
}

void SevenOptoEditor::timerCallback()
{
    needle += 0.55f * (needleAngle (proc.vuDb.load()) - needle);
    repaint();
}

void SevenOptoEditor::paint (juce::Graphics& g)
{
    g.addTransform (juce::AffineTransform::scale ((float) getWidth() / 1774.0f));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageAt (background, 0, 0);

    for (int i = 0; i < numKnobs; ++i)
    {
        const auto& k = knobs[i];
        const float deg = juce::String (k.id) == "ratio"
            ? ratioAngles[juce::jlimit (0, 4, (int) proc.value ("ratio"))]
            : juce::jmap (proc.apvts.getParameter (k.id)->getValue(), k.from, k.to);
        const float outer = k.big ? 68.0f : 55.0f, length = k.big ? 30.0f : 25.0f;
        juce::Path pointer;
        pointer.addRoundedRectangle (k.x - 3.0f, k.y - outer, 6.0f, length, 3.0f);
        const auto turn = juce::AffineTransform::rotation (juce::degreesToRadians (deg), k.x, k.y);
        g.setColour (juce::Colour (0x99000000));
        g.strokePath (pointer, juce::PathStrokeType (2.5f), turn);
        g.setColour (juce::Colour (0xfffdfaf2));
        g.fillPath (pointer, turn);
    }

    g.setColour (juce::Colour (0xff1a1412));
    g.setFont (juce::Font (juce::FontOptions (19.0f, juce::Font::bold)));
    if ((int) proc.value ("ratio") == 4)
        g.drawText ("ALL", R (975, 722, 60, 24), juce::Justification::centred);

    {   // jarum VU
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (852, 160, 520, 222);
        juce::Path n;
        n.addRectangle (1115.0f, 225.0f, 4.0f, 295.0f);
        g.setColour (juce::Colour (0xff15100c));
        g.fillPath (n, juce::AffineTransform::rotation (juce::degreesToRadians (needle), 1117.0f, 520.0f));
    }

    const int meter = (int) proc.value ("meter");
    if (meter == 0) g.drawImageAt (inOn, 1510, 220);
    if (meter != 1) g.drawImageAt (outOff, 1510, 332);
    if (meter == 2)
    {
        g.setColour (juce::Colour (0xffc01c10));
        g.drawText ("GR", R (1090, 392, 70, 22), juce::Justification::centred);
    }

    if (proc.value ("power") > 0.5f)       // tuas ke atas = ON
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path area;
        area.addRoundedRectangle (R (1532, 620, 90, 84), 30.0f);
        g.reduceClipRegion (area);
        g.addTransform (juce::AffineTransform::verticalFlip (1324.0f));
        g.drawImageAt (background, 0, 0);
    }
    else                                   // gambar asli = OFF, lampu dipadamkan
    {
        g.setColour (juce::Colour (0xd9200806));
        g.fillEllipse (R (30, 30).withCentre ({ 1500, 633 }));
    }
}

int SevenOptoEditor::knobAt (P p) const
{
    for (int i = 0; i < numKnobs; ++i)
        if (p.getDistanceFrom ({ knobs[i].x, knobs[i].y }) < (knobs[i].big ? 95.0f : 80.0f)) return i;
    return -1;
}

void SevenOptoEditor::setParam (const char* id, float v)
{
    auto* p = proc.apvts.getParameter (id);
    p->beginChangeGesture();
    proc.set (id, v);
    p->endChangeGesture();
    repaint();
}

void SevenOptoEditor::showMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Preset");
    for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (100 + i, proc.getProgramName (i));
    m.addSectionHeader ("Opsi");
    m.addItem (1, "Ratio ALL (semua tombol)", true, (int) proc.value ("ratio") == 4);
    m.addItem (2, "Sidechain high-pass 100 Hz", true, proc.value ("schp") > 0.5f);
    m.addItem (3, "Meter: Gain Reduction", true, (int) proc.value ("meter") == 2);
    juce::PopupMenu mix;
    for (int v : { 100, 75, 50, 25 })
        mix.addItem (200 + v, juce::String (v) + "%", true, (int) proc.value ("mix") == v);
    m.addSubMenu ("Mix (parallel)", mix);

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<SevenOptoEditor> (this)] (int id)
        {
            if (safe == nullptr || id <= 0) return;
            auto& e = *safe;
            if (id >= 200)      e.setParam ("mix", (float) (id - 200));
            else if (id >= 100) e.proc.applyPreset (id - 100);
            else if (id == 1)   e.setParam ("ratio", (int) e.proc.value ("ratio") == 4 ? 1.0f : 4.0f);
            else if (id == 2)   e.setParam ("schp", e.proc.value ("schp") > 0.5f ? 0.0f : 1.0f);
            else                e.setParam ("meter", (int) e.proc.value ("meter") == 2 ? 1.0f : 2.0f);
        });
}

void SevenOptoEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = toImage (e.position);
    if (e.mods.isPopupMenu()) { showMenu(); return; }

    if (const int i = knobAt (p); i >= 0)
    {
        dragged = proc.apvts.getParameter (knobs[i].id);
        dragStart = dragged->getValue();
        dragged->beginChangeGesture();
        return;
    }

    if (R (1505, 215, 107, 97).contains (p))       setParam ("meter", 0.0f);
    else if (R (1505, 327, 107, 92).contains (p))  setParam ("meter", 1.0f);
    else if (R (852, 160, 520, 222).contains (p))  setParam ("meter", (int) proc.value ("meter") == 2 ? 1.0f : 2.0f);
    else if (R (1470, 570, 160, 190).contains (p)) setParam ("power", proc.value ("power") > 0.5f ? 0.0f : 1.0f);
    else if (p.y < 105)                            showMenu();
}

void SevenOptoEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (dragged == nullptr) return;
    const float speed = e.mods.isShiftDown() ? 0.001f : 0.006f;
    dragged->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f,
        dragStart - (float) e.getDistanceFromDragStartY() * speed));
    repaint();
}

void SevenOptoEditor::mouseUp (const juce::MouseEvent&)
{
    if (dragged != nullptr) dragged->endChangeGesture();
    dragged = nullptr;
}

void SevenOptoEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = knobAt (toImage (e.position)); i >= 0)
    {
        auto* p = proc.apvts.getParameter (knobs[i].id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

void SevenOptoEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = knobAt (toImage (e.position));
    if (i < 0 || w.deltaY == 0.0f) return;
    auto* p = proc.apvts.getParameter (knobs[i].id);
    const float step = juce::String (knobs[i].id) == "ratio" ? 0.25f : 0.03f;
    p->beginChangeGesture();
    p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, p->getValue() + (w.deltaY > 0 ? step : -step)));
    p->endChangeGesture();
}

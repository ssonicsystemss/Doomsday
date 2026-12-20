#include "PluginEditor.h"
#include "DoomsdayBrand.h"

using namespace juce;
using namespace g4;

G4Editor::G4Editor (G4Processor& p) : AudioProcessorEditor (p), proc (p)
{
    for (auto* b : { &addBtn, &dupBtn, &delBtn }) addAndMakeVisible (*b);
    addBtn.onClick = [this] { selected = proc.laneAdd(); rebuild(); };
    dupBtn.onClick = [this] { if (selected >= 0) selected = proc.laneDuplicate (selected); rebuild(); };
    delBtn.onClick = [this] { if (selected >= 0) proc.laneRemove (selected); selected = -1; rebuild(); };
    setSize (canvasW * 3 / 4, canvasH * 3 / 4);
    rebuild();
    startTimerHz (10);
}
G4Editor::~G4Editor() { stopTimer(); }

void G4Editor::rebuild()
{
    rows = patch::ordered (proc.apvts);
    if (selected >= 0 && ! patch::used (proc.apvts, selected)) selected = -1;
    dupBtn.setEnabled (selected >= 0); delBtn.setEnabled (selected >= 0);
    repaint();
}
void G4Editor::timerCallback()
{
    String sig;
    for (int k : patch::ordered (proc.apvts)) sig << k << patch::name (proc.apvts, k) << ";";
    if (sig != lastSig) { lastSig = sig; rebuild(); }
}

void G4Editor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff111214));
    const float sc = scale();
    doomsday::brand::drawHeaderBadge (g, sc, 0.55f);
    g.addTransform (AffineTransform::scale (sc));
    const float tx = doomsday::brand::headerTextX (sc);
    g.setColour (Colour (0xffe33135)); g.setFont (FontOptions (34.f, Font::bold)); g.drawText ("4", (int) tx, 24, 24, 48, Justification::centredLeft);
    g.setColour (Colour (0xffe6e8eb)); g.drawText ("GE", (int) tx + 21, 24, 80, 48, Justification::centredLeft);
    g.setColour (Colour (0xff6e737b)); g.setFont (FontOptions (15.f)); g.drawText ("v1.0 test build", (int) tx + 96, 24, 200, 48, Justification::centredLeft);
    g.setFont (FontOptions (14.f));
    for (size_t r = 0; r < rows.size(); ++r)
    {
        const int k = rows[r];
        auto b = rowBounds ((int) r);
        g.setColour (k == selected ? Colour (0xff1d1f23) : Colour (0xff17181b)); g.fillRect (b);
        g.setColour (Colour (0xffe6e8eb));
        g.drawText (patch::name (proc.apvts, k), b.reduced (8, 0), Justification::centredLeft);
        const auto& d = def (lane::param (k, lane::Source));
        g.setColour (Colour (0xff8b9098));
        g.drawText (d.choices()[(int) patch::getParam (proc.apvts, lane::param (k, lane::Source))] + "   " + formatValue (def (lane::param (k, lane::Level)), patch::getParam (proc.apvts, lane::param (k, lane::Level))),
                    b.reduced (8, 0), Justification::centredRight);
    }
}
void G4Editor::resized()
{
    const float sc = scale();
    auto put = [sc] (Component& c, int x, int y, int w, int h) { c.setBounds (Rectangle<int> (x, y, w, h).toFloat().transformedBy (AffineTransform::scale (sc)).toNearestInt()); };
    put (addBtn, 24, 160, 140, 32); put (dupBtn, 172, 160, 120, 32); put (delBtn, 300, 160, 110, 32);
}
void G4Editor::mouseDown (const MouseEvent& e)
{
    for (size_t r = 0; r < rows.size(); ++r) if (rowBounds ((int) r).contains ((e.position / scale()).toInt())) { selected = rows[r]; rebuild(); return; }
}

AudioProcessorEditor* G4Processor::createEditor() { return new G4Editor (*this); }

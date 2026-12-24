#include "PluginEditor.h"
#include "DoomsdayBrand.h"

using namespace juce;
using namespace g4;
using namespace g4::ui;

Canvas::Canvas (G4Processor& p)
    : proc (p), view (p), scope (view), lanes (view), dock (view), macros (p), procPanel (view), master (view)
{
    setLookAndFeel (&look);
    setSize (W, H);
    setWantsKeyboardFocus (true);
    for (auto* c : std::initializer_list<Component*> { &scope, &lanes, &dock, &macros, &procPanel, &master, &save, &newKick, &gear }) addAndMakeVisible (c);
    view.selectionChanged = [this] { dock.rebind(); lanes.repaint(); scope.repaint(); if (view.selected >= 0) lanes.ensureVisible (view.selected); };
    view.structureChanged = [this] { structureChanged(); };
    newKick.onClick = [this] { proc.newKick(); structureChanged(); auto r = patch::ordered (proc.apvts); view.select (r.empty() ? -1 : r.front()); };
    save.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Save preset", presets::folder().getChildFile (proc.presetName + presets::ext()), "*" + presets::ext());
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                              [this] (const FileChooser& fc) { if (fc.getResult() != File()) { proc.savePreset (fc.getResult()); repaint(); } });
    };
    gear.onClick = [this] { settingsMenu(); };
    dock.onLoad = [this] (int slot)
    {
        chooser = std::make_unique<FileChooser> ("Load a sample", File(), "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this, slot] (const FileChooser& fc) { if (fc.getResult().existsAsFile()) loadSampleInto (slot, fc.getResult()); });
    };
    view.addLaneMenu = [this] { addLaneMenu(); };
    // a knob's menu made a CONTROL lane / its CTL badge shows that lane in the dock
    Knob::onLanesChanged = [safe = Component::SafePointer<Canvas> (this)] { if (safe != nullptr) safe->structureChanged(); };
    Knob::onShowLane = [safe = Component::SafePointer<Canvas> (this)] (int k) { if (safe != nullptr) { safe->structureChanged(); safe->view.select (k); } };
    view.saveLanePreset = [this] (int slot)
    {
        chooser = std::make_unique<FileChooser> ("Save lane preset", lanepresets::folder().getChildFile (view.name (slot) + lanepresets::ext()), "*" + lanepresets::ext());
        chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                              [this, slot] (const FileChooser& fc) { if (fc.getResult() != File()) lanepresets::save (lanepresets::capture (proc.apvts, slot, proc.samples.get (slot)), fc.getResult()); });
    };
    structureChanged();
    if (! view.rows.empty()) view.select (view.rows.front());
    dock.rebind();
    startTimerHz (30);
}
Canvas::~Canvas() { stopTimer(); setLookAndFeel (nullptr); Knob::onLanesChanged = nullptr; Knob::onShowLane = nullptr; }

void Canvas::resized()
{
    scope.setBounds (16, 68, 1096, 156);
    lanes.setBounds (16, 236, 1096, 398);
    dock.setBounds (16, 646, 1096, H - 26 - 12 - 646);
    macros.setBounds (1124, 68, 316, 206);
    procPanel.setBounds (1124, 286, 316, 186);
    master.setBounds (1124, 484, 316, H - 26 - 12 - 484);
    gear.setBounds (W - 16 - 42, 11, 42, 34);
    newKick.setBounds (gear.getX() - 8 - 132, 11, 132, 34);
    save.setBounds (newKick.getX() - 8 - 92, 11, 92, 34);
}

// ---- the lanes changed (added / removed / renamed / moved / recoloured)
void Canvas::structureChanged()
{
    view.rows = patch::ordered (proc.apvts);
    String s;
    for (int k : view.rows) s << k << ':' << patch::name (proc.apvts, k) << ':' << (int64) patch::colour (proc.apvts, k) << ';';
    sig = s;
    if (view.selected >= 0 && ! patch::used (proc.apvts, view.selected)) view.select (view.rows.empty() ? -1 : view.rows.front());
    lanes.clampScroll();
    dock.rebind();
    repaint();
}

void Canvas::timerCallback()
{
    // the parameters now -> repaint + a new preview when anything moved
    Frame f;
    for (int i = 0; i < P::count; ++i) f.v[(size_t) i] = proc.apvts.getRawParameterValue (def (i).id)->load();
    const auto ordered = patch::ordered (proc.apvts);
    String s2; for (int k : ordered) s2 << k << ':' << patch::name (proc.apvts, k) << ':' << (int64) patch::colour (proc.apvts, k) << ';';
    if (s2 != sig) structureChanged();
    if (lastFrame.size() != (size_t) P::count || std::memcmp (lastFrame.data(), f.v.data(), sizeof (float) * (size_t) P::count) != 0
        || smpChanges != proc.samples.changes() || modVersion != proc.mods.version.load() || curveVersion != proc.curves.version.load() || morphVersion != proc.morphBank.version.load())
    {
        morphVersion = proc.morphBank.version.load();
        lastFrame.assign (f.v.begin(), f.v.end());
        smpChanges = proc.samples.changes();
        modVersion = proc.mods.version.load();
        curveVersion = proc.curves.version.load();
        view.frame = f;
        Frame pf = f;                                                                              // (MORPH on: the preview plays the blend too)
        if (f.on (P::vsMorphOn)) if (auto mb = proc.morphBank.shared()) mb->apply (f.idx (P::vsMorphA), f.idx (P::vsMorphB), f[P::vsMorph], pf);
        proc.previewer.request (pf, 26, proc.samples.all(), proc.mods.shared(), proc.curves.shared());                 // D1 - the owner's kick note (2026-12-04)
        if (dock.layoutSig() != dockSig) { dockSig = dock.layoutSig(); dock.rebind(); }
        scope.repaint(); lanes.repaint(); dock.refreshGraph(); dock.repaint(); procPanel.repaint();
    }
    preview::Result r;
    if (proc.previewer.fetch (r, view.pv.version))
    {
        view.pv = std::move (r);
        if (view.dragging == 0) view.viewMs = view.pv.viewMs;
        scope.repaint(); lanes.repaint(); master.repaint();
    }
    for (int c = 0; c < 2; ++c) meter[c] = jmax (proc.outPeak[c].exchange (0.f), meter[c] * 0.82f);
    master.setMeters (meter[0], meter[1]);

    // the INFO LINE = the tooltip of what is under the mouse
    String t;
    if (auto* under = Desktop::getInstance().getMainMouseSource().getComponentUnderMouse())
        if (under == this || isParentOf (under))
            if (auto* tc = dynamic_cast<TooltipClient*> (under)) t = tc->getTooltip();
    if (t.isEmpty())
    {
        const auto m = getMouseXYRelative();
        for (int i = 0; i < 5; ++i) if (tabArea (i).contains (m)) t = i == 0 ? "KICK|the whole kick: lanes, envelopes, master"
                                                                 : i == 3 ? "VERSIONS|up to 8 versions A..H of this kick (STORE / RECALL) + MORPH between two of them"
                                                                          : "PAGE|this page comes in a later build stage";
        if (presetBox().contains (m)) t = "PRESET|click = the preset list, < > = previous / next preset";
    }
    if (t != info) { info = t; repaint (0, H - 26, W, 26); }
    if (proc.presetName != shownPreset) { shownPreset = proc.presetName; repaint (presetBox()); }
    repaint (tabArea (3));
}

void Canvas::paint (Graphics& g)
{
    g.fillAll (C::ground);
    // header
    g.setColour (C::header); g.fillRect (0, 0, W, 56);
    g.setColour (Colour (0xff202227)); g.fillRect (0, 56, W, 1);
    doomsday::brand::drawBadge (g, doomsday::brand::headerBadgeArea (uiScale, 28.f), 0.55f, RectanglePlacement::xLeft | RectanglePlacement::yMid);
    const float tx = doomsday::brand::headerTextX (uiScale);
    g.setFont (mi (22.f));
    g.setColour (C::red); g.drawText ("4", Rectangle<float> (tx, 0.f, 30.f, 56.f), Justification::centredLeft, false);
    const float w4 = GlyphArrangement::getStringWidth (mi (22.f), "4");
    g.setColour (C::text); g.drawText ("GE", Rectangle<float> (tx + w4 + 1.f, 0.f, 80.f, 56.f), Justification::centredLeft, false);
    g.setFont (ba (12.f, 0)); g.setColour (C::faint);
    g.drawText ("v1.0", Rectangle<float> (tx + w4 + 1.f + GlyphArrangement::getStringWidth (mi (22.f), "GE") + 10.f, 0.f, 50.f, 56.f), Justification::centredLeft, false);
    static const char* tabs[] { "KICK", "LANE", "MASTER", "VERSIONS", "LIBRARY" };
    for (int i = 0; i < 5; ++i)
    {
        const auto r = tabArea (i);
        const bool vs = i == 3 && versions::tree (proc.apvts, nullptr, false).getNumChildren() > 0;
        g.setFont (mi (10.f)); g.setColour (i == 0 ? C::text : i == 3 ? (vs ? C::text3 : C::mute) : C::ghost);
        g.drawText (tabs[i], r, Justification::centred, false);
        if (i == 3 && patch::getParam (proc.apvts, P::vsMorphOn) > 0.5f)
        {
            g.setFont (mi (6.5f)); g.setColour (C::amber);
            g.drawText ("MORPH " + String (roundToInt (patch::getParam (proc.apvts, P::vsMorph) * 100.f)) + " %", r.withTrimmedTop (36).withHeight (12), Justification::centred, false);
        }
        if (i == 0) { g.setColour (C::red); g.fillRoundedRectangle ((float) r.getX() + 16.f, 54.f, (float) r.getWidth() - 32.f, 2.f, 1.f); }
    }
    // the preset box: name, < >
    const auto pb = presetBox().toFloat();
    g.setColour (C::ground); g.fillRoundedRectangle (pb, 6.f);
    g.setColour (Colour (0xff26292e)); g.drawRoundedRectangle (pb.reduced (0.5f), 6.f, 1.f);
    g.setFont (mi (10.5f)); g.setColour (C::text);
    g.drawText (proc.presetName.toUpperCase(), pb.reduced (12.f, 0.f).withTrimmedRight (56.f), Justification::centredLeft, true);
    g.setFont (ba (16.f)); g.setColour (C::mute);
    g.drawText ("<", Rectangle<float> (pb.getRight() - 54.f, pb.getY(), 24.f, pb.getHeight()), Justification::centred, false);
    g.drawText (">", Rectangle<float> (pb.getRight() - 28.f, pb.getY(), 24.f, pb.getHeight()), Justification::centred, false);
    // INFO LINE
    g.setColour (C::header); g.fillRect (0, H - 26, W, 26);
    g.setColour (Colour (0xff202227)); g.fillRect (0, H - 26, W, 1);
    const auto title = info.upToFirstOccurrenceOf ("|", false, false), text = info.fromFirstOccurrenceOf ("|", false, false);
    g.setFont (ba (11.5f)); g.setColour (C::text2);
    g.drawText (title, 16, H - 26, 400, 26, Justification::centredLeft, false);
    const float tw = GlyphArrangement::getStringWidth (ba (11.5f), title);
    g.setColour (C::mute);
    g.drawText (text, 16 + (int) tw + 10, H - 26, W - 40 - (int) tw, 26, Justification::centredLeft, true);
}

void Canvas::openVersions()
{
    auto p = std::make_unique<VersionPanel> (proc);
    p->changed = [safe = Component::SafePointer<Canvas> (this)] { if (safe != nullptr) { safe->structureChanged(); safe->dock.rebind(); safe->repaint(); } };
    CallOutBox::launchAsynchronously (std::move (p), localAreaToGlobal (tabArea (3)), nullptr);
}

void Canvas::mouseDown (const MouseEvent& e)
{
    if (tabArea (3).contains (e.getPosition())) { openVersions(); return; }
    const auto pb = presetBox();
    if (pb.contains (e.getPosition()))
    {
        if (e.x > pb.getRight() - 54 && e.x < pb.getRight() - 30) stepPreset (-1);
        else if (e.x >= pb.getRight() - 30) stepPreset (1);
        else presetMenu();
    }
}

void Canvas::stepPreset (int dir)
{
    const auto all = presets::list();
    const int count = (int) factory::styles.size(), total = count + all.size();
    int cur = proc.factoryIndex;
    if (cur < 0)
        for (int i = 0; i < all.size(); ++i)
            if (all[i].getFileNameWithoutExtension() == proc.presetName) { cur = count + i; break; }
    const int next = cur < 0 ? (dir > 0 ? 0 : total - 1) : (cur + dir + total) % total;
    if (next < count)
    {
        proc.loadFactory (factory::styles[(size_t) next]);
        structureChanged();
        if (! view.rows.empty()) view.select (view.rows.front());
    }
    else if (proc.loadPreset (all[next - count])) structureChanged();
}

// + ADD LANE: a new lane with one of the basic generators, or one of the user's lane presets
void Canvas::addLaneMenu()
{
    PopupMenu m, mine;
    const auto files = lanepresets::list();
    for (int i = 0; i < files.size(); ++i) mine.addItem (5000 + i, files[i].getFileNameWithoutExtension());
    if (files.isEmpty()) mine.addItem (-1, "(none yet - right-click a lane > Save as lane preset)", false);
    const bool full = view.rows.size() >= (size_t) lane::numSlots;
    for (int i = 0; i < Choices::sources().size(); ++i) m.addItem (10 + i, Choices::sources()[i], ! full);
    m.addSeparator();
    m.addItem (3, "CONTROL (RISE) - no sound, moves knobs of other lanes", ! full);
    m.addSeparator();
    m.addSubMenu ("My lane presets", mine, ! full);
    m.addItem (2, "Open the lane preset folder");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&lanes).withMousePosition(), [this, files] (int r)
    {
        int k = -1;
        if (r == 2) lanepresets::folder().startAsProcess();
        else if (r == 3) k = proc.laneAdd (lane::Control, lane::Sine);
        else if (r >= 10 && r < 10 + Choices::sources().size()) k = proc.laneAdd (lane::Audio, r - 10);
        else if (r >= 5000 && r - 5000 < files.size()) k = proc.laneInsertPreset (lanepresets::load (files[r - 5000]));
        if (k >= 0) { structureChanged(); view.select (k); }
    });
}

void Canvas::presetMenu()
{
    PopupMenu m, builtIn;
    for (int i = 0; i < (int) factory::styles.size(); ++i)
        builtIn.addItem (10 + i, factory::name (factory::styles[(size_t) i]), true, proc.factoryIndex == i);
    m.addSubMenu ("Factory", builtIn);
    m.addSeparator();
    const auto all = presets::list();
    for (int i = 0; i < all.size(); ++i) m.addItem (100 + i, all[i].getFileNameWithoutExtension(), true, proc.factoryIndex < 0 && all[i].getFileNameWithoutExtension() == proc.presetName);
    if (all.isEmpty()) m.addItem (-1, "(no user presets yet - SAVE one)", false);
    m.addSeparator();
    m.addItem (1, "Load from file...");
    m.addItem (2, "Open the preset folder");
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetBox())), [this, all] (int r)
    {
        if (r >= 100 && r - 100 < all.size()) { if (proc.loadPreset (all[r - 100])) structureChanged(); }
        else if (r >= 10 && r - 10 < (int) factory::styles.size())
        {
            proc.loadFactory (factory::styles[(size_t) (r - 10)]);
            structureChanged();
            if (! view.rows.empty()) view.select (view.rows.front());
        }
        else if (r == 2) presets::folder().startAsProcess();
        else if (r == 1)
        {
            chooser = std::make_unique<FileChooser> ("Load preset", presets::folder(), "*" + presets::ext());
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                  [this] (const FileChooser& fc) { if (fc.getResult().existsAsFile() && proc.loadPreset (fc.getResult())) structureChanged(); });
        }
    });
}

void Canvas::settingsMenu()
{
    PopupMenu m, kb;
    const int ks = proc.keyShift.load();
    kb.addItem (10, "C4 plays the old C2 (+24, default)", true, ks == 24);
    kb.addItem (11, "C3 plays the old C2 (+12)", true, ks == 12);
    kb.addItem (12, "Notes as they come (0)", true, ks == 0);
    m.addSubMenu ("Keyboard", kb);
    m.addSeparator();
    m.addItem (1, "Undo  " + proc.undo.getUndoDescription(), proc.undo.canUndo());
    m.addItem (2, "Redo  " + proc.undo.getRedoDescription(), proc.undo.canRedo());
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&gear), [this] (int r)
    {
        if (r == 10) proc.keyShift = 24; else if (r == 11) proc.keyShift = 12; else if (r == 12) proc.keyShift = 0;
        else if (r == 1) { proc.undo.undo(); structureChanged(); }
        else if (r == 2) { proc.undo.redo(); structureChanged(); }
    });
}

bool Canvas::keyPressed (const KeyPress& k)
{
    const bool cmd = k.getModifiers().isCommandDown();
    if (cmd && k.getKeyCode() == 'Z' && ! k.getModifiers().isShiftDown()) { proc.undo.undo(); structureChanged(); return true; }
    if (cmd && (k.getKeyCode() == 'Y' || (k.getKeyCode() == 'Z' && k.getModifiers().isShiftDown()))) { proc.undo.redo(); structureChanged(); return true; }
    if (k == KeyPress::deleteKey && view.selected >= 0) { proc.laneRemove (view.selected); structureChanged(); return true; }
    if ((k == KeyPress::upKey || k == KeyPress::downKey) && ! view.rows.empty())
    {
        auto it = std::find (view.rows.begin(), view.rows.end(), view.selected);
        int i = it == view.rows.end() ? 0 : (int) (it - view.rows.begin()) + (k == KeyPress::upKey ? -1 : 1);
        view.select (view.rows[(size_t) jlimit (0, (int) view.rows.size() - 1, i)]);
        return true;
    }
    return false;
}

// ---- samples: drop a file on a lane = into that lane, on the dock = into the selected lane, anywhere else = a new SAMPLE lane
bool Canvas::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files) if (File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}
void Canvas::loadSampleInto (int slot, const File& f)
{
    proc.laneLoadSample (slot, f, [this] (bool ok, String err)
    {
        if (! ok) { info = "SAMPLE|could not load: " + err; repaint (0, H - 26, W, 26); }
        structureChanged();
    });
}
void Canvas::filesDropped (const StringArray& files, int x, int y)
{
    File f;
    for (auto& s : files) if (File (s).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) { f = File (s); break; }
    if (! f.existsAsFile()) return;
    const Point<int> p (x, y);
    int slot = -1;
    if (lanes.getBounds().contains (p)) { int k; const auto h = lanes.hitTest (lanes.getLocalPoint (this, p).toFloat(), k); if (h != LaneList::None && h != LaneList::Add) slot = k; }
    if (slot < 0 && dock.getBounds().contains (p)) slot = view.selected;
    if (slot < 0) slot = proc.laneAdd (lane::Audio, lane::Sample, f.getFileNameWithoutExtension().toUpperCase().substring (0, 12));
    if (slot < 0) return;
    view.select (slot);
    loadSampleInto (slot, f);
}

// ---- the editor: the canvas scaled to the window (aspect kept)
G4Editor::G4Editor (G4Processor& p) : AudioProcessorEditor (p), canvas (p)
{
    addAndMakeVisible (canvas);
    setResizable (true, true);
    setResizeLimits (Canvas::W / 2, Canvas::H / 2, Canvas::W * 3 / 2, Canvas::H * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) Canvas::W / (double) Canvas::H);
    setSize (Canvas::W * 3 / 4, Canvas::H * 3 / 4);
}
void G4Editor::resized()
{
    canvas.uiScale = (float) getWidth() / (float) g4::ui::Canvas::W;
    canvas.setTransform (AffineTransform::scale (canvas.uiScale));
}

AudioProcessorEditor* G4Processor::createEditor() { return new G4Editor (*this); }

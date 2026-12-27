// MAKINA - testy wtyczki (host, stan, presety, okno). Testy samego silnika: EngineTest.cpp.   RenderTest <katalog>  -> gui.png
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include "../Source/Presets/FactoryPresets.h"
#include <cstdio>
using namespace juce;
static int bad = 0;
static void check (bool ok, const String& n, const String& x = {}) { std::printf ("%-70s %s %s\n", n.toRawUTF8(), ok ? "OK" : "FAIL", x.toRawUTF8()); bad += ! ok; }
struct Head : AudioPlayHead { double ppq = 0, bpm = 170; bool play = true; Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (bpm); i.setPpqPosition (ppq); i.setIsPlaying (play); return i; } };
static AudioBuffer<float> run (MakinaProcessor& p, int len, int block, std::vector<std::pair<int, MidiMessage>> ev, int change = -1, int program = 0)
{
    Head h; p.setPlayHead (&h); AudioBuffer<float> out (2, len);
    for (int pos = 0; pos < len;)
    {
        const int n = jmin (block, len - pos); AudioBuffer<float> b (2, n); MidiBuffer m;
        if (change >= pos && change < pos + n) p.setCurrentProgram (program);
        for (auto& e : ev) if (e.first >= pos && e.first < pos + n) m.addEvent (e.second, e.first - pos);
        h.ppq = pos * h.bpm / 60.0 / 44100.0; p.processBlock (b, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, pos, b, c, 0, n); pos += n;
    }
    p.setPlayHead (nullptr); return out;
}
static float diff (const AudioBuffer<float>& a, const AudioBuffer<float>& b) { float d = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < a.getNumSamples(); ++i) d = jmax (d, std::abs (a.getSample (c, i) - b.getSample (c, i))); return d; }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const File dir (argc > 1 ? File::getCurrentWorkingDirectory().getChildFile (argv[1]) : File::getCurrentWorkingDirectory()); dir.createDirectory();
    const std::vector<std::pair<int, MidiMessage>> ev { { 100, MidiMessage::noteOn (1, 57, 1.f) }, { 14000, MidiMessage::noteOff (1, 57) } };
    MakinaProcessor p; p.setRateAndBufferSizeDetails (44100, 512); p.prepareToPlay (44100, 512);
    check (p.getNumPrograms() == 64, "64 presety fabryczne"); check (p.getLatencySamples() == 115, "latencja zgloszona", String (p.getLatencySamples()));
    // zamrozone ID
    { const auto ids = StringArray::fromLines (File (__FILE__).getSiblingFile ("param_ids.txt").loadFileAsString().trim()); bool same = ids.size() == p.getParameters().size(); for (int i = 0; same && i < ids.size(); ++i) same = dynamic_cast<RangedAudioParameter*> (p.getParameters()[i])->paramID == ids[i]; check (same, "ID parametrow = Tests/param_ids.txt, ta sama kolejnosc", String (p.getParameters().size())); }
    // wtyczka = silnik z tym samym presetem; bufory
    String wrong, silent; float worst = 0;
    for (int i = 0; i < 64; ++i)
    {
        p.setCurrentProgram (i); p.prepareToPlay (44100, 512); const auto a = run (p, 44100, 441, ev);
        mk::Engine e; mk::Settings s; for (auto& v : mk::factory::presets[i].values) if (v.id) s.set (v.id, v.v); e.set (s); e.prepare (44100, 1); AudioBuffer<float> b (2, 44100); e.transport (true, 0, 170);
        e.process (b.getWritePointer (0), b.getWritePointer (1), 100); e.noteOn (57, 1.f); e.process (b.getWritePointer (0) + 100, b.getWritePointer (1) + 100, 13900); e.noteOff (57); e.process (b.getWritePointer (0) + 14000, b.getWritePointer (1) + 14000, 30100);
        const float d = diff (a, b); worst = jmax (worst, d); if (d > 0.002f) wrong << p.getProgramName (i) << " " << d << "  "; if ((a.getMagnitude (0, 44100) < 0.02f) && run (p, 100000, 512, { ev[0] }).getMagnitude (0, 100000) < 0.02f) silent << p.getProgramName (i) << "  ";
    }
    check (wrong.isEmpty(), "64 presety we wtyczce = zatwierdzone brzmienie silnika", String (worst, 6) + " " + wrong); check (silent.isEmpty(), "kazdy preset gra", silent);
    { p.setCurrentProgram (0); p.prepareToPlay (44100, 512); const auto a = run (p, 30000, 512, ev); p.prepareToPlay (44100, 512); check (diff (a, run (p, 30000, 37, ev)) < 1.0e-6f, "bufor 512 = bufor 37"); }
    // projekt: zapis i odczyt
    { p.setCurrentProgram (30); p.apvts.getParameter ("flt_cut")->setValueNotifyingHost (0.4f); p.apvts.getParameter ("quality")->setValueNotifyingHost (1.f); MemoryBlock mb; p.getStateInformation (mb); MakinaProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize()); bool same = true; for (int i = 0; i < p.getParameters().size(); ++i) same = same && std::abs (p.getParameters()[i]->getValue() - q.getParameters()[i]->getValue()) < 1.0e-5f; check (same && q.currentPresetName() == p.currentPresetName(), "zapis i odczyt projektu", q.currentPresetName());
      p.prepareToPlay (44100, 512); q.prepareToPlay (44100, 512); check (diff (run (p, 30000, 512, ev), run (q, 30000, 512, ev)) < 1.0e-6f, "po odczycie ten sam dzwiek");
      q.setStateInformation ("smieci", 6); check (true, "zepsuty stan nie wywala wtyczki"); p.apvts.getParameter ("quality")->setValueNotifyingHost (0.5f); p.setCurrentProgram (3); check (p.apvts.getRawParameterValue ("quality")->load() == 1.f, "preset nie rusza QUALITY"); }
    // zmiana presetu w trakcie nuty, glosne szpilki
    { p.setCurrentProgram (0); p.prepareToPlay (44100, 512); const auto a = run (p, 44100, 512, { { 0, MidiMessage::noteOn (1, 57, 1.f) }, { 30000, MidiMessage::noteOn (1, 60, 1.f) } }, 20000, 40); float top = 0; bool fin = true; for (int i = 0; i < 44100; ++i) { top = jmax (top, std::abs (a.getSample (0, i))); fin = fin && std::isfinite (a.getSample (0, i)); } check (fin && top <= 1.f && a.getMagnitude (24000, 5000) < 0.001f && a.getMagnitude (31000, 9000) > 0.02f, "zmiana presetu podczas nuty: gasnie, nastepna gra", String (top)); }
    // preset uzytkownika
    { const auto f = p.io.folder().getChildFile ("zz test makina.mkn"); p.setCurrentProgram (50); check (p.saveUserPresetAs ("zz test makina") && f.existsAsFile(), "zapis wlasnego presetu"); p.setCurrentProgram (1); check (p.loadUserPresetFile (f) && p.currentPresetName() == "zz test makina", "odczyt wlasnego presetu"); f.deleteFile(); }
    // kazda galka zmienia dzwiek
    {
        String dead; const std::vector<std::pair<int, MidiMessage>> two { { 0, MidiMessage::noteOn (1, 45, 0.6f) }, { 9000, MidiMessage::noteOn (1, 52, 0.9f) }, { 16000, MidiMessage::noteOff (1, 45) }, { 20000, MidiMessage::noteOff (1, 52) } };
        const std::vector<std::pair<const char*, float>> base { { "oa_voices", 3 }, { "oa_spread", 60 }, { "oa_pwm", 40 }, { "ob_on", 1 }, { "ob_voices", 3 }, { "ob_pwm", 40 }, { "ob_spread", 50 }, { "sub_on", 1 }, { "nse_level", 30 }, { "thr_fall", -12 }, { "vib_depth", 40 }, { "vib_delay", 50 }, { "flt_env", 2 }, { "flt_res", 40 }, { "ae_r", 300 }, { "glide", 60 }, { "drv_on", 1 }, { "bnc_on", 1 }, { "bnc_amt", 70 }, { "bnc_oct", 40 }, { "cho_on", 1 }, { "dly_on", 1 }, { "dly_mix", 40 }, { "dly_div", 3 }, { "rvb_on", 1 }, { "rvb_mix", 40 }, { "den_amt", 30 }, { "drift", 30 }, { "eq_mid", 6 }, { "fe_s", 40 }, { "play_mode", 0 }, { "ae_s", 60 } };
        for (int i = 0; i < p.getParameters().size(); ++i)
        {
            auto* r = dynamic_cast<RangedAudioParameter*> (p.getParameters()[i]); const auto id = r->paramID;
            auto render = [&] (float norm) { for (auto* q : p.getParameters()) q->setValueNotifyingHost (q->getDefaultValue()); auto set = [&] (const char* k, float v) { auto* x = p.apvts.getParameter (k); x->setValueNotifyingHost (x->convertTo0to1 (v)); }; for (auto& b : base) set (b.first, b.second);
                if (id.contains ("width") || id.contains ("pwm")) { set ("oa_wave", 2); set ("ob_wave", 2); } if (id.contains ("harm")) { set ("oa_wave", 5); set ("ob_wave", 5); } if (id == "hp_cut") set ("hp_mode", 1); if (id == "glide_mode" || id == "thr_trig") set ("play_mode", 2); if (id == "glide_mode") set ("glide", 200); if (id == "glide") { set ("glide_mode", 0); set ("play_mode", 1); } if (id == "thr_sync") set ("thr_time", 300); if (id == "bnc_hold") set ("bnc_mode", 1); if (id == "poly") set ("ae_r", 2000);
                if (id == "uni_law") { set ("oa_voices", 7); } if (id == "st_guard") { set ("oa_spread", 100); set ("ob_spread", 100); set ("st_width", 150); set ("cho_mode", 1); set ("cho_mix", 100); set ("sub_on", 0); set ("oa_voices", 2); set ("ob_voices", 2); set ("st_mono", 20); set ("mac_era", 100); } if (id == "lim_on") set ("master", 12);
                if (id == "ob_link") { set ("oa_phmode", 1); set ("ob_phmode", 0); } if (id == "oa_phase") set ("ob_on", 0); if (id == "oa_phase" || id == "ob_phase") { set ("cho_on", 0); } if (id == "ob_pwmrate") set ("ob_pwm", 100);
                r->setValueNotifyingHost (norm); p.prepareToPlay (44100, 512); auto e = two; if (id == "glide_mode") e = { two[0], { 4000, MidiMessage::noteOff (1, 45) }, two[1], two[3] }; if (id == "bend") e.push_back ({ 3000, MidiMessage::pitchWheel (1, 16000) }); std::stable_sort (e.begin(), e.end(), [] (auto& a, auto& b) { return a.first < b.first; }); return run (p, 40000, 512, e); };
            if (diff (render (0.f), render (id.endsWith ("_phase") ? 0.5f : id == "chd_type" ? 0.5f : 1.f)) < 0.0005f) dead << id << " ";
        }
        check (dead.isEmpty(), "kazdy parametr zmienia dzwiek (min / max)", dead);
    }
    // CPU i okno
    { p.apvts.getParameter ("quality")->setValueNotifyingHost (0.5f); p.setCurrentProgram (0); p.prepareToPlay (44100, 512); const auto t = Time::getMillisecondCounterHiRes(); run (p, 441000, 512, { { 0, MidiMessage::noteOn (1, 57, 1.f) } }); std::printf ("CPU Doble, 1 glos: %.1f %% rdzenia\n", (Time::getMillisecondCounterHiRes() - t) / 100.0); }
    { p.setCurrentProgram (0); std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); for (float s : { 1.f, 0.6f }) { ed->setSize (roundToInt (1180 * s), roundToInt (760 * s)); auto img = ed->createComponentSnapshot (ed->getLocalBounds()); const auto f = dir.getChildFile (s == 1.f ? "gui.png" : "gui_small.png"); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (img, o); } check (true, "okno otwiera sie i zamyka"); }
    std::printf ("%s\n", bad ? "SA BLEDY" : "WSZYSTKO OK"); return bad;
}

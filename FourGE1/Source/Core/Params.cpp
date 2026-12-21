#include "Params.h"
#include <cmath>

namespace g4
{
    namespace Choices
    {
        const juce::StringArray& laneKinds()  { static const juce::StringArray a { "EMPTY", "AUDIO", "CONTROL" }; return a; }
        const juce::StringArray& sources()    { static const juce::StringArray a { "SINE", "TRIANGLE", "SAW", "SQUARE", "NOISE", "SAMPLE" }; return a; }
        const juce::StringArray& pitchModes() { static const juce::StringArray a { "FOLLOW MIDI", "CONSTANT KEY" }; return a; }
        const juce::StringArray& notes()
        {
            static const juce::StringArray a = [] { juce::StringArray s; static const char* n[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                                                    for (int o = 0; o <= 5; ++o) for (auto* x : n) s.add (juce::String (x) + juce::String (o)); return s; }();
            return a;
        }
        const juce::StringArray& syncModes()  { static const juce::StringArray a { "FREE", "BPM", "NOTE", "LANE" }; return a; }
        const juce::StringArray& syncDivs()   { static const juce::StringArray a { "1/16", "1/8", "1/4", "1/2", "1 BAR" }; return a; }
        const juce::StringArray& laneRefs()   { static const juce::StringArray a = [] { juce::StringArray s; for (int i = 1; i <= 32; ++i) s.add ("LANE " + juce::String (i)); return s; }(); return a; }
        const juce::StringArray& hybridSrcs() { static const juce::StringArray a { "SINE", "909", "BD", "NOISE", "SAW", "SQUARE" }; return a; }
        const juce::StringArray& noiseTypes() { static const juce::StringArray a { "WHITE", "PINK" }; return a; }
        const juce::StringArray& pitchShapes(){ static const juce::StringArray a { "FALL", "S-CURVE", "SLOW START", "TWO STAGE", "LINEAR" }; return a; }
        const juce::StringArray& pitchSyncs() { static const juce::StringArray a { "FREE", "LANE LENGTH", "1/16", "1/8", "1/4", "1/2" }; return a; }
        const juce::StringArray& distTypes()  { static const juce::StringArray a { "SOFT CLIP", "HARD CLIP", "SATURATION", "WAVESHAPE", "DRIVE" }; return a; }
        const juce::StringArray& busModes()   { static const juce::StringArray a { "DRIVE", "DRY" }; return a; }
        const juce::StringArray& driveTypes() { static const juce::StringArray a { "TUBE", "SOFT", "HARD", "FUZZ", "FOLD" }; return a; }
        const juce::StringArray& clipTypes()  { static const juce::StringArray a { "HARD", "SOFT", "FOLD" }; return a; }
        const juce::StringArray& distAlgos()  { static const juce::StringArray a { "HARD CLIP", "SOFT CLIP", "TUBE", "DIODE", "OVERDRIVE", "ASYMMETRIC", "FOLDBACK", "RECTIFY",
                                                                                 "SINE FOLD", "CUSTOM", "BITCRUSH", "DOWNSAMPLE", "DIGITAL CRUSH" }; return a; }
        const juce::StringArray& osModes()    { static const juce::StringArray a { "OFF", "2x", "4x", "8x" }; return a; }
        const juce::StringArray& satTypes()   { static const juce::StringArray a { "TAPE", "TUBE", "TRANSFORMER", "SOFT" }; return a; }
        const juce::StringArray& spacePos()   { static const juce::StringArray a { "PRE", "POST" }; return a; }
        const juce::StringArray& ctlCurves()  { static const juce::StringArray a { "LINEAR", "EXPONENTIAL", "LOGARITHMIC", "S-CURVE" }; return a; }
        const juce::StringArray& ctlEnds()    { static const juce::StringArray a { "HOLD", "RELEASE", "DROP" }; return a; }
        const juce::StringArray& versionSlots() { static const juce::StringArray a { "A", "B", "C", "D", "E", "F", "G", "H" }; return a; }
        const juce::StringArray& none()       { static const juce::StringArray a; return a; }
    }

    const std::array<ParamDef, P::count>& registry()
    {
        using namespace Choices;
#define G4_DEF_F(e, id, name, unit, lo, hi, d, c, fl) ParamDef { id, name, Kind::Float, unit, lo, hi, d, c, &Choices::none, (uint32_t) (fl) },
#define G4_DEF_B(e, id, name, d, fl)                   ParamDef { id, name, Kind::Bool, Unit::None, 0.f, 1.f, (d) ? 1.f : 0.f, 0.f, &Choices::none, (uint32_t) (fl) },
#define G4_DEF_C(e, id, name, list, d, fl)             ParamDef { id, name, Kind::Choice, Unit::None, 0.f, 0.f, (float) (d), 0.f, &Choices::list, (uint32_t) (fl) },
        static const std::array<ParamDef, P::count> table { { G4_PARAMS (G4_DEF_F, G4_DEF_B, G4_DEF_C) } };
#undef G4_DEF_F
#undef G4_DEF_B
#undef G4_DEF_C
        return table;
    }

    juce::String formatValue (const ParamDef& d, float v)
    {
        switch (d.unit)
        {
            case Unit::Hz:    return v >= 1000.f ? juce::String (v / 1000.f, 2) + " kHz" : juce::String ((int) std::lround (v)) + " Hz";
            case Unit::Ms:    return v < 10.f ? juce::String (v, 1) + " ms" : juce::String ((int) std::lround (v)) + " ms";
            case Unit::Db:    return v <= -59.9f ? juce::String ("-inf dB") : (v > 0.f ? "+" : "") + juce::String (v, 1) + " dB";
            case Unit::Pct:   return juce::String ((int) std::lround (v * 100.f)) + " %";
            case Unit::Semi:  return (v > 0.f ? "+" : "") + juce::String (v, 1) + " st";
            case Unit::Cents: return juce::String ((int) std::lround (v)) + " ct";
            case Unit::Deg:   return juce::String ((int) std::lround (v)) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
            case Unit::Sgn:   return (v > 0.004f ? "+" : "") + juce::String ((int) std::lround (v * 100.f)) + " %";
            case Unit::Bip:   return std::abs (v) < 0.005f ? juce::String ("C") : (v < 0.f ? "L" : "R") + juce::String ((int) std::lround (std::abs (v) * 100.f));
            default:          return juce::String (v, 2);
        }
    }
    float parseValue (const ParamDef& d, const juce::String& t)
    {
        const auto s = t.trim().toLowerCase();
        float v = s.retainCharacters ("-+.0123456789").getFloatValue();
        if (d.unit == Unit::Hz && s.contains ("k")) v *= 1000.f;
        if (d.unit == Unit::Pct || d.unit == Unit::Sgn) v /= 100.f;
        if (d.unit == Unit::Bip) { if (s.startsWith ("l")) v = -v / 100.f; else if (s.startsWith ("r")) v /= 100.f; else if (s == "c") v = 0.f; }
        return juce::jlimit (d.min, d.max, v);
    }
}

# 4GE — MACRO SYSTEM (właściciel, 2026-12-20)

Streszczenie specyfikacji właściciela (obowiązuje dla `FourGE1/`) + stan wykonania.

1. **8 makr**: PUNCH / BODY / TAIL / GRIT / SCREAM / MOVEMENT / DENSITY / SPACE – nazwy to tylko propozycje, każdą można zmienić
   (ID automatyzacji `macro_1` … `macro_8` nigdy się nie zmienia). Każde makro: wartość, własne przypisania, zakresy, krzywe, ON.
2. **Przypisania**: jedno makro → dowolnie wiele gałek z różnych lane'ów i modułów; jedna gałka może słuchać kilku makr.
3. **Przypisanie z GUI**: prawy klik na gałce → **Assign to macro** → 1–8. Albo edytor makr → **+ ADD PARAMETER**.
4. **Ustawienia przypisania**: TARGET, MIN, MAX, AMOUNT, INVERT, CURVE (LINEAR / EXPONENTIAL / LOGARITHMIC / S-CURVE), ON;
   RESET, usuwanie, szukanie po lane / parametrze.
5. **Zachowanie**: wartość makra 0..1. Ustawienie gałki = punkt neutralny (makro na 0 % – albo 50 % przy BIPOLAR – nic nie zmienia).
   Makro w górę przesuwa gałkę w stronę MAX (INVERT: w stronę MIN); BIPOLAR w dół → MIN. Zapisana wartość gałki nigdy się nie zmienia.
   Kilka makr na jednej gałce = suma przesunięć (kolejność bez znaczenia), potem obcięcie do zakresu gałki.
6. **Edytor makr**: 8 makr z nazwą, wartością, liczbą gałek, BIP; lista przypisań wybranego makra (LANE / MODULE / PARAMETER / MIN /
   MAX / AMOUNT / CURVE / INV / ON).
7. **Oznaczenie**: pod gałką bursztynowy napis z nazwą makra (kilka: „M x2”), hover = szczegóły, klik = edytor; bursztynowa kropka
   na pierścieniu = wartość, którą robi makro (gałka pokazuje swoje ustawienie).
8. **Automatyzacja / MIDI**: 8 parametrów hosta (w FL: automatyzacja + Link to controller).
9. **Zapis**: w projekcie / presecie (nazwy, wartości, BIPOLAR, przypisania); brakujący parametr = przypisanie pominięte i pokazane
   na czerwono, nigdy przekierowane gdzie indziej.
10. **DSP**: bez trzasków (wartość makra wygładzana ~15 ms, VOLUME / PAN lane'ów płynnie co próbkę), przełączniki / listy nie są
    interpolowane (nie da się ich przypisać), bez alokacji na wątku audio.
11. **Zasady**: makra nie włączają wyłączonych lane'ów, nie podnoszą MASTER, nie są przypięte do nazw lane'ów, są osobno od LFO.

## Stan (2026-12-20) – zrobione
- Parametry `macro_1..8` (`Source/Core/Params.h` `G4_MACROS`, dopisane na końcu).
- Stan `Source/Presets/Macros.h` (dziecko MACROS: `MACRO` index / name / bipolar / on, `ASSIGN` macro / target / min / max / amount /
  invert / curve / on; undo; usuwanie / duplikowanie lane'a zabiera jego przypisania; NEW KICK = mapa startowa `newKickDefaults`).
- DSP `Source/DSP/Mod/Lfo.h` (`MacroAssign`, `macroCurve`, `ModSet::applyMacros`, wygładzanie w `Runner`), budowane razem z LFO
  (`mods::build` → `macros::appendTo`). Głośność / pan lane'a płynnie w `Engine.h`.
- GUI: `Source/GUI/MacroEditor.h` (edytor), `Knob` w `Widgets.h` (menu prawego kliku, napis MACRO, kropka), `MacroPanel` w `SidePanels.h`.
- NEW KICK: PUNCH (głośność PUNCH / TOK / CRACK), BODY (decay PUNCH, głośność TAIL), TAIL (decay + sustain TAIL), GRIT (drive TAIL /
  CRACK), SCREAM (bias + twardość TAIL), MOVEMENT (pitch time PUNCH / TAIL), DENSITY (głośność SUB / TOK), SPACE (MIX + DECAY pogłosu
  SPACE, WIDTH CRACK / TAIL – od 2026-12-20).
- Testy: `Tests/RenderTest.cpp` „MACRO:”, zrzuty `gui_macro.png`, `gui_amp_macro.png`.

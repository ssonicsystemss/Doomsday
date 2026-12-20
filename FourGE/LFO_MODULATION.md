# 4GE — LFO MODULATION SYSTEM (właściciel, 2026-12-20)

Streszczenie specyfikacji właściciela (obowiązuje dla `FourGE1/`) + stan wykonania.

1. **Przypisanie:** prawy klik na dowolnej gałce → edytor LFO → rysujesz / edytujesz przebieg → ASSIGN.
   Pod nazwą gałki pojawia się niebieski napis **LFO**.
2. **Powrót do edytora:** klik w niebieski napis LFO (bez prawego kliku): przebieg, szybkość, głębokość, synchronizacja, usuwanie.
3. **Edytor:** wykres, RATE, AMOUNT, PHASE, DELAY, BPM SYNC, RETRIG, FREE / SYNC; rysowanie: dodawanie / usuwanie /
   przesuwanie punktów, krzywizna, własne kształty.
4. **Oznaczenie:** tylko gałki z LFO mają niebieski napis; klik otwiera edytor.
5. **Zasięg:** każda gałka w 4GE (generator, pitch, amp, EQ, distortion, clip, saturation, kick processing, master),
   każde przypisanie ma własną głębokość.
6. **Wiele modulacji:** docelowo kilka źródeł na jednej gałce (LFO 1, LFO 2, ENV 1), każde z własnym AMOUNT.
7. **Zasada:** szybko i czytelnie, bez osobnej matrycy; spójnie we wszystkich sekcjach.

## Stan (2026-12-20)
- Zrobione 1–5 oraz 6 dla LFO (kilka LFO na gałce = zakładki LFO 1 / LFO 2 / +). **ENV jako źródło – jeszcze nie.**
- Kod: DSP `FourGE1/Source/DSP/Mod/Lfo.h` (kształt, Runner co 32 próbki na siatce od uderzenia), stan
  `Source/Presets/Mods.h` (dziecko stanu MODS, undo, Publisher dla wątku audio), GUI `Source/GUI/LfoEditor.h` + `Knob` w `Widgets.h`.
- LFO lane'a idą razem z nim: usuwanie / duplikowanie / presety lane. NEW KICK zaczyna bez LFO.

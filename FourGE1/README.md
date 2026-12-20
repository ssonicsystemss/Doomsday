# 4GE v1.0 (przebudowa od zera) – wersja testowa

Nowy 4GE zbudowany od nowa według Twojego planu „4GE — COMPLETE REBUILD PLAN V2”
(`FourGE/REBUILD_SPEC_V2.md`, plan wykonania `FourGE/REBUILD_V1.md`).

## Co już jest (ETAP 1 — CORE)
- **32 LANE** – 32 stałe zestawy parametrów (`l1_…` do `l32_…`), identyfikatory nigdy się nie przesuwają,
  więc automatyka w FL zostaje na swoim miejscu.
- Lane: typ (AUDIO / CONTROL), ON, MUTE, SOLO, źródło, głośność, panorama, START, LENGTH, faza, odwrócenie fazy.
- **PITCH** per lane: FOLLOW MIDI albo CONSTANT KEY, zjazd pitchu (start → koniec, czas, krzywa, zakres).
- **Obwiednia AHDSR** per lane.
- **SYNC** per lane: FREE / BPM / NOTE (koniec = puszczenie nuty) / LANE (podąża za innym lane).
- Dodaj / duplikuj / usuń / zmień nazwę / kolor / kolejność lane, wszystko z cofaniem (Ctrl+Z).
- Silnik 4x oversampling, wynik nie zależy od rozmiaru bufora.

## Ekran KICK (ETAP 2, makieta C2 zaakceptowana 2026-12-20)
- Na górze **fala całego kicka** pokolorowana według najgłośniejszego lane + biała linia pitchu zaznaczonego lane.
- **LANES**: klik = wybór, przeciągnij klocek = START, krawędzie = LENGTH (Alt = dokładnie), suwak głośności w wierszu,
  M / S, podwójny klik na nazwie = zmiana nazwy, prawy klik = menu (duplikuj / usuń / w górę / w dół / kolor), **+ ADD LANE**.
- **Panel lane** na dole: źródło, FOLLOW MIDI / CONSTANT KEY, SYNC, INV, zakładki LANE / PITCH / AMP z gałkami
  oraz **wykres obwiedni** – przeciągasz punkty AMP (atak, hold, decay + sustain, release) i PITCH (start, czas + koniec).
- **MASTER**: OUT, VEL, BPM, CLIP, mierniki, widmo uderzenia, LUFS / PEAK / długość.
- MACROS są widoczne na szaro (przyjdą w etapie 5).
- **NEW KICK** = świeży kick z prostych generatorów: TOK (TRIANGLE) / PUNCH (SINE) / TAIL (TRIANGLE + lekki SOFT CLIP) / SUB (SINE) / CRACK (NOISE + HARD CLIP, EQ tnie doły). Żaden lane nie jest obowiązkowy. **SAVE** / lista presetów (pliki `.4ge`).
- **SET**: oktawa klawiatury, cofnij / ponów. Ctrl+Z / Ctrl+Y, strzałki = poprzedni / następny lane, Delete = usuń lane.
- Dolny pasek podpowiada, co robi rzecz pod myszką.

## Generatory i pitch
- Zasada (właściciel 2026-12-20): **proste generatory + efekty + modulacje**. Charakter kicka robisz pitchem, obwiednią i FX,
  a nie gotowymi bębnami schowanymi w generatorze.
- Każdy lane ma **generator** (panel lane, zakładka SOURCE), zawsze z TUNE / FINE:
  - **SINE** – SHAPE (50 % = czysty sinus, w lewo w stronę trójkąta, w prawo przester).
  - **TRIANGLE**, **SAW** – czyste fale.
  - **SQUARE** – WIDTH (szerokość impulsu, 50 % = kwadrat).
  - **NOISE** – WHITE / PINK: FREQ, WIDTH (0 = low-pass, w górę = wąskie pasmo).
  - **SAMPLE** – przeciągnij WAV na lane albo LOAD: START, TRACK (podąża za nutą, ROOT = nuta sampla), REV (od tyłu).
    Sample jest zapisany w projekcie i presecie.
- **PITCH**: START, END, DROP (ile zjazdu, 0 – 200 %), TIME, wykres; kształt zjazdu FALL / S-CURVE / SLOW START / TWO STAGE / LINEAR, HOLD (trzyma wysoki ton przed zjazdem), czas FREE albo zsynchronizowany
  z długością lane albo z siatką 1/16 – 1/2.
- WAV przeciągnięty na pusty obszar = nowy lane SAMPLE.

## Obróbka (ETAP 4, część 1)
- Każdy lane ma **własne FX** (panel lane → zakładka **FX**): 1 EQ → 2 DISTORTION → 3 CLIP.
  Każdy ma swoje ON, klik w wiersz pokazuje jego gałki.
  - EQ: LOW (półka 100 Hz), środek FREQ / GAIN / Q, HIGH (półka 5 kHz).
  - DISTORTION: SOFT CLIP / HARD CLIP / SATURATION / WAVESHAPE / DRIVE + DRIVE / MIX / OUT.
  - CLIP: CEILING, KNEE.
- **KICK PROCESSING** (prawa kolumna) = obróbka całego kicka po zsumowaniu: EQ → DISTORTION → SATURATION → CLIPPER.
  Klik w kafelek otwiera jego gałki.

## Presety lane
- **Preset lane** = jeden lane razem z generatorem, pitchem, obwiednią, czasem i swoim łańcuchem FX.
  - Prawy klik na lane → **Save as lane preset...** (pliki `.4gl` w folderze `Lane Presets`).
  - **+ ADD LANE** otwiera menu: nowy lane z wybranym generatorem albo **My lane presets**.

## LFO (modulacja)
- **Prawy klik na dowolnej gałce** → edytor LFO. Rysujesz przebieg (przeciągasz punkty, dwuklik = dodaj / usuń punkt,
  prawy klik na punkcie = usuń, małe kółka między punktami = krzywizna) albo bierzesz gotowy: SINE / TRI / SAW DOWN / SAW UP / SQUARE.
- **RATE** (Hz albo podział taktu przy **BPM SYNC**), **AMOUNT** (−100 … +100 % zakresu gałki), **PHASE**, **DELAY**
  (ile ms po uderzeniu LFO czeka), **RETRIG** (każdy kick zaczyna LFO od początku; wyłączone = LFO leci dalej).
- **ASSIGN** zatwierdza – pod nazwą gałki pojawia się niebieski napis **LFO** (przy kilku: **LFO 2** …). Klik w napis otwiera edytor.
  W edytorze zakładki LFO 1 / LFO 2 / **+** (kolejne LFO na tej samej gałce, każde z własnym AMOUNT), **REMOVE** usuwa.
- Działa na każdej gałce: generator, PITCH, AMP, FX lane'a, KICK PROCESSING, MASTER. Podgląd fali pokazuje modulację.
- LFO zapisuje się w projekcie i presecie, przechodzi z lane'em przy duplikowaniu / presetach lane, Ctrl+Z cofa.

## Czego jeszcze nie ma
- Strony LANE / MASTER / VERSIONS / LIBRARY (później).
- ENV jako źródło modulacji (obok LFO), makra (gałki MACROS są jeszcze martwe), wersje, eksport.

## up4date
Na razie budowany tylko testowo (CI artefakt `4GE-v1-VST3-Windows`). Przy przełączeniu nowy 4GE
zastąpi stary jako aktualizacja 4GE, a stary zostanie jako **4GE OLD** (stare projekty dalej działają).

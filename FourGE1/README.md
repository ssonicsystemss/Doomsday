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
- **NEW KICK** = świeży kick z lane TOK (909) / PUNCH (BD) / BODY (HYBRID) / TAIL (909) / SUB (SINE) / CRACK (NOISE). **SAVE** / lista presetów (pliki `.4ge`).
- **SET**: oktawa klawiatury, cofnij / ponów. Ctrl+Z / Ctrl+Y, strzałki = poprzedni / następny lane, Delete = usuń lane.
- Dolny pasek podpowiada, co robi rzecz pod myszką.

## Źródła dźwięku i pitch (ETAP 3)
- Każdy lane ma **źródło**, wybierane w panelu lane (zakładka SOURCE):
  - **SINE** – TUNE / FINE / SHAPE (50 % = czysty sinus, w lewo trójkąt, w prawo przester).
  - **909** – klasyczny 909: SHAPE (okrągły → przesterowany), CLICK.
  - **BD** – stopa z alikwotami: TONE, CLICK (knock).
  - **HYBRID** – dwa źródła A / B (SINE / 909 / BD / NOISE / SAW / SQUARE) i MIX.
  - **NOISE** – WHITE / PINK / SNARE / TONAL: FREQ, WIDTH, przy SNARE także ilość szumu.
  - **SAMPLE** – przeciągnij WAV na lane albo LOAD: START, TRACK (podąża za nutą, ROOT = nuta sampla), REV (od tyłu).
    Sample jest zapisany w projekcie i presecie.
- **PITCH**: kształt zjazdu FALL / S-CURVE / SLOW START / TWO STAGE, czas FREE albo zsynchronizowany
  z długością lane albo z siatką 1/16 – 1/2.
- WAV przeciągnięty na pusty obszar = nowy lane SAMPLE.

## Obróbka (ETAP 4, część 1)
- Każdy lane ma **własny łańcuch** (panel lane → zakładka **FX**): PRE EQ → DISTORTION → POST EQ → DISTORTION 2 → ASYM DRIVE → CLIPPER.
  Każdy etap ma swoje ON, klik w wiersz pokazuje jego gałki.
  - EQ: LOW (półka 100 Hz), środek FREQ / GAIN / Q, HIGH (półka 5 kHz).
  - DISTORTION: SOFT CLIP / HARD CLIP / SATURATION / WAVESHAPE / DRIVE + DRIVE / MIX / OUT.
  - ASYM DRIVE: DRIVE, EVEN (parzyste harmoniczne), OUT. CLIPPER: CEILING, KNEE.
- **KICK PROCESSING** (prawa kolumna) = obróbka całego kicka po zsumowaniu: EQ → DISTORTION → SATURATION → CLIPPER.
  Klik w kafelek otwiera jego gałki.

## Presety lane i kicki fabryczne (ETAP 4, część 2)
- **Preset lane** = jeden lane razem ze źródłem, pitchem, obwiednią, czasem i swoim łańcuchem FX.
  - Prawy klik na lane → **Save as lane preset...** (pliki `.4gl` w folderze `Lane Presets`).
  - **+ ADD LANE** otwiera menu: pusty lane (wybierasz źródło), **Factory lane presets** albo **My lane presets**.
- **Kicki fabryczne** (klik w nazwę presetu → **FACTORY**): zaakceptowane brzmienia starego 4GE odtworzone na lane'ach:
  HARDCORE – OPS 31, GABBER – Kick 8, MILLENNIUM – Lanes T – zbudowane na nowym DRIVE ENGINE (EUPHORIC i RAW wrócą z nowymi silnikami punchu).
  Każdy lane z tych kicków jest też osobnym fabrycznym presetem lane (np. sam TAIL z GABBER).
- Dopasowane automatycznie do starego 4GE (narzędzie `Tools/lane_fit.py`) – to przybliżenie, nie kopia 1:1. Oceniasz uszami.

## DRIVE ENGINE (ETAP 4, część 3 – nowy silnik)
- Tak jak w prawdziwych kickach hardstyle / hardcore: **lane'y z BUS = DRIVE są najpierw sumowane, a potem przesterowane RAZEM**
  (tok, zjazd, drugi ton i szum ścierają się w jednym przesterze). Lane z BUS = DRY (np. sub) omija silnik i zostaje czysty.
- Otwierasz go kliknięciem w kafelek **DRIVE ENGINE** w KICK PROCESSING – etapy pokazują się w dolnym panelu:
  IN / PRE EQ → DRIVE 1 (TUBE / SOFT / HARD / FUZZ / FOLD) → BETWEEN (EQ + low-pass) → COMPRESSOR → DRIVE 2 → ASYM / CLIP → POST EQ → OUT (+ OUT CLIP).
- Lane: przełącznik **BUS** (zakładka LANE), w PITCH nowe **HOLD** (trzyma wysoki ton przed zjazdem) i kształt **LINEAR**.

## Czego jeszcze nie ma
- Strony LANE / MASTER / VERSIONS / LIBRARY (później).
- Makra, wersje, eksport, presety lane ze starego 4GE.

## up4date
Na razie budowany tylko testowo (CI artefakt `4GE-v1-VST3-Windows`). Przy przełączeniu nowy 4GE
zastąpi stary jako aktualizacja 4GE, a stary zostanie jako **4GE OLD** (stare projekty dalej działają).

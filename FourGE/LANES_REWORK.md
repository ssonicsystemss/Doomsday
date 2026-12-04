# 4GE — REWORK ARCHITEKTURY NA LANE / CONSOLE (spec właściciela, 2026-11-28)

Zapisany słowo w słowo (skrót struktury); to jest nadrzędna specyfikacja przed dokładaniem kolejnych specjalnych systemów
("bass under tail", "crack under tail", "sub under body" ...). Plan wykonania: niżej, sekcja PLAN.

1. **Główna zmiana:** z „style automatycznie budują kicka” na modularny system warstw LANE. W LANES / CONSOLE użytkownik buduje
   kicka ręcznie z niezależnych elementów audio. Każda warstwa = osobny LANE (TOK, PUNCH, BODY, SUB, TAIL, BASS, SCREECH, CLICK,
   CRACK, NOISE, IMPACT ...). Nie wszystkie muszą być; można je dodawać, usuwać, kopiować, przesuwać, edytować niezależnie.
2. **Koniec ze sztywnym łańcuchem** TOK → PUNCH → BODY → TAIL → SUB → SCREECH. Zamiast tego LANE 1, 2, 3 ... – każdy niezależna
   warstwa na osi czasu.
3. **LANE ma:** TYPE, START, END / LENGTH, LEVEL, PAN, MUTE, SOLO, ENABLE, ENVELOPE, PARAMETERS + parametry swojego typu
   (np. PUNCH: START 0 ms, LENGTH 95 ms, LEVEL -1 dB, PITCH, DRIVE, BODY, ATTACK; BODY od 35 ms / 220 ms; TAIL od 100 ms / 650 ms).
4. **Graficzna oś czasu:** LANES jako osobne ścieżki audio na wspólnej osi (0 – 1000 ms), każdy element przesuwany niezależnie.
5. **Najważniejsza zasada:** warstwa nie jest przypisana do etapu kicka. SUB nie musi być częścią BODY; BASS, CRACK, TAIL = po prostu
   niezależne warstwy, bez specjalnych systemów SUB / BASS / CRUNCH UNDER TAIL.
6. **Silnik audio:** każdy LANE korzysta z odpowiedniego engine (TOK / PUNCH / BODY / TAIL / SUB / SCREECH / BASS ENGINE). Engine
   generuje wyłącznie swoją warstwę i nie może automatycznie tworzyć pozostałych.
7. **Mixer:** wszystkie LANE → LANE MIXER → KICK PROCESSING → OUTPUT; każdy LANE ma własny poziom.
8. **Style nie budują już kicka:** EARLY / MODERN / RAW / HARDCORE / GABBER / MILLENNIUM / UPTEMPO / EXPERIMENTAL = preset / DNA /
   starting template (np. 2016 RAW tworzy TOK, PUNCH, BODY, SUB, TAIL, CRACK, SCREECH z wartościami startowymi), potem użytkownik
   + BASS, + CLICK, + NOISE, - TOK, - SCREECH, MOVE TAIL, CHANGE SUB, DUPLICATE TAIL ... Styl nie może blokować użytkownika.
9. **HARDCORE ENGINE** (dziś generuje cały kick) → system modularny; HARDCORE zostaje jako preset / patch generator
   (NEW KICK → STYLE = HARDCORE → utworzenie LANE → parametry startowe); potem wszystkie LANE są zwykłymi, niezależnymi elementami.
10. **Przykład HARDCORE:** LANE 1 TOK, 2 PUNCH, 3 BODY, 4 SUB, 5 TAIL, 6 SCREECH; użytkownik dodaje 7 BASS, 8 CRACK, 9 CLICK.
11. **Dowolna liczba warstw**, wiele instancji tego samego typu (TAIL 1, TAIL 2, TAIL CRUNCH, SUB 1, SUB 2, BASS LOW, BASS MID,
    SCREECH 1, SCREECH 2). Nie wolno zakładać 1 × TAIL / SUB / SCREECH.
12. **DUPLICATE LANE:** TAIL 1 → DUPLICATE → TAIL 2, potem zmiana tylko TAIL 2.
13. **Envelope:** każdy LANE ma własną obwiednię amplitudy (min. ADSR albo punkty), działającą względem czasu LANE (START → END),
    nie całego kicka.
14. **Modulation lanes:** architektura gotowa na LANE, które nie grają, tylko sterują parametrami innych (TAIL CRUNCH / PITCH /
    FILTER / DRIVE / LEVEL MOD).
15. **AUDIO LANE vs CONTROL LANE:** audio = PUNCH / BODY / TAIL / SUB / BASS / SCREECH; control = steruje parametrem innego LANE.
16. **CONSOLE:** szybka edycja parametrów LANE bez osobnych okien (np. TAIL: START 120 ms, LENGTH 620 ms, LEVEL -2 dB, TYPE RAW,
    PITCH, CRUNCH, DRIVE, SCREAM, DENSITY, SPACE); LANE ma gałki obok swojej ścieżki.
17. **LANES = PATCH:** kick = KICK PATCH = lista LANE (TYPE, TIMING, ENVELOPE, PARAMETERS, PROCESSING); finalny kick = suma aktywnych LANE.
18. **Cel:** z „jaki typ kicka wybrał użytkownik → engine buduje kick” na „jakie elementy chce użytkownik → użytkownik buduje patch →
    4GE generuje każdą warstwę → mixer łączy warstwy”. Modularny system budowania kicka, nie generator gotowych kicków.
19. **Nie usuwać obecnych engine** (TOK / PUNCH / BODY / TAIL / SUB / SCREECH / RAW / HARDCORE / STYLE SYSTEM) – zmienić ich
    orkiestrację: engine = moduł generujący konkretną warstwę LANE (STYLE = RAW → TAIL LANE używa RAW TAIL ENGINE, PUNCH LANE RAW
    PUNCH ENGINE, SUB LANE SUB ENGINE).
20. **Najważniejsza zasada implementacyjna:** żaden engine typu STYLE / HARDCORE nie może być wymagany do działania po utworzeniu
    patcha. Style = generowanie startowego patcha, nie ciągłe sterowanie strukturą. PATCH = niezależny zestaw LANE.
21. **Model docelowy:** 4GE PATCH → LANE MANAGER → LANE (TOK / BODY / TAIL ...) → ich ENGINE → LANE MIXER → KICK PROCESSING → OUTPUT.
    Fundamentalna zmiana – wykonać przed dalszym dokładaniem specjalnych systemów.

---

## DECYZJE WŁAŚCICIELA (2026-11-28)
- **Stare projekty / presety mogą się zepsuć** – liczy się nowy system (nie trzeba trybu LEGACY ani konwertera).
- **16 slotów LANE** w kicku; podstawowe gałki każdego slotu są automatyzowalne w FL (START, LENGTH, LEVEL, PAN, MUTE, SOLO, ENABLE,
  ADSR, GROUP, 8 głównych gałek typu); rzadsze gałki typu tylko w stanie / presecie i przez makra / mod matrix.
- **Własny + grupy:** każdy LANE ma krótki własny łańcuch (DRIVE / FILTER / EQ), a LANE można wysłać do jednej z 4 GRUP z
  przesterem (np. millennium: szum „cz” + ton w jednej grupie = jeden wspólny przester), potem KICK PROCESSING.

## PLAN (kolejność budowy)
1. **Model + DSP (bez GUI):**
   - `Source/Lanes/LaneTypes.h` – rejestr typów LANE (id, nazwa, AUDIO / CONTROL, definicje parametrów typu: nazwa / zakres /
     default, 8 gałek „quick”).
   - `Source/Lanes/LaneState.h` – patch = child `LANES` w stanie (≤ 16 LANE: typ, nazwa, wszystkie parametry typu), undo, kopia
     dla audio bez locków (jak MODM).
   - Parametry slotów `ln1_* .. ln16_*` dopisane na końcu rejestru (core + 8 quick).
   - `Source/DSP/Lanes/LaneEngine.h` – na LANE: generator typu (osobna instancja engine), START / LENGTH, obwiednia ADSR względem
     LANE, LEVEL / PAN, własny łańcuch (DRIVE / FILTER / EQ), wysyłka do GRUPY 1-4 (DRIVE / CLIP), LANE MIXER → KICK PROCESSING
     (istniejący master: clip / dynamika / safety).
   - Engine: tryb LANES zamiast stałych części; INIT = pusty patch.
   - Pierwsze typy: SINE (SUB / BASS), NOISE, CLICK, TOK, HARDCORE (silnik 909 jako jedna warstwa), CLASSIC PUNCH.
   - RenderTest: każdy typ gra, START / LENGTH / ENVELOPE działają względem LANE, DUPLICATE = identyczny dźwięk, grupy, solo / mute.
2. **GUI:** LANES = oś czasu 0–1000 ms, ścieżki do przeciągania (start / koniec), + ADD (typ), DUPLICATE, DELETE, MUTE / SOLO,
   gałki zaznaczonego LANE obok; CONSOLE = paski LANE (typ, quick knobs, fader).
3. **Style = szablony patcha:** NEW KICK → STYLE tworzy LANE; HARDCORE / GABBER (Kick 8) / MILLENNIUM (ton + szum „cz” + CZ ROOM
   w jednej grupie + SUB + BASS) odbudowane jako patche.
4. **Reszta typów:** RAW / ZAAG / EXPERIMENTAL / PVC tail, SCREECH, CRACK, IMPACT, SAMPLE; CONTROL LANES (CRUNCH / PITCH /
   FILTER / DRIVE / LEVEL MOD innego LANE).
5. **Sprzątanie:** stare stałe części / style-routing wyłączone, strony GUI przepięte na LANE.

## STAN
- **Faza 1 (model + DSP) – zrobiona (2026-11-28):**
  - `Source/Lanes/LaneTypes.h` – typy: EMPTY / SINE / NOISE / CLICK / TOK / HARDCORE / CLASSIC PUNCH (APPEND ONLY), ich parametry
    (prefiksy rejestru: `ls_` / `lz_` / `clk_` / `tk_` / `hc_` / `cp_`) i 8 gałek QUICK; zakres CHOICE = 0..liczba opcji - 1.
  - Rejestr: `lanes_on` (tryb LANES: stałe części milkną), 16 slotów `ln<k>_*` (type, mute, solo, start, length, level, pan, attack,
    decay, sustain, release, pitch, drive, lowcut, highcut, group, q1..q8), 4 grupy `lg<n>_*` (drive, shape SOFT / HARD / TUBE / FOLD,
    asym, tone, level), parametry SINE `ls_*` i NOISE `lz_*`.
  - `Source/DSP/Lanes/LaneGen.h` (SINE / NOISE), `Source/DSP/Lanes/LaneEngine.h` (LANE MANAGER + MIXER + GRUPY, osobna instancja
    silnika na LANE, czas / ADSR względem LANE), `Source/DSP/EngineCook.h` (`cookHardcoreFrame` – jedno mapowanie hc_* dla starego
    toru i LANE).
  - `Source/Presets/LanePatch.h` – stan `LANES / LANE (slot)`: ADD / DUPLICATE / DELETE / CLEAR, `setValue` / `getValue` po ID
    (QUICK → gałka slotu, reszta → zapisane wartości), `toData` → audio (`dsp::Exchange`); procesor: `laneAdd` / `laneDuplicate` /
    `laneRemove` / `lanesClear` / `laneSet` / `laneGet` (1 krok undo).
  - RenderTest: blok LANES (pusty patch = cisza, SINE na nucie, START / LENGTH / ATTACK względem LANE, każdy typ gra, DUPLICATE =
    kopia, MUTE / SOLO, GRUPA, HARDCORE LANE = stary silnik (null -32 dB), stan + undo) + 14.11 dla `ln*` / `lg*`;
    CLI: `--midi - <mid> <bpm> lanes_on=1 +HARDCORE ln1_length=300 L1.hc_drop=20 +SINE ...`.
- **Dalej:** faza 2 – GUI (LANES = oś czasu, ścieżki, ADD / DUPLICATE / DELETE, gałki LANE; CONSOLE = paski LANE).
- **Faza 2 (GUI) – pierwsza wersja (2026-11-29):** `Source/GUI/LanePatchView.h` = MAIN w LANE MODE (włącznik `LANE MODE` w nagłówku,
  `lanes_on`): TIMELINE (ścieżki na osi czasu, przeciąganie klocka = START, krawędzie = LENGTH / START, RELEASE wyblakły, obwiednia w
  klocku, M / S), CONSOLE (pasek na LANE), INSPECTOR (TYPE / GROUP, 12 gałek LANE, 8 QUICK w jednostkach celu), GROUPS (4 × shape /
  drive / asym / tone / level), + ADD / DUPLICATE / DELETE / CLEAR. Przycisk widoku „Lanes” → „Timeline” (owner: „czemu są 2 zakładki
  lanes”). Preset „INIT - Lanes” (pusty). Eksport WAV i test presetów dostają dane LANES (`Snapshot::lanes`, `renderKick (..., laneData)`).
  + fala kicka z LANES nad osią czasu (WaveView::setLanes), ALL SETTINGS = wszystkie parametry silnika LANE (LaneParamPanel). Dalej: faza 3.

## DECYZJA WŁAŚCICIELA (2026-11-29): odchodzimy od starego modelu kicka, skupiamy się na LANES
- Nowe funkcje tylko dla LANES; stary model (stałe części TOK / PUNCH / BODY / TAIL / SUB + style-routing) nie jest dalej rozwijany.
- **FX i MOD per LANE** (owner: „łatwo przeskoczyć do okna modulacji i efektów danego lane”): w panelu LANE zakładki **LANE | FX | MOD**
  + przyciski FX / MOD na ścieżce. FX = własny rack każdego LANE: 6 slotów, typ w slocie (DRIVE / HARD CLIP / TUBE / FOLD / BITCRUSH /
  LOW-PASS / HIGH-PASS / BAND-PASS / EQ BELL / COMPRESSOR / REVERB / FAST DIST), 3 gałki + MIX, kolejność = slot (przenoszenie ↑ ↓).
  Parametry `ln<k>_fx<s>_type / _a / _b / _c / _mix` (automatyzowalne). MOD = sloty mod matrix z celem w tym LANE + dodawanie.
- **Stare silniki jako LANE (2026-11-29, owner: „w lanes musi być możliwość wykręcenia wszystkich rzeczy które wcześniej używaliśmy”):**
  typy RAW TAIL / ZAAG TAIL / EXP TAIL / PVC TAIL / ZAAG PUNCH / RAW PUNCH / SUB PUNCH / CRACK (ten sam kod: `DSP/EngineCook.h`
  `cookRawFrame` / `cookExpFrame` / `cookZaagFrame` / `cookPvcTailFrame` / `cookZaagPunchFrame` / `cookRawPunchFrame` / `cookCrackFrame`,
  wyciągnięte z `Engine::cook`). LANE stereo (łańcuch, FX, grupy). PVC TAIL w LANE: źródło KICK BODY = SINE (LANE nie ma szyny BODY).
  FX: typ DIST (POOL) = `dist::transfer` strony DIST (9 krzywych). Dalej: CLASSIC KICK (cały dawny kick w jednym LANE: SCREECH / SMP /
  LAYERS / OSC / generatory części) - ZROBIONE: typ CLASSIC KICK = wewnętrzny `Engine` (`Engine::mixClassic`) gra własne
  klasyczne parametry wtyczki (strony Synthesis / Processing / Modulation), START / LEVEL / PAN / ADSR / MUTE / SOLO LANE, przed masterem;
  gra pierwszy LANE CLASSIC; bez racka FX / grup (ma swoje strony DIST / EQ / DYN). Null vs stary kick -22.5 dB (DC 5 Hz dwa razy).
- **2026-11-29 (owner: „ma zostać samo lane mode”, „variation nie działa”, „mod w lane nie działa”, „stare presety przekonwertuj”, „lane mode
  w pełni funkcjonalne”):**
  - TYLKO LANE MODE: brak przełącznika; `GeProcessor::ensureLaneMode()` (edytor) – INIT = pusty patch, każdy stary preset / projekt =
    `convertOldKick()`: natywne LANE → jeśli null gorszy niż -20 dB: silniki jako PART LANE → jeśli dalej: jeden CLASSIC KICK. Wszystkie 75
    presetów fabrycznych < -20 dB (46 jako LANE, 29 jako CLASSIC KICK; test).
  - LANE CLASSIC (KICK / PUNCH / BODY / TAIL / SUB (CLASSIC) / SCREECH / SAMPLES + LAYERS): wewnętrzne silniki (4), RAW na nadpróbkowanej
    szynie PRZED wspólnym master clip / global chain / shaper (jak stary kick); SUB i cały CLASSIC KICK za clipem. Typ CRUNCH (sam crunch RAW).
  - VARIATION w LANE: `kv::mutateLanes` (rola LANE → gen), kandydaci renderowani z LANE.
  - MOD: zakładka wraca (pasek na żywo), domyślnie LFO 1 50 % na pierwszej płynnej gałce. ASSIGN TO KNOB (prawy klik w ALL SETTINGS):
    dowolna wartość silnika na K1..K8 (`lanepatch::assignQuick`, stan „q<n>”, `SlotData::qOv`).
  - Procesor ~1.6 MB: RenderTest sam podnosi stos do 1 GB (re-exec).
  - Dalej: menu „+ Add lane” po rolach z szablonami, STYLE = szablon LANE, RANDOMIZE + makra na LANE, KICK END / HUMANIZE / LENGTH.
  - **Zrobione (ten sam dzień):** „+ Add lane” po ROLACH z szablonami (`lanepatch::templates()` / `addTemplate`), STYLE w LANE MODE =
    styl → `convertOldKick()` (podgląd gra styl), RANDOMIZE w LANE MODE = `kv::randomizeLanes` (DNA: KEEP zostaje), MAKRA na LANE (IMPACT /
    BODY / TAIL / WEIGHT / SCREAM = poziom roli +6 dB, GRIT = drive +18 dB, PITCH = +12 st, CHAOS = dryf na uderzenie; `lanes::roleOf`),
    KICK END = NOTE (`LaneEngine::noteOff`, CLASSIC: `release`), HUMANIZE / velocity jak w starym kicku. RenderTest: `main` mały,
    ciało testów w `realMain` (ramka > 8 MB).
- **2026-11-30 (owner: „wszystko ma być responsywne z lanes”):**
  - STRONY EFEKTÓW NA LANE: DIST / FILTER (SCREECH) / EQ / COMP mają lokacje „LANE 1..16” (dopisane na końcu list: dist LocLane1 = 14,
    m06 / tone LLane1 = 15, dyn LLane1 = 16). `Engine::laneModules` gra moduły stron na buforze danego LANE (render → moduły → mix / grupy).
    Zakładka FX: przyciski „+ Dist / Filter / EQ / Comp page” (`lanepatch::addModuleToLane`) i linia „pełne strony efektów na tym LANE”.
  - MOD PAGE: menu celów ma sekcję LANES (dla każdego użytego LANE: rdzeń, K1..K8 z nazwami, gałki FX) + LANE GROUPS.
  - ENV na LANE: zakładka ENV = rysowana obwiednia AMP (zastępuje ADSR) i PITCH (±24 st), czas = długość LANE, stan „envAmp” / „envPitch”.
  - STEREO per LANE: typ FX **STEREO** w racku LANE (WIDTH 0..200 % M/S, HAAS 0..20 ms, MONO BELOW 20..500 Hz), działa na L / R po racku.
  - SCOPY stron DIST / EQ / COMP renderują LANE (`Request::lanes`, odświeżenie po `laneVersion`), nie stary kick.
- **2026-11-30 (owner: „zrób żeby wszystko działało na lanes”):**
  - LANE CLASSIC (CLASSIC KICK / PUNCH / BODY / TAIL / SUB (CLASSIC) / SCREECH / SAMPLES + LAYERS) = źródło LANE jak każde inne:
    wewnętrzny silnik daje surowy blok (`LaneEngine::setExternal`), a LANE robi resztę – ADSR / rysowany AMP, drive / cuty, rack FX + STEREO,
    LEVEL × velocity, moduły stron na LANE k, PAN / GRUPA, MUTE / SOLO. SUB (CLASSIC) i CLASSIC KICK wychodzą ZA master clipem
    (`postL / postR`), chyba że idą do GRUPY. Makra GRIT / poziomy ról / CHAOS nie działają podwójnie (silnik klasyczny gra je sam). Do 4 LANE CLASSIC.
    Konwersja starych presetów dalej 75 / 75 < -20 dB.
  - STRONA STEREO na LANE: LANE używa jednostki swojej ROLI (PUNCH / BODY / TAIL, SUB = WEIGHT, TEXTURE = SCREECH), każdy LANE swój stan
    (`Engine::laneSpc`); LANE CLASSIC ma jednostki swoich części w silniku klasycznym. Strona pokazuje kolumnę LANES (które LANE używają jednostki).
  - STRONA ENVELOPES: lista EDIT (CLASSIC PARTS / LANE k): LANE = rysowany AMP (zastępuje ADSR) i PITCH (±24 st) + gałki START / LENGTH / ADSR /
    LEVEL / PITCH; strona otwiera się na pierwszym LANE. `lanepatch::laneEnvShape` = wspólny kształt dla zakładki ENV i strony.
  - OSC / LAYERS / SCREECH / SAMPLES: linia w nagłówku „LANES: ... play in lane k” albo „no lane plays ...” + przycisk dodający LANE, który gra tę stronę
    (OSC → TAIL (CLASSIC), routing OSC do części; LAYERS / SAMPLES → SAMPLES + LAYERS; SCREECH → SCREECH).
  - Dalej: KICK ANALYSIS `suggest` zmienia klasyczne parametry (nie LANE); scope SCREECH (filtr + sam screech) dalej klasyczny.
- **2026-12-01:** KICK NOTE nad falą (owner: „brakuje możliwości wyboru nuty kicka do exportu”): lista C0..B2 w `WaveView` → `GeProcessor::setKickNote`
  (`auditionNote`, atomic, zapisany w projekcie jako `kickNote`); drag WAV gra na tej nucie i ma ją w nazwie („4GE Kick C2.wav”), EXPORT / odsłuch
  też. CONSOLE: pasek kanału pokazuje tyle gałek, ile się mieści (wcześniej 6. gałka wchodziła na GROUP).
- **2026-12-01: STICK TO** (owner: „blokowanie fragmentów na wybranej nucie – STICK TO, lista nut, przycisk wł / wył”): parametry `ln<k>_stick` +
  `ln<k>_stick_note` (C0..B4, domyślnie G1; dopisane na końcu rejestru). ON = LANE gra na swojej nucie, niezależnie od nuty z MIDI
  (`LaneEngine` hz / CLASSIC: nuta silnika wewnętrznego); PITCH LANE i makro PITCH dalej przesuwają. Panel LANE: przycisk STICK TO + lista;
  nazwa LANE pokazuje „@C2”. DELETE czyści, DUPLICATE kopiuje (teraz też rack FX - wcześniej DELETE zostawiał stary rack w slocie).

## REVERSE BASS lane (owner 2026-12-04: "wazne zeby wprowadzic reverse bass do 4ge", no sequencer for now)
- Type `ReverseBass` (appended, laneTypes "REVERSE BASS"), params `rb_*` (appended after the STICK TO block), engine `DSP/Tone/ReverseBass.h`
  (the RE4GE synth source + phase warp + unison / width above 350 Hz + drive / clip / bite / high cut + clean sub on the note, LR24 crossover).
- Length = beats on the tempo: `LaneEngine::setTempo` (Engine passes `tempo()`), `rb_length` 1/4 / 1/2 / 1 / 2 beats / LANE LENGTH; the END OF THE NOTE
  cuts it whatever KICK END is (owner 2026-12-04: `LaneEngine::noteEnd` -> `noteEndMs`, called from `Engine::release` on every last note-off; the lane RELEASE fades it); the LENGTH knob is dimmed while synced (`LanePatchView::syncLengthKnob`).
- Envelope on the beat (DELAY % / SWELL % of the rest + CURVE / DECAY to SUSTAIN / GAP before the kick, cosine fade), before the drive.
- Defaults = the owner's RE4GE preset OWNER - 1 / 2 (BOUNCE -24 st, TUNE +12, ~140 ms late swell, decay to 40 %, TUBE ~15 dB + ASYM 0.3 + CLIP 65 %,
  bell +8 dB at 2 kHz, SYNC warp 0.17) and the 28 % start (LESSONS).
- Templates: REVERSE (default / later 38 % / clean). Test: "LANES: REVERSE BASS ..." + `lanes_reverse_bass_150bpm(_solo).wav`, `gui_lanes_reverse_bass.png`.
- LAYER 2 = BASS (owner 2026-12-04 "reverse jeszcze 2 layer powinien miec basowy"): `rb_b_level / wave / oct / drive / tone / follow`, a warm mono bass on the
  note under the main layer, same envelope, drive -> low-pass -> above the SUB CUT; QUICK knob 8 = BASS LAYER LEVEL (WIDTH moved to All settings).

## OSC lane (owner 2026-12-04 "zwykly osc do lane i chce zeby z niego można było wykrecic wszystko co już mamy") - UI rework step 2
- Type `Osc` (appended, laneTypes "OSC", role TAIL), params `lo_*` (appended after `rb_b_follow`), DSP `DSP/Lanes/OscLane.h`: pitch START / HOLD /
  TIME / CURVE / END (laneFall), WAVE morph sine / tri / saw (PolyBLEP) / square + PW (PolyBLEP), WARP = phase distortion, FM (sine, RATIO x pitch,
  index fading over FM DECAY), NOISE (band-pass, fading), UNISON 1/3/5/7 + DETUNE + WIDTH, SUB (sine an octave down), DRIVE (tanh).
- The chain = the lane FX rack: `LaneTemplate::fx` (new optional member: { type, A, B, C, MIX } per slot from slot 1) sets it from a template.
- Templates OSC: plain / HARDCORE / RAW / ZAAG / SUB. OSC - HARDCORE vs the HARDCORE lane (DOOMSCOPE): band shares within ~2 pp, centroid 123 vs 120 Hz,
  crest 4.6 vs 10.6 dB (OSC denser). The old engine lanes stay until the owner hears OSC match them.
- Test "LANES: OSC ..." (drop onto the note, every lo_ control min vs max on a patch where each matters, every OSC template plays) +
  `lanes_osc_<n>_<template>.wav` (A/B with the HARDCORE lane).
- Next (step 3-5): SYNTHESIS / PROCESSING / MODULATION pages per lane (+ OPEN IN ... buttons in the lane window).

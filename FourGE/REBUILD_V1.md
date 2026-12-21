# 4GE v1.0 – PRZEBUDOWA (właściciel, 2026-12-20)

**Nadrzędna specyfikacja: `REBUILD_SPEC_V2.md` (spec właściciela V2, słowo w słowo).** Ten plik = jak ją wykonać + dane, które już mamy.

Owner: „musimy zbudować 4GE od nowa, żeby wszystko było jak należy”. Odpowiedzi właściciela:
- co boli: **bałagan w GUI** (15 stron, dwa światy naraz: stary kick z częściami i LANES);
- jak: **nowy szkielet** – nowa wtyczka zbudowana wokół LANES, sprawdzone kawałki DSP przeniesione tam, gdzie pasują;
- stare projekty / presety: **nie muszą się otwierać** w nowej wersji;
- „posiłkuj się danymi, które dostawałeś” – plan stoi TYLKO na tym, co właściciel już dał (spisane niżej, ze źródłem);
- „w updaterze niech to będzie update do 4GE” – w up4date to dalej **4GE** (ten sam wpis, ta sama paczka `4GE.vst3`), nie nowy produkt.

## 1. Na czym stoimy (dane od właściciela)

| Temat | Decyzja / dane | Źródło |
|---|---|---|
| Model kicka | Kick = PATCH = lista LANE, każdy LANE = niezależna warstwa na osi czasu (typ, START, LENGTH, LEVEL, PAN, MUTE / SOLO, obwiednia, parametry typu, łańcuch). Bez sztywnego TOK → PUNCH → BODY → TAIL. Wiele instancji tego samego typu. Style = startowy patch, nigdy nie sterują strukturą. | LANES_REWORK.md 1–21 |
| Liczba LANE | 16 slotów, podstawowe gałki automatyzowalne w FL | decyzja 2026-11-28 |
| Łańcuch LANE | własny krótki łańcuch + rack FX 6 slotów + 4 GRUPY z przesterem (np. „cz” + ton w jednym przesterze) → KICK PROCESSING → OUTPUT | 2026-11-28 / 11-29 |
| FX / MOD per LANE | „łatwo przeskoczyć do okna modulacji i efektów danego lane” | 2026-11-29 |
| Tylko LANES | „ma zostać samo lane mode” – stary model kicka NIE wraca | 2026-11-29 |
| Okno LANE | dwuklik = okno lane nad lanes, nazwa (dwuklik) i kolor lane, krótkie podpisy gałek | 2026-12-04 |
| STICK TO | lane na swojej nucie, lista nut, wł / wył | 2026-12-01 |
| OSC lane | „zwykły osc do lane, z niego wykręcić wszystko co już mamy” | 2026-12-04 |
| MAKRA | **nowe 8 (spec V2 10):** PUNCH, BODY, TAIL, GRIT, SCREAM, MOVEMENT, DENSITY, SPACE – przypisanie do wielu parametrów (MIN / MAX, kierunek, odwrócenie, krzywa). Makro dalej nie zapisuje wartości bazowej. (Zastępuje IMPACT … CHAOS z RULES.md 1.) | spec V2 10, RULES.md 2 |
| Bez atrap | każda widoczna kontrolka zmienia dźwięk; DSP / GUI / pliki osobno | RULES.md 4 |
| REVERSE BASS | jest w 4GE jako lane (nowsza decyzja niż RULES 5), ucina się na końcu nuty w piano rollu | 2026-12-04 |
| Wygląd | clean console, „nie AI slop”, płaskie panele, kolor tylko na danych, Michroma + Barlow, CAPS + skróty producenckie, bez zdań na ekranie (tooltipy + INFO LINE), nawigacja na górze, siatka 8 px | Design/GUI_V2.md, LESSONS 2026-11-19 |
| Mało stron | „zbyt wiele zakładek = nieczytelne”: główny ekran + makra muszą wystarczyć do większości pracy | LESSONS |
| Nowe GUI | najpierw makiety PNG (3 układy), właściciel wybiera, potem kod | LESSONS 2026-11-19 |
| WARIACJE | **bez RANDOMIZERA i bez DNA (spec V2 14):** VERSIONS A / B / C, SCULPT, MUTATE (kontrolowany), VARIATION (zachowuje wybrane cechy), HUMANIZE, MORPH. Z dawnego KICK VARIATION zostają pomysły kłódki (zostaw wersję) i dyskietki (zapisz wersję). | spec V2 14, 2026-12-04 |
| Klawiatura | dawne C2 gra na C4 (+24) | 2026-12-04 |
| KICK NOTE / drag WAV | wybór nuty do eksportu, drag WAV z nazwą nuty | 2026-12-01 |
| Presety | `Dokumenty\4GE\Presets` | 2026-12-04 |
| Stabilność | crash FL przy zamykaniu okna (kolejność attachmentów), zacinanie FL przy otwieraniu (ciężka praca w ukrytych stronach) – od pierwszego dnia `--guistress` + `--openbench` | LESSONS 2026-11-24, 12-03 |
| Test w kontekście | kicki w „EVERYBODY SCREAM” (150 BPM, wszystkie na D1, czysty mix) | CLAUDE.md, 2026-12-04 |

### Brzmienia już zaakceptowane (przenosimy 1:1, null-test przeciw staremu 4GE)
- HARDCORE „OPS 31” (z jednej referencji): „w miarę podobnie”, warianty 2 / 3 najlepsze.
- GABBER (Kick 8): „git wyszedł”.
- EUPHORIC trzask ze źródła: „no kurwa mamy to”.
- MILLENNIUM: CZ ROOM (PUNCH, mix 0.8, decay 300, size 0.7, high cut 3 kHz, hold 120, rel 80) + PRE NOISE „cz”.
- ZAAG (kaskada z tutorialu właściciela), RAW PUNCH / CRACK, CLASSIC PUNCH (EARLY, 20 referencji), REVERSE BASS (OWNER 1 / 2 z RE4GE).
- Referencje do porównań: 3 ciężkie kicki właściciela `Tests/presets/owner_heavy/` (qulq / qulqq / qulqqq).

## 2. Czego NIE przenosimy
- Stary kick z częściami, lane'y CLASSIC, konwerter starych presetów, `tail_engine`, STYLE routing, 15 stron starego GUI, RANDOMIZE, DNA.
- Stary rejestr (5000+ parametrów): nowy od zera (X-macro, APPEND ONLY od pierwszego commitu).
- **„Typ lane = silnik” (HARDCORE / RAW TAIL / ZAAG TAIL …)**: w V2 lane ma **źródło** (909 / BD / SINE / HYBRID / NOISE / SAMPLE) + pitch engine +
  stały łańcuch obróbki, a nazwa lane jest dowolna. Stare silniki nie są typami lane – ich zaakceptowane brzmienia odtwarzamy jako PRESETY lane
  (źródło + łańcuch) i sprawdzamy null / DOOMSCOPE + Twoim uchem. Kod DSP przenosimy tylko jako klocki (np. 909 / BD ze starego HARDCORE,
  CRACK REVERB, przestery, PolyBLEP / unison z OSC lane).

## 3. Ekrany (spec V2 16: 7 elementów, nie wszystko na jednym ekranie) – 5 zakładek, makiety w `Design/v1/`
1. **KICK** = LANE EDITOR (lista + timeline) ↔ CONSOLE, fala z krzywą pitch, 8 MAKR, MASTER. Dwuklik na lane = LANE CONTROLS.
2. **LANE** = LANE CONTROLS + SOURCE EDITOR + PROCESSING jednego lane: GENERAL (z PHASE / POLARITY), SOURCE, PITCH, obwiednie (AMP / PITCH / FILTER,
   punkty + krzywe), łańcuch PRE EQ → DIST → POST EQ → DIST 2 → ASYM → CLIPPER (każdy etap wł / wył), SYNC, MONITOR przed / po obróbce.
3. **MASTER** = GLOBAL MIXER (sumowanie, grupy) + KICK PROCESSING (global EQ / dist / saturation / clip / głośność).
4. **VERSIONS** = VERSIONS A / B / C, SCULPT, MUTATE, VARIATION, HUMANIZE, MORPH, przypisanie MAKR.
5. **LIBRARY** = presety (kick / lane / łańcuch / źródło / makra) + EXPORT (kick / lane / stemy, z global processing lub bez). SETTINGS = okienko z ikony.

## 4. Lane (spec V2 2–7)
- AUDIO LANE (źródło → pitch → obwiednia → łańcuch → wyjście) i CONTROL LANE (obwiednia / RISE → wybrane parametry innych lane).
- Czas: SYNC FREE / BPM (1/16 … 1 BAR + start w %) / NOTE (NOTE OFF przychodzi później – lane czeka i przedłuża, nigdy nie zgaduje długości
  przy NOTE ON) / LANE SYNC (do innego lane; np. CRACK BODY LINK).
- PITCH: START / END / RANGE / CURVE (też własna) / TIME, tryb CONSTANT KEY albo FOLLOW MIDI.
- Liczba lane: **32 sloty** (decyzja właściciela 2026-12-20): 32 stałe zestawy parametrów, stabilne ID, dodanie / usunięcie lane nie przesuwa
  automatyzacji, nieużyte sloty nieaktywne; grupowanie i zwijanie lane w GUI.

## 5. 4GE w up4date (update, nie nowy produkt)
- Nowa wtyczka buduje się jako **`4GE.vst3`** (nazwa w FL „4GE”) i trafia do tego samego wydania `4ge-latest` / `4GE-VST3-Windows.zip`
  → up4date pokazuje ją jako zwykły update 4GE, bez zmian w up4date.
- Nowy kod wtyczki (stare projekty jej nie otwierają – zaakceptowane). Żeby stare projekty dalej grały: ostatni stary 4GE jako **„4GE OLD”**
  (ten sam kod `Fg5K`, stare DSP / ID / presety bez zmian, bez konwersji do LANES) w tej samej paczce – **decyzja właściciela 2026-12-20**.
  Test: prawdziwa sesja FL z automatyzacją i presetem starego 4GE musi grać na „4GE OLD” (`sonic-toolbox` bugs: FL szuka VST3 po class ID).
- Przełączenie CI na nową wtyczkę dopiero po etapie 4 spec (CORE + LANES + źródła + obróbka) i `--guistress` / `--openbench`; do tego czasu
  up4date dostarcza obecny 4GE.

## 6. Kolejność budowy = ETAPY 1–9 ze spec V2 18
0. Makiety (ten commit) → wybór układu KICK.
1. CORE: nowy folder `FourGE1/` (do przeniesienia na `FourGE/`, gdy zastąpi stary), `doomsday_plugin` NAME "4GE", nowy kod, rejestr, MIDI
   (klawiatura +24 jak teraz), routing, stan PATCH, undo, testy `--guistress` / `--openbench` od pierwszego dnia.
2. LANE SYSTEM: add / delete / duplicate / rename / move / enable, MUTE / SOLO, START / END / LENGTH, AHDSR + graficzna obwiednia.
3. SOUND ENGINES: 909, BD, SINE, HYBRID, NOISE (+ tonalne: snare +14 st, white noise), SAMPLE, pitch engine.
4. PROCESSING: łańcuch lane + global. Tu odtwarzamy zaakceptowane brzmienia (HARDCORE OPS 31, GABBER Kick 8, EUPHORIC trzask,
   MILLENNIUM CZ ROOM, RAW CRACK) jako presety lane – A/B z obecnym 4GE.
5. SYNC: BPM / NOTE / LANE / FREE, RISE (CONTROL LANE), TAIL SYNC, NOTE OFF. **RISE + CONTROL LANE done 2026-12-21 (`CONTROL_LANES.md`).**
6. MACROS + ASSIGNMENT. 7. ~~STYLE~~ – **SKREŚLONE (właściciel 2026-12-20: „nie ma sensu do styli przypisywać”)**: 4GE v1 nie ma stylów ani gatunkowych projektów startowych; kick buduje się z lane'ów, presetów i makr. 8. VERSIONS / SCULPT / MUTATE / VARIATION / HUMANIZE / MORPH. **VERSIONS + MORPH done 2026-12-21 (`VERSIONS.md`); reszta do ustalenia z właścicielem.**
9. UI dopieszczone, CPU, stabilność, presety, eksport, testy w FL (długości nut, polifonia, sync) → build testowy → „EVERYBODY SCREAM” → up4date.

## 7. Pytania otwarte
- Układ ekranu KICK: A TIMELINE / B CONSOLE / C SPLIT (makiety).
- (rozstrzygnięte 2026-12-20: 32 lane, 4GE OLD tak, REVERSE BASS = preset LANE bez osobnego silnika)
- 4MULA – odłożone.

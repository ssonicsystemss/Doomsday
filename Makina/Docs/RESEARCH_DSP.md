# MÁKINA – research DSP i brzmienia (RESEARCH_DSP.md)

Wersja 0.3, 2026-12-26. Autor: Claude (DSP). Parametry: [PARAMS.md](PARAMS.md).

**Co nowego w 0.3:** pierwsza referencja pito zmierzona i odtworzona (rozdz. 11.4). Obaliła część wcześniejszych hipotez o pito.

**Co było nowe w 0.2:** decyzje właściciela (rozdz. 16), zakres od klasyki 1995–2005 do współczesnej Mákiny, działający prototyp silnika (rozdz. 11.3).
Repozytorium czytane w stanie commita `2153fba` (2026-12-24).

## Jak czytać ten dokument

| Oznaczenie | Znaczenie |
|---|---|
| **[Ź]** | informacja ze źródła, numer w nawiasie odsyła do rozdz. 18 |
| **[P]** | mój pomiar na kodzie z repo na sygnale syntetycznym albo na referencji pito 01 |
| **[H]** | hipoteza do sprawdzenia uchem właściciela i na referencjach |
| **[W]** | moja propozycja projektowa |
| PEWNE / PRAWDOPODOBNE / NIEPOTWIERDZONE | poziom pewności |

**Nie analizowałem żadnego utworu Mákina.** Zmierzyłem jedno pojedyncze brzmienie od właściciela (pito 01, rozdz. 11.4). Każdy inny opis barwy w liczbach to hipoteza startowa, chyba że ma znacznik [Ź] albo [P].

---

## 1. Podsumowanie na jedną stronę

**Co robimy.** Wyspecjalizowany syntezator do pitos, leadów, hooverów i basu na off-beat. Nie „4TUNE w innym kolorze”.

**Pierwsze brzmienie do dopracowania: PITO**, gdy właściciel dostarczy referencje WAV. Do tego czasu rozwijane są pozostałe moduły. Wymaga najmniej (jedna piła i dobry ruch wysokości), a jednocześnie wymusza zbudowanie najważniejszego nowego klocka: gestu wysokości THROW. Ten sam klocek przyda się potem w hooverze i basie.

**Trzy rzeczy, które zmieniły mój pogląd w trakcie researchu:**

1. **Nie ma dowodów na „kanoniczny sprzęt Mákiny”.** Jedyny potwierdzony zestaw, jaki znalazłem, to wczesny sprzęt Ruboya: Atari z Cubase, Korg M1, Kurzweil K2000 i Roland SH-101 [Ź1]. Dla Alpha Juno, JP-8000, Virusa i Supernovy nie znalazłem źródła, które łączyłoby je z konkretnym producentem Mákiny. Traktujemy je jako dobre wzory techniczne, nie jako fakt historyczny.
2. **Pito to nie supersaw.** Producent z forum Makina Mania opisuje klasyczne pito jako jedną piłę z obwiednią wysokości. Kilka rozstrojonych głosów daje według niego odmianę w stylu jumpstyle [Ź2]. Referencja właściciela pokazuje drugą budowę: dwa czyste tony i ciche piły pod spodem [P].
3. **Bas wymaga pracy z tempem, nie tylko z barwą.** Japoński tutorial J-Makina pokazuje ręczne przycinanie sampli basu do BPM i skracanie nut, żeby nie wchodziły na kick [Ź3]. To problem, który wtyczka może rozwiązać sama.

**Architektura w skrócie [W].** 2 oscylatory + sub + szum → drabinka lub SVF → przester → EQ → chorus / delay / pogłos. Do tego moduły THROW, BOUNCE i DENSITY. 128 parametrów w MVP, 188 w V1.

**Co znalazłem w obecnym kodzie [P].** Testy repo przechodzą, ale nie obejmują kilku spraw ważnych dla nowego silnika:

- dźwięk 4TUNE z szybką obwiednią wysokości zależy od rozmiaru bufora,
- dwa rendery z losową fazą po `reset()` nie są takie same,
- tryb MONO klika przy powtórzonej nucie na sinusie,
- latencja oversamplingu nie jest zgłaszana do FL.

Nowy silnik nie może tego powtórzyć. Szczegóły są w rozdz. 7.

**Największe ryzyko.** Słowo „pito” bywa używane szeroko: także dla Newstyle [Ź4], a w Japonii podobną rolę ma „kyui-kyui”, czyli screech [Ź5]. Właściciel opisał cel: wysokie, piszczące, agresywne i sprężyste brzmienie klasycznej hiszpańskiej Mákiny. Referencje WAV dostarczy później.

---

## 2. Gatunek

### 2.1. Historia

| Fakt | Pewność | Źródło |
|---|---|---|
| Korzenie sięgają Walencji lat 80. („bakalao”). Wpływy: EBM, synth-pop, dark wave, new beat, techno industrialne, acid house. | PRAWDOPODOBNE (źródła społecznościowe, zgodne) | [Ź6][Ź7] |
| Styl przekształcił się i rozwinął w Katalonii. Kluby: Chasis, Pont Aeri, Scorpia, Nau B-3, Xque i inne. | PEWNE | [Ź6][Ź8] |
| W drugiej połowie lat 90. katalońskie brzmienie zbliżyło się do hard trance i happy hardcore. | PRAWDOPODOBNE | [Ź6] |
| Katalońskie kluby poranne zamknięto decyzją władz 31 lipca 1994. | PRAWDOPODOBNE | [Ź9] |
| „Flying Free” (Pont Aeri Vol. 4) wyszło 6 maja 1999 w Bit Music i otworzyło okres dużego sukcesu komercyjnego. | PEWNE co do wydania | [Ź10][Ź9] |
| Lata 2003–2005 opisuje się jako zmianę kierunku, a w 2005 Ruboy wrócił do tradycyjnej Mákiny. | PRAWDOPODOBNE | [Ź7] |
| Skudero grał pierwszą nocną sesję w Pont Aeri 5 listopada 1994. | PRAWDOPODOBNE (forum) | [Ź11] |

**Sprzeczność w źródłach:** otwarcie Pont Aeri datowane jest na grudzień 1991 albo grudzień 1992. Nie rozstrzygam. Dla projektu nie ma to znaczenia.

### 2.2. Odmiany

| Odmiana | Co wiemy | Wniosek dla syntezatora |
|---|---|---|
| **Hiszpańska, lata 90.** | Buenri opisuje ją jako mocną, szybką i jednocześnie bardzo melodyjną. W sesjach grano nawet czterdzieści płyt na godzinę [Ź12]. | Brzmienie ma być rozpoznawalne od razu, bez długiego rozwijania [H]. |
| **Hiszpańska, 2000–2010** | Szczyt popularności około 1999–2002, potem próby zmiany i powrót do tradycji [Ź7]. | Potrzebne są dwa bieguny: suchy, wąski oraz szerszy, gęstszy [W]. |
| **UK Makina** | Szkoccy i angielscy DJ-e sprowadzali płyty od końca lat 90. Centrum był klub The New Monkey w Sunderlandzie (1999–2006). Znak rozpoznawczy to MC [Ź13][Ź14]. | Lead musi zostawiać miejsce na głos: kontrola 1–4 kHz [H]. |
| **Japonia** | M-Project i DJ Depath działają jako duet od 2007, od 2008 z kontraktem Bit Music [Ź15]. Japońskie opisy podkreślają melancholijne melodie [Ź16]. | Dobre źródło współczesnych technik, bo tutoriale są otwarte. |
| **Współczesna** | Producent Fires wymienia Sylenth1, Spire, Serum, DUNE 3, Synth1 i JP6K. W 2022 udostępnił 80 presetów Makina do Vital [Ź2]. | Konkurencją są ogólne synty z presetami. Nasza przewaga to specjalizacja. |

### 2.3. Cechy muzyczne

| Cecha | Wartość | Pewność |
|---|---|---|
| Tempo | 150–180 BPM [Ź17][Ź18]. DJ Mag podaje 150–190 [Ź19]. Tutorial J-Makina używa 175 [Ź3]. | PEWNE jako zakres |
| Rytm | Cztery na cztery, clap zwykle razem z kickiem [Ź3]. | PRAWDOPODOBNE |
| Lead | Jasny, melodyjny, skaczący na off-beat. Nazywany „Makina Lead”, a w Anglii „NE Lead” [Ź18]. | PRAWDOPODOBNE |
| Bas | Między kickami, krótki. Dwa opisy mówią, że gra wyżej niż w pokrewnych gatunkach [Ź20][Ź21]. | PRAWDOPODOBNE |
| Kick | Zwarty. M-Project udostępnił swój kick z około 2000 roku z uwagą, że sam jest słaby i zyskuje dopiero z mocnym basem [Ź3]. | PEWNE dla tego przykładu |
| Harmonia | Melancholia, wpływ niemieckiego trance, czasem skala hiszpańska [Ź16]. | PRAWDOPODOBNE |

**Czasy, z których wynikają długości nut:**

| BPM | Ćwierćnuta | Off-beat zaczyna się po | Szesnastka |
|---|---|---|---|
| 160 | 375,0 ms | 187,5 ms | 93,8 ms |
| 170 | 352,9 ms | 176,5 ms | 88,2 ms |
| 175 | 342,9 ms | 171,4 ms | 85,7 ms |
| 180 | 333,3 ms | 166,7 ms | 83,3 ms |

Bas off-beat ma więc tylko około 167–188 ms do następnego kicka. Release dłuższy niż 20–30 ms zaczyna na niego nachodzić.

### 2.4. Powiązania z innymi gatunkami

- **Hard trance:** melodia, obwiednia filtra, delay.
- **Happy hardcore / bouncy techno:** skaczący off-beat i pogodne progresje.
- **Eurodance:** refreny i wokale. Discogs notuje, że „Flying Free” korzysta z melodii „Zauberflöte” T.B.R., a wersja instrumentalna zawiera sample z Leili K [Ź10].
- **Hardcore i rave:** hoover, stab, szybkie tempo.

### 2.5. Producenci: co potwierdziłem

| Producent | Ustalenia | Sprzęt i techniki |
|---|---|---|
| **DJ Ruboy** (Rubén Moreno) | Współautor i współproducent „Flying Free” [Ź10]. Pracował z Gerardem Requeną, potem w swoim studiu i u Buenriego [Ź1]. | Atari + Cubase, Korg M1, Kurzweil K2000, SH-101 [Ź1]. **Źródło nie mówi, który sprzęt zagrał w jakim utworze.** |
| **Pastis & Buenri** | Duet, rezydenci Xque [Ź22]. Buenri dzielił studio z Cesarem Benito, razem jako Alkhemiens [Ź11]. | NIEPOTWIERDZONE |
| **DJ Skudero** | Współautor „Flying Free” [Ź10], rezydent Pont Aeri [Ź11]. | NIEPOTWIERDZONE |
| **Xavi Metralla** | Współproducent Pont Aeri Vol. 4 [Ź10], autor „Typhon” [Ź23]. | NIEPOTWIERDZONE |
| **DJ Konik** | Wymieniany wśród kluczowych producentów okresu [Ź9]. | NIEPOTWIERDZONE |
| **DJ Pildo** | Figuruje na liście wykonawców gatunku [Ź24]. „Pildo” to także singiel Pastisa i Buenriego z 1996 [Ź22]. | NIEPOTWIERDZONE |
| **DJ Xavi BCN** | Nie znalazłem wiarygodnego źródła. | NIEPOTWIERDZONE |
| **M-Project, DJ Depath** | Duet promujący gatunek w Japonii, seria Underground Makina Connectionz [Ź15]. | Tutorial odtwarza screech w stylu M-Projectu w Synth1. To metoda autora bloga, nie samego M-Projectu [Ź5]. |
| **Gerard Requena** (dodany) | Źródło nazywa go głównym producentem tamtych lat, piszącym euforycznie i melancholijnie [Ź9]. | NIEPOTWIERDZONE |
| **Fires** (dodany) | Autor serii tutoriali „Makina edition” [Ź2]. | Lista syntezatorów w rozdz. 2.2, FabFilter, OTT, ValhallaRoom, Trash 2 [Ź2]. |

---

## 3. Cztery główne rodziny brzmień

### 3.1. Co mówią źródła

**PITO**
- Jedna piła daje wersję klasyczną. Wiele głosów z dużym detune daje odmianę jumpstyle’ową. Kluczowa jest obwiednia wysokości, a obwiednia cutoffu dodaje charakteru [Ź2]. PRAWDOPODOBNE: jeden doświadczony producent, 2020.
- W wątku z 2005 roku padają inne metody: szum z wysokim rezonansem i ruchem cutoffu (autor nie był zadowolony), pitch bend nagrany do audio i dalsza obróbka w samplerze oraz syntezator Vanguard [Ź25]. PEWNE, że tak doradzano.
- Ten sam wątek zwraca uwagę, że na syntezatorze można płynnie przejść od mocnego gwizdu do zwykłego basu [Ź25].

**MAKINA LEAD**
- Skaczący, jasny i melodyjny lead na off-beat jest opisywany jako znak gatunku [Ź18]. PRAWDOPODOBNE.
- Autor tutoriali warstwuje leady i używa wielu filtrów i efektów, ale tekst nie podaje wartości [Ź2].

**HOOVER**
- Pierwowzór to fabryczny dźwięk „What the” z Roland Alpha Juno autorstwa Erica Persinga [Ź26][Ź27]. PEWNE.
- Alpha Juno ma 14 przebiegów. PWM działa na impulsie **i na pile**. Subów jest sześć: cztery oktawę niżej, dwa dwie oktawy niżej [Ź28]. PEWNE. Instrukcja Rolanda potwierdza regulowaną szerokość w falach nr 3 [Ź29].
- „What the” używa piły z PWM i obwiedni wysokości [Ź26]. Szybkie PWM i gruby chorus dają charakterystyczne wirowanie [Ź27].
- Składowe pochodzą z jednego DCO, więc ich fazy są ze sobą związane [Ź30]. PRAWDOPODOBNE.
- **Sprzeczność:** część źródeł dodaje szum, inne mówią, że nie jest potrzebny [Ź31][Ź32]. Szum zostaje opcją.
- **NIEPOTWIERDZONE:** jak często i na jakim sprzęcie hoover grał w klasycznej Mákinie.

**OFFBEAT BASS**
- Tutorial J-Makina buduje bas z pięciu warstw: Low, LowerMid, Mid, Stab i Sub. Sub to jeden sinus. Oktawowa warstwa Mid ma bardzo krótkie nuty [Ź3]. PEWNE dla tego autora.
- Autor celowo nie nakłada basu na kick, bo miks łatwiej się wtedy przesterowuje [Ź3].

### 3.2. Pełna charakterystyka

Liczby bez znacznika to **[H]**: punkt startowy do odsłuchu, nie opis istniejących nagrań.

| Cecha | PITO | MAKINA LEAD | HOOVER | OFFBEAT BASS |
|---|---|---|---|---|
| **Typ syntezy** | subtraktywna | subtraktywna | subtraktywna z PWM | subtraktywna + sinus |
| **Oscylatory** | 2: DUO + 2 ciche piły [P]; albo 1 piła [Ź2] | 2 | 2 związane fazą + sub [Ź28][Ź30] | 1–2 + sub [Ź3] |
| **Fale** | dwa sinusy, nuta i ×4 [P]; piła [Ź2] | piła, impuls 50 % | piła z PWM + impuls z PWM + kwadratowy sub | kwadrat lub piła + sinus |
| **Relacje wysokości** | 0 i +24 st [P] | unisono lub +12 st | 0 / 0 / −24 st | 0 / −12 st |
| **Strojenie między osc** | 0 ct [P] | 5–10 ct | 0 ct, ruch daje PWM | 0 ct |
| **Unison** | 2 piły, lewa i prawa [P]; 3–5 w odmianie jumpstyle [Ź2] | 1–2 klasycznie, 5–7 nowocześnie | 1 klasycznie, 3–5 nowocześnie | 1 |
| **Detune skrajnej piły** | ok. ±1 ct [P] | 10–25 ct | 20–30 ct | 0 |
| **Fazy** | RESET: każdy gwizd taki sam | RANDOM przy unison, RESET przy 1 głosie | związane, start stały | RESET: równe uderzenie |
| **PWM** | brak lub wolne | wolne, 0,3–1 Hz | szybkie, 3–6 Hz, głębokie 60–80 % | brak |
| **Obwiednia wysokości** | **główna cecha:** ok. +47 st w 88 ms, czyli 1/16 przy 170 BPM, ucięta eksponenta [P] | brak lub +12 st / 10 ms jako klik | −12…−5 st, 60–150 ms | +5…+12 st, 10–30 ms |
| **Amplituda** | A ok. 1, spadek o ok. 5 dB w ciągu 100–150 ms, potem równo do końca [P] | A 1, D 110–350, S 0–65 %, R 40–140 ms | A 1–5, S 100 %, R 80–130 ms; stab: D 240, S 0 | A 1, D 130–160, S 0–30 %, R 15–25 ms |
| **Obwiednia filtra** | 0 lub +2…3 okt., 100–150 ms | +1…2 okt., 90–220 ms | 0–1 okt. | **główna cecha:** +2…3,2 okt., 80–130 ms |
| **Filtr** | szeroko otwarty, ok. 15 kHz [P] | LP 24, 3,5–6,5 kHz | LP 24 szeroko otwarty, 7–11 kHz | LP 24, 350–700 Hz |
| **Rezonans** | ok. 0 % [P] | 10–20 % | 0–10 % | 15–30 % |
| **Modulacja** | vibrato 5–6 Hz po 150–200 ms | delikatne PWM | LFO szerokości | brak |
| **Portamento** | 40–80 ms | 0 | 50–90 ms | 0 |
| **Legato** | tak, gest tylko na początku frazy | nie | tak | nie |
| **Saturacja / przester** | SOFT lub TUBE 8–12 dB | 0–6 dB | TUBE 0–10 dB | TUBE 6–9 dB, sub czysty |
| **Harmoniczne** | nuta i H4 prawie równe, reszta zwykle 10–30 dB ciszej [P] | piła + nieparzyste z kwadratu | parzyste słabsze przy 50 %, ruszane przez PWM [P] | silna podstawa, środek 200–900 Hz |
| **Stereo** | tony mono, piły szeroko, dół mono; korelacja 0,89 [P] | 30–60 %, dół mono | szerokie z chorusa, sub mono | mono poniżej 300 Hz |
| **Mono** | strata 0,25 dB [P] | strata ≤ 2–3 dB | sprawdzać wygaszenia od chorusa | bez strat |
| **Efekty** | delay, krótki pogłos | chorus, delay, pogłos | chorus / ensemble | brak lub krótki room powyżej 300 Hz |
| **Rejestr** | referencja: C4, ale słychać też mocne C6 [P] | C4–C6 | C3–C5 | E1–G2, sub nie niżej niż ok. 40 Hz |
| **Różnica od hardstyle** | sucho i jeden głos zamiast gęstej ściany | krótkie nuty na off-beat zamiast długich, szerokich | mniej przesteru, więcej ruchu PWM | krótki bas między kickami, nie narastający reverse bass |

### 3.3. Zachowanie w rejestrach

| Rodzina | Nisko | Wysoko | Rozwiązanie [W] |
|---|---|---|---|
| Pito | zostaje przenikliwe dzięki drugiemu tonowi | rzut +47 st z C6 zaczyna się ok. 16 kHz, więc początek gestu jest ledwo słyszalny | wysokie nuty: krótszy THROW START |
| Lead | gęsto w 200–500 Hz | cienko | low cut KEY, cutoff z key track |
| Hoover | sub dwie oktawy niżej schodzi poniżej słyszalnych nut | mniej potęgi | sub wycisza się poniżej 35 Hz |
| Bas | poniżej E1 podstawa znika na małych głośnikach | staje się leadem | nasycenie środka, CLEAN LOW |

### 3.4. Propozycje startowe do prototypów

Wszystkie wartości to **[H]**, oryginalne, nieskopiowane z presetów. *Kursywa* = wartość domyślna. Zakresy sprawdzone automatycznie z PARAMS.md. Używają wyłącznie parametrów MVP.

#### PITO

| Parametr (`ID`) | P1 DOBLE | P2 LÁTIGO | P3 QUINTA | P4 SIERRA |
|---|---|---|---|---|
| **Pomysł** | dopasowany do referencji pito 01 | krótszy zjazd, przester, agresywnie | drugi ton ×3, bardziej nosowy | jedna piła (metoda z forum) i zmierzony zjazd |
| Osc A Wave (`oa_wave`) | DUO | DUO | DUO | SAW |
| Osc A Width (`oa_width`) | 62 % | 65 % | 65 % | _50 %_ |
| Osc A Duo Harmonic (`oa_harm`) | 4 × nuta | 4 × nuta | 3 × nuta | _4 × nuta_ |
| Osc A Level (`oa_level`) | 90 % | 90 % | 90 % | _80 %_ |
| Osc B On (`ob_on`) | ON | ON | ON | _OFF_ |
| Osc B Wave (`ob_wave`) | SAW | SAW | PULSE | _SAW_ |
| Osc B Width (`ob_width`) | _50 %_ | _50 %_ | 30 % | _50 %_ |
| Osc B Fine (`ob_fine`) | 0 ct | 0 ct | 2 ct | _7 ct_ |
| Osc B Level (`ob_level`) | 80 % | 85 % | 50 % | _60 %_ |
| Osc B Voices (`ob_voices`) | 2 głosy | 2 głosy | _1 głosy_ | _1 głosy_ |
| Osc B Detune (`ob_detune`) | 0,8 ct | 3 ct | _18 ct_ | _18 ct_ |
| Osc B Side Mix (`ob_side`) | 100 % | 100 % | _75 %_ | _75 %_ |
| Osc B Spread (`ob_spread`) | 100 % | 80 % | _0 %_ | _0 %_ |
| Osc B Phase (`ob_phase`) | 30 ° | _0 °_ | _0 °_ | _0 °_ |
| Throw Start (`thr_start`) | 47 st | 48 st | 43 st | 47 st |
| Throw Sync (`thr_sync`) | 1/16 | 1/32 | 1/16 | 1/16 |
| Throw Curve (`thr_curve`) | 35 % | 25 % | 45 % | 35 % |
| Cutoff (`flt_cut`) | 15000 Hz | 14000 Hz | 12000 Hz | 9000 Hz |
| Resonance (`flt_res`) | 0 % | 8 % | 10 % | 20 % |
| Filter Drive (`flt_drive`) | 0 dB | _3 dB_ | _3 dB_ | _3 dB_ |
| Key Track (`flt_key`) | 0 % | 0 % | 0 % | 0 % |
| Filter Env (`flt_env`) | 1,5 okt. | _0 okt._ | _0 okt._ | _0 okt._ |
| Low Cut Mode (`hp_mode`) | OFF | OFF | OFF | OFF |
| Amp Decay (`ae_d`) | 160 ms | 140 ms | 150 ms | 160 ms |
| Amp Sustain (`ae_s`) | 54 % | 60 % | 60 % | 60 % |
| Amp Release (`ae_r`) | 5 ms | 15 ms | 20 ms | 15 ms |
| Amp Curve (`ae_curve`) | 50 % | _40 %_ | _40 %_ | _40 %_ |
| Filter Decay (`fe_d`) | 200 ms | _180 ms_ | _180 ms_ | _180 ms_ |
| Drive On (`drv_on`) | _OFF_ | ON | ON | ON |
| Drive Type (`drv_type`) | _SOFT_ | SOFT | TUBE | _SOFT_ |
| Drive (`drv_amt`) | _8 dB_ | 14 dB | 8 dB | 8 dB |
| EQ Mid Freq (`eq_midhz`) | 1800 Hz | 2200 Hz | _2500 Hz_ | _2500 Hz_ |
| EQ Mid (`eq_mid`) | 2,5 dB | 4 dB | _0 dB_ | _0 dB_ |
| EQ High (`eq_high`) | 2 dB | _0 dB_ | _0 dB_ | _0 dB_ |
| Mono Below (`st_mono`) | 350 Hz | 350 Hz | 300 Hz | 150 Hz |

#### MAKINA LEAD

| Parametr (`ID`) | L1 PONT | L2 HIMNO | L3 CONTRA |
|---|---|---|---|
| **Pomysł** | klasyczny, prawie mono | super-saw + oktawa wyżej | krótki lead na off-beat |
| Osc A Wave (`oa_wave`) | _SAW_ | _SAW_ | PULSE |
| Osc A Width (`oa_width`) | _50 %_ | _50 %_ | 50 % |
| Osc A Voices (`oa_voices`) | 1 głosy | 7 głosy | _1 głosy_ |
| Osc A Detune (`oa_detune`) | _18 ct_ | 18 ct | _18 ct_ |
| Osc A Spread (`oa_spread`) | _0 %_ | 60 % | _0 %_ |
| Osc A Phase Mode (`oa_phmode`) | _RESET_ | RANDOM | _RESET_ |
| Osc B On (`ob_on`) | ON | ON | ON |
| Osc B Wave (`ob_wave`) | _SAW_ | _SAW_ | SAW |
| Osc B Octave (`ob_oct`) | _0 okt._ | 1 okt. | _0 okt._ |
| Osc B Fine (`ob_fine`) | 9 ct | 0 ct | 6 ct |
| Osc B Level (`ob_level`) | 70 % | 35 % | 55 % |
| Throw On (`thr_on`) | OFF | OFF | OFF |
| Cutoff (`flt_cut`) | 3500 Hz | 6500 Hz | 4500 Hz |
| Filter Env (`flt_env`) | 2 okt. | 1 okt. | 1,5 okt. |
| Amp Decay (`ae_d`) | 260 ms | _350 ms_ | 110 ms |
| Amp Sustain (`ae_s`) | 35 % | 65 % | 0 % |
| Amp Release (`ae_r`) | 90 ms | 140 ms | 40 ms |
| Filter Decay (`fe_d`) | 220 ms | _180 ms_ | 90 ms |
| Drive On (`drv_on`) | _OFF_ | _OFF_ | ON |
| Drive (`drv_amt`) | _8 dB_ | _8 dB_ | 6 dB |
| Chorus On (`cho_on`) | ON | _OFF_ | _OFF_ |
| Chorus Mix (`cho_mix`) | 25 % | _40 %_ | _40 %_ |
| Delay On (`dly_on`) | ON | ON | _OFF_ |
| Delay Mix (`dly_mix`) | 14 % | 15 % | _14 %_ |
| Reverb On (`rvb_on`) | _OFF_ | ON | _OFF_ |
| Reverb Mix (`rvb_mix`) | _14 %_ | 16 % | _14 %_ |
| Play Mode (`play_mode`) | POLY | POLY | POLY |

#### HOOVER

| Parametr (`ID`) | H1 VIEJO | H2 STAB | H3 ANCHO |
|---|---|---|---|
| **Pomysł** | jeden zestaw fal z jedną fazą | krótki hoover na akord | gęstszy, współczesny |
| Osc A Wave (`oa_wave`) | PWM SAW | PWM SAW | PWM SAW |
| Osc A Width (`oa_width`) | 50 % | _50 %_ | _50 %_ |
| Osc A PWM Depth (`oa_pwm`) | 75 % | 60 % | 60 % |
| Osc A PWM Rate (`oa_pwmrate`) | 5 Hz | 4 Hz | 3 Hz |
| Osc A Voices (`oa_voices`) | _1 głosy_ | _1 głosy_ | 5 głosy |
| Osc A Detune (`oa_detune`) | _18 ct_ | _18 ct_ | 26 ct |
| Osc A Spread (`oa_spread`) | _0 %_ | _0 %_ | 70 % |
| Osc A Phase Mode (`oa_phmode`) | _RESET_ | _RESET_ | RANDOM |
| Osc B On (`ob_on`) | ON | ON | ON |
| Osc B Wave (`ob_wave`) | PULSE | PULSE | PULSE |
| Osc B PWM Depth (`ob_pwm`) | 75 % | 60 % | _0 %_ |
| Osc B PWM Rate (`ob_pwmrate`) | 5 Hz | 4 Hz | _1,5 Hz_ |
| Osc B Octave (`ob_oct`) | _0 okt._ | _0 okt._ | -1 okt. |
| Osc B Fine (`ob_fine`) | 0 ct | 0 ct | 0 ct |
| Osc B Level (`ob_level`) | 60 % | 55 % | 60 % |
| B Phase Lock (`ob_link`) | ON | ON | _OFF_ |
| Sub On (`sub_on`) | ON | ON | ON |
| Sub Wave (`sub_wave`) | SQUARE | SQUARE | SQUARE |
| Sub Octave (`sub_oct`) | -2 | _-1_ | -2 |
| Sub Level (`sub_level`) | 60 % | 45 % | 50 % |
| Throw Start (`thr_start`) | -12 st | -5 st | -12 st |
| Throw Time (`thr_time`) | 130 ms | 60 ms | 110 ms |
| Throw Curve (`thr_curve`) | 30 % | _50 %_ | _50 %_ |
| Cutoff (`flt_cut`) | 11000 Hz | 7000 Hz | _9000 Hz_ |
| Resonance (`flt_res`) | 5 % | _12 %_ | _12 %_ |
| Filter Env (`flt_env`) | _0 okt._ | 1 okt. | _0 okt._ |
| Amp Decay (`ae_d`) | _350 ms_ | 240 ms | _350 ms_ |
| Amp Sustain (`ae_s`) | 100 % | 0 % | 100 % |
| Amp Release (`ae_r`) | 120 ms | 70 ms | _60 ms_ |
| Drive On (`drv_on`) | _OFF_ | _OFF_ | ON |
| Drive Type (`drv_type`) | _SOFT_ | _SOFT_ | TUBE |
| Drive (`drv_amt`) | _8 dB_ | _8 dB_ | 10 dB |
| Clean Low (`drv_low`) | _20 Hz_ | _20 Hz_ | 120 Hz |
| Chorus On (`cho_on`) | ON | ON | ON |
| Chorus Mode (`cho_mode`) | ENSEMBLE | _CHORUS_ | ENSEMBLE |
| Chorus Rate (`cho_rate`) | 1,2 Hz | _0,6 Hz_ | _0,6 Hz_ |
| Chorus Depth (`cho_depth`) | 70 % | _45 %_ | _45 %_ |
| Chorus Mix (`cho_mix`) | 65 % | 50 % | 45 % |
| Play Mode (`play_mode`) | _MONO_ | POLY | _MONO_ |
| Glide (`glide`) | 70 ms | _0 ms_ | 60 ms |

#### OFFBEAT BASS

| Parametr (`ID`) | B1 MUELLE | B2 SIERRA | B3 GOMA |
|---|---|---|---|
| **Pomysł** | suchy, sprężysty | piła, więcej środka | dłuższy, okrągły, w oktawie |
| Osc A Wave (`oa_wave`) | PULSE | _SAW_ | TRIANGLE |
| Osc A Width (`oa_width`) | 50 % | _50 %_ | _50 %_ |
| Osc B On (`ob_on`) | _OFF_ | _OFF_ | ON |
| Osc B Wave (`ob_wave`) | _SAW_ | _SAW_ | PULSE |
| Osc B Octave (`ob_oct`) | _0 okt._ | _0 okt._ | -1 okt. |
| Osc B Fine (`ob_fine`) | _7 ct_ | _7 ct_ | 0 ct |
| Osc B Level (`ob_level`) | _60 %_ | _60 %_ | 60 % |
| Sub On (`sub_on`) | ON | ON | _OFF_ |
| Sub Octave (`sub_oct`) | -1 | _-1_ | _-1_ |
| Sub Level (`sub_level`) | 45 % | 55 % | _50 %_ |
| Throw On (`thr_on`) | _ON_ | OFF | _ON_ |
| Throw Start (`thr_start`) | 12 st | _12 st_ | 5 st |
| Throw Time (`thr_time`) | 18 ms | _35 ms_ | 30 ms |
| Throw Curve (`thr_curve`) | 70 % | _50 %_ | _50 %_ |
| Cutoff (`flt_cut`) | 350 Hz | 500 Hz | 700 Hz |
| Resonance (`flt_res`) | 22 % | 15 % | 30 % |
| Filter Drive (`flt_drive`) | _3 dB_ | 9 dB | _3 dB_ |
| Key Track (`flt_key`) | 40 % | 40 % | 50 % |
| Filter Env (`flt_env`) | 3,2 okt. | 3 okt. | 2 okt. |
| Low Cut Mode (`hp_mode`) | OFF | OFF | OFF |
| Amp Decay (`ae_d`) | 130 ms | 150 ms | 160 ms |
| Amp Sustain (`ae_s`) | 0 % | 20 % | 30 % |
| Amp Release (`ae_r`) | 20 ms | 20 ms | 25 ms |
| Filter Decay (`fe_d`) | 85 ms | 110 ms | 130 ms |
| Drive On (`drv_on`) | _OFF_ | ON | _OFF_ |
| Drive Type (`drv_type`) | _SOFT_ | TUBE | _SOFT_ |
| Drive (`drv_amt`) | _8 dB_ | 8 dB | _8 dB_ |
| Clean Low (`drv_low`) | _20 Hz_ | 90 Hz | _20 Hz_ |
| Bounce On (`bnc_on`) | ON | ON | ON |
| Kick Gap (`bnc_gap`) | _8 % ćwierćnuty_ | 10 % ćwierćnuty | _8 % ćwierćnuty_ |
| Fade Time (`bnc_fade`) | _12 ms_ | 20 ms | _12 ms_ |
| Fade Shape (`bnc_shape`) | _0 %_ | 40 % | _0 %_ |
| Octave Layer (`bnc_oct`) | _0 %_ | _0 %_ | 45 % |
| Mono Below (`st_mono`) | 300 Hz | 300 Hz | 300 Hz |

### 3.5. Dodatkowe brzmienia

Wszystko poniżej to **[H]** oprócz oznaczonych.

| Brzmienie | Jak je zrobić w proponowanym silniku | Etap |
|---|---|---|
| **Bouncy bass** | bas B1/B3 + oktawowa warstwa grająca krócej (wzorzec z [Ź3]) | MVP (OCTAVE LAYER) |
| **Rave stab** | piła + kwadrat, CHORD, decay 150–250 ms, sustain 0 | MVP |
| **Pluck** | 1–3 głosy, obwiednia filtra +3 okt., decay 120–200 ms | MVP |
| **Supersaw** | 7 pił, rozkład CLASSIC, low cut KEY na podstawie nuty | MVP / V1 |
| **Acid** | jedna piła, LP 24, rezonans 60–80 %, glide 40–60 ms, legato | MVP |
| **Piano stab** | subtraktywnie nie zabrzmi wiarygodnie. Potrzebne własne, legalne nagrania | FUTURE |
| **Chord stab** | jeden klawisz = akord równoległy, jak w pamięci akordów Alpha Juno [Ź33] | MVP, MEMORY w V1 |
| **Laser** | THROW +36 st w 150–400 ms, 1 piła, rezonans | MVP |
| **Efekty przejściowe** | szum + długi ruch cutoffu, SYNC z obwiednią | V1 |

---

## 4. Referencje do odsłuchu właściciela

Wydania i tytuły potwierdziłem. **Kolumna „czego słuchać” to hipoteza na podstawie tytułu, opisu i roli utworu, bo go nie słyszałem.** Miejsc w utworach nie podaję, ponieważ nie mam potwierdzonych znaczników czasu.

| # | Artysta – tytuł | Rok | Czego słuchać [H] | Dlaczego ten utwór | Źr. |
|---|---|---|---|---|---|
| 1 | Skudero & Xavi Metralla (Pont Aeri Vol. 4) – **Flying Free** | 1999 | lead, melodia, przestrzeń | najważniejszy utwór komercyjnej fali | [Ź10] |
| 2 | jw. – **Flying Free (Instrumental)** | 1999 | ten sam lead bez wokalu | najlepszy do pomiarów | [Ź10] |
| 3 | jw. – **A Funky Beat** (Ruboy’s Overdrive Base) | 1999 | bas, przester | „Overdrive Base” w tytule | [Ź10] |
| 4 | jw. – **The Liberty** | 1999 | lead, bas | ten sam zespół i nośnik, dobre porównanie | [Ź10] |
| 5 | Xavi Metralla – **Typhon** | na kompilacji z 1999 | pitos / lead | solowa praca z tego okresu | [Ź23] |
| 6 | Skudero – **Espiral 2000** | na kompilacji z 1999 | lead, efekty | solowa praca Skudera | [Ź23] |
| 7 | Pastis & Buenri – **Pildo** | 1996 | wczesne, suche brzmienie | 2. miejsce na hiszpańskiej liście | [Ź22] |
| 8 | Pastis & Buenri – **Vol. 1 – Attack (The New Generation)** | 1997 | stab, bas | przejście między okresami | [Ź22] |
| 9 | Pastis & Buenri – **I’m Sailing** | na kompilacji z 2003 | lead melodyjny | wydane w przeglądzie klasyki | [Ź34] |
| 10 | Xavi Metralla – **Diabolica** | na kompilacji z 2003 | pitos, ciemniejszy klimat | wydane w przeglądzie klasyki | [Ź34] |
| 11 | Nau B-3 – **El Bosque De Colores** | na kompilacji z 2003 | melodia, pluck | inny klub i estetyka | [Ź34] |
| 12 | Toni Phobia & DJ Charles – **High Pumping** | na kompilacji z 2003 | bas off-beat | tytuł sugeruje pompujący bas | [Ź34] |
| 13 | Ferran + KM – **+KM & Ruboy’s Groove Base** | na kompilacji z 1999 | bas, rytm | „base” Ruboya | [Ź23] |
| 14 | DJ Ruboy vs. Markos 13 – **Nothing Can Stop Me** | na kompilacji z 2000 | lead, przejście do hardcore | Ruboy poza Pont Aeri | [Ź35] |
| 15 | DJ Depath & M-Project – **Duality** (PJ Makina Remix) | niepotwierdzony | screech, nowoczesny bas | biegun japoński i brytyjski | [Ź15] |

**Prośba o znaczniki:** przy odsłuchu wystarczy zapis „numer, minuta:sekunda, pito / lead / hoover / bas, podoba się / nie”.

### 4.1. Plan analizy w DOOMSCOPE

Uruchomiłem `selftest` i przeszedł w całości [P]. Narzędzie umie już wszystko z listy: harmoniczne, obwiednię, wysokość, centroid, LUFS, crest, korelację, stratę mono i transjent.

1. Właściciel eksportuje z FL fragmenty 2–8 s jako WAV, stereo, bez normalizacji. Najlepsze są miejsca, gdzie brzmienie gra samo.
2. `analyze plik.wav --type lead --bpm <tempo>` dla pitos, leadów i hooverów. `--type rbass` dla basu.
3. `profile folder/` osobno dla każdej rodziny. Nie mieszać pitos z leadami.
4. Render prototypu tej samej nuty, `compare prototyp.wav referencja.wav`.

| Pomiar | Po co | Na co uważać |
|---|---|---|
| ruch wysokości (YIN) | start, czas i kształt THROW | okno 2048 próbek rozmywa gest 25–40 ms. Potrzebne krótsze okno, patrz rozdz. 7 |
| harmoniczne H1–H16 | piła, kwadrat czy PWM | melodia i kick w tle zafałszują wynik |
| obwiednia | attack, decay, długość nuty | delay i pogłos wydłużają zanik |
| jasność w czasie | ruch filtra | kompresja masteru ją wyrównuje |
| crest, dynamika | gęstość, przester | porównywać tylko solo z solo |
| korelacja, strata mono | czy szerokość jest bezpieczna | stare nagrania bywają prawie mono |
| transjent 0–15 ms | klik lub miękki start | kodek MP3 rozmywa pierwsze milisekundy |

Nagrania zostają u właściciela i nie trafiają do repo.

---

## 5. Syntezatory

**Uwaga o źródłach.** Alpha Juno, SH-101 u Ruboya i Super Saw sprawdziłem w sieci. Opisy z repo pochodzą z `Shared/RESEARCH.md` i `Shared/LESSONS.md`. Pozostałe wiersze to moja wiedza ogólna bez sprawdzenia w instrukcjach, oznaczona **[O]** = PRAWDOPODOBNE. Przed oparciem na nich decyzji trzeba zajrzeć do instrukcji.

### 5.1. Najważniejsze

| Instrument | Architektura i oscylatory | Unison | Filtr, obwiednie, efekty | Co z niego bierzemy | Potwierdzony w Mákinie? |
|---|---|---|---|---|---|
| **Alpha Juno 1/2** | 1 DCO z równoczesnym impulsem, piłą, subem i szumem. 14 przebiegów, PWM także na pile [Ź28] | brak, grubość z chorusa | LP 24 dB rezonansowy, bez samooscylacji [Ź26]. Wieloetapowa obwiednia, także na wysokość. Chorus z regulowaną szybkością [Ź36] | PWM SAW, związane fazy, sub −2 okt., obwiednia wysokości | nie znalazłem |
| **JP-8000 / 8080** | 2 oscylatory, Super Saw = 7 pił [Ź37] | wbudowany w falę | LP / HP / BP [O], efekty [O]; za piłami stoi górnoprzepust [Ź37][Ź38] | rozkład detune, faza losowa, low cut na podstawie nuty | nie znalazłem |
| **Access Virus** | 2 oscylatory + sub + szum, fale widmowe [O] | wielogłosowy, z rozrzutem stereo [O] | 2 filtry z saturacją pomiędzy [O] | nasycenie w filtrze jako część barwy | nie znalazłem |
| **Juno-106** | 1 DCO + sub [O] | brak | LP 24 dB, osobny HPF, chorus I/II [O] | HPF jako prosty sposób na miejsce dla kicka | nie znalazłem |
| **Novation Supernova** | 3 oscylatory na głos, sync [O] | tak [O] | rezonansowe filtry, efekty na każdą partię [O] | ostre sync leady i osobne efekty | nie znalazłem |
| **Roland SH-101** (dodany) | 1 oscylator: piła + impuls + sub, mono [O] | brak | LP 24 dB, 1 obwiednia [O] | prosty mono tor: naturalny kandydat na pito i bas [H] | **tak, w studiu Ruboya** [Ź1], bez wskazania utworu |
| **Kurzweil K2000** (dodany) | sampler i synteza modularna z DSP [O] | – | – | pokazuje, że stab i pito mogły być samplami przestrajanymi [H] | **tak, Ruboy** [Ź1] |

### 5.2. Dodatkowe

| Instrument | Charakter | Przydatność | Pewność |
|---|---|---|---|
| **Korg M1** | odtwarzanie sampli, brak rezonansu w filtrze | piano i organ stab, sampli nie kopiujemy | sprzęt potwierdzony u Ruboya [Ź1], budowa [O] |
| **Roland JD-800** | 4 warstwy sampli, dużo suwaków | jasne plucki i dzwony | [O] |
| **Roland JV-1080** | odtwarzanie sampli, 4 warstwy | popularne brzmienia dance, bez kopiowania ROM | [O] |
| **Korg Wavestation** | sekwencje fal, wektor | mała | [O] |
| **Yamaha DX7** | FM, 6 operatorów | bas i dzwonki. Prosty PM w CROSS wystarczy | [O] |
| **Waldorf Q** | 3 oscylatory, 2 filtry | mała na starcie | [O] |
| **Sylenth1** | 4 oscylatory, unison do 8, filtry z nasyceniem | wzór prostoty i niskiego CPU. Używany przez Fires [Ź2] | repo |
| **Spire** | 4 oscylatory, tryb + dwie gałki CTRL A/B | wzór „tryb + dwie gałki”. Używany przez Fires [Ź2] | repo |
| **Serum 2** | wavetable, dużo wizualizacji | uczy pokazywania modulacji. Wada: CPU | repo |
| **DUNE 3** | hybrydowy, gęsty unison | nowoczesne leady. Używany przez Fires [Ź2] | [O] |
| **Vital** | wavetable, darmowy | realna konkurencja, 80 presetów Makina [Ź2] | repo |

### 5.3. Mechanizmy klasycznych brzmień

**Hoover: PWM na pile.** Policzyłem harmoniczne idealnych fal [P]:

| Fala | H1 | H2 | H3 | H4 | H5 | H6 | H7 | H8 |
|---|---|---|---|---|---|---|---|---|
| piła | 0 | −6,0 | −9,5 | −12,0 | −14,0 | −15,6 | −16,9 | −18,1 dB |
| kwadrat 50 % | 0 | brak | −9,5 | brak | −14,0 | brak | −16,9 | brak |
| piła z bramką 50 % | 0 | −15,8 | −9,7 | −21,8 | −14,2 | −25,3 | −17,1 | −27,8 dB |
| piła z bramką 25 % | 0 | −3,0 | −9,4 | −25,9 | −13,9 | −12,6 | −16,8 | −32,0 dB |

Przy zmianie szerokości najbardziej ruszają się harmoniczne parzyste. Dlatego zwykły unison pił nie daje tego samego ruchu. Kształt „piła razy bramka” to mój model: opisy zgadzają się co do PWM na pile, ale nie zmierzyłem prawdziwego Alpha Juno.

**Supersaw.** Dwa niezależne opracowania zgadzają się co do budowy: siedem prostych pił i górnoprzepust, bez chorusa i sztuczek z fazą [Ź37][Ź38]. PEWNE. Dokładne liczby są PRAWDOPODOBNE, bo praca Szabo to analiza nagrań, a nowsze odczytanie układu wskazuje nieco inne współczynniki [Ź38].

- Odstępy pił według Szabo: −11,0 / −6,3 / −2,0 / 0 / +2,0 / +6,2 / +10,7 % zakresu [Ź39]. Rozkład jest lekko asymetryczny.
- Gałka DETUNE jest mocno nieliniowa. Po przeliczeniu na skrajną górną piłę [P]:

| Gałka | 10 % | 25 % | 50 % | 75 % | 90 % | 100 % |
|---|---|---|---|---|---|---|
| Detune | 3 ct | 9 ct | 18 ct | 45 ct | 65 ct | 177 ct |

Wniosek: większość użytecznego zakresu mieści się poniżej 45 ct. Stąd w PARAMS.md zakres 0–100 ct z wolnym początkiem.

**Pito: źródłem charakteru jest ruch, nie fala.** Obwiednia wysokości działa na wszystkie harmoniczne naraz, więc ucho słyszy „gwizd z zamachem”. [H], poparte [Ź2].

**Sprężysty bas** to według mnie trzy zsynchronizowane, krótkie spadki: wysokość (10–30 ms), filtr (80–130 ms) i głośność (130–160 ms). Do tego cisza przed kickiem. [H]

---

## 6. Algorytmy DSP

Pomiary: kod z repo skompilowany w trybie Release (`-O3`), 44,1 kHz, o ile nie napisano inaczej. Aliasing = energia poza harmonicznymi względem energii harmonicznych, im niżej, tym lepiej.

### 6.1. Oscylatory

**Aliasing piły w całym paśmie 20 Hz – 20 kHz [P]:**

| Nuta | prosta piła | PolyBLEP 1x | PolyBLEP 2x | PolyBLEP 4x | wavetable, mapa co 1/3 okt. |
|---|---|---|---|---|---|
| 221 Hz | −23 dB | −41 | −63 | −82 | −79 |
| 881 Hz | −17 | −35 | −57 | −76 | −89 |
| 1764 Hz | −14 | −31 | −53 | −73 | −106 |
| 3528 Hz | −11 | −27 | −69 | −70 | −90 |

W paśmie do 5 kHz PolyBLEP 1x ma już około −70 dB. Jego błędy siedzą głównie wysoko. Problem pojawia się dopiero, gdy za oscylatorem stoi przester, bo zamienia je w słyszalny brud.

| Rozwiązanie | Jakość | CPU | Modulacja | Decyzja |
|---|---|---|---|---|
| prosta piła | słaba | najtańsza | dowolna | tylko eksperyment „surowy JP” w FUTURE |
| **PolyBLEP** | dobra z 2x | 1,3 ns na próbkę [P] | bardzo dobra | **wybrany**, razem z 2x |
| MinBLEP | lepsza niż PolyBLEP 1x [Ź40] | tablice i bufor na głos | dobra, trudniejszy sync | nie. 2x i tak potrzebujemy do filtra i przesteru. Nie mierzyłem |
| wavetable z mipmapą | bardzo dobra | 1,6 ns na próbkę [P] | PWM i sync trudniejsze | nie w V1 |

**Decyzje szczegółowe**

| Temat | Decyzja [W] | Uzasadnienie |
|---|---|---|
| PWM na pile | piła × bramka, PolyBLEP na obu krawędziach, wysokość drugiego skoku zależna od szerokości | pomiar: −24 dB bez korekcji, −42 z PolyBLEP, −64 z 2x (221 Hz) [P] |
| Detune | rozkład CLASSIC, normalizacja energii po uwzględnieniu SIDE | przybliżenie w repo jest blisko (0,23 / 0,57 / 1 wobec 0,18 / 0,58 / 1), ale symetryczne [P] |
| Fazy | RESET dla pito i basu, RANDOM z ziarna dla unison | przy supersaw faza nie może startować równo [Ź41] |
| Sync | BLEP z ułamkową pozycją resetu | V1, do laserów i ostrych leadów |
| FM | tylko PM (B na A) | PM nie rozstraja nuty |
| Ring | mnożenie, 2x | tanie |
| Phase distortion | nie | brak związku z gatunkiem w źródłach |
| Drift | maks. ±6 ct, stałe ziarno | powtarzalny render |
| Trójkąt | dodać korekcję narożników BLAMP [Ź42] | dziś repo nie ma jej wcale. Niski priorytet |

### 6.2. Filtry

| Pomiar na `filter::Ladder` [P] | Wynik |
|---|---|
| strojenie samooscylacji 200 Hz – 10 kHz przy 44,1 kHz | błąd 0,1–5,1 ct |
| losowy cutoff **co próbkę**, 2 mln próbek, rezonans 100 %, drive 24 dB | bez NaN i Inf, szczyt 0,15 |
| utrata basu (100 Hz, cutoff 1 kHz) przy rezonansie 30 / 60 / 90 % | −5,3 / −8,0 / −9,7 dB |
| to samo przy 60 %, `bassComp` 0 / 0,5 / 1 | −10,3 / −8,0 / −6,2 dB |
| koszt stereo na głos, 48 kHz, 1x | 0,33 % rdzenia |
| koszt SVF TPT stereo na głos | 0,03 % rdzenia |

| Rozwiązanie | Zalety | Wady | Decyzja [W] |
|---|---|---|---|
| **Drabinka TPT/ZDF z nasyceniem** | ciepło, dobre strojenie, stabilna | zabiera bas, 10× droższa od SVF | LP 24: główny charakter |
| **SVF TPT** | tani, stabilny, czysty | mniej charakteru. Przy wysokim Q szczyt rośnie (10,7 w teście szumem) [P] | LP 12, BP, HP, low cut |
| Nieliniowy SVF | charakter i stabilność | dodatkowy koszt | FUTURE |
| Zwykłe biquady | proste | trzaski przy szybkiej modulacji | tylko stały EQ |

- **BASS KEEP:** obecna kompensacja nie wystarcza nawet na 100 %. Trzeba ją zmienić tak, by przy 100 % strata nie przekraczała 1 dB.
- **Samooscylacja:** dozwolona w drabince, z ograniczeniem poziomu. Przyda się do ostrych, gwiżdżących wariantów.
- **Ladder liczony raz, gdy oba kanały są takie same.** Przy 1 głosie unison oszczędza połowę kosztu.

### 6.3. Modulacja

| Temat | Decyzja [W] | Uzasadnienie |
|---|---|---|
| Obwiednie | AHDSR z krzywą, 2 w MVP, 3 w V1 | wystarczą dla wszystkich rodzin |
| Rysowane i wieloetapowe | FUTURE | THROW pokrywa potrzebę pitos prościej |
| Obwiednia wysokości | **osobny moduł, liczony co próbkę** | przy kroku 16 próbek zjazd +24 st w 40 ms kończy się z fazą przesuniętą o 0,45 okresu. Przy kroku 4: 0,09 [P] |
| Reszta modulacji | co 16 próbek, z interpolacją i siatką liczoną od początku nuty | wynik niezależny od bufora |
| Matryca | 8 slotów w V1 | 16 slotów w 4TUNE. Mniejsza liczba wystarczy instrumentowi wyspecjalizowanemu |
| Makra | ERA w MVP, 3 dalsze w V1, dodają przesunięcie, nie nadpisują gałek | sprawdzona zasada FORTUNE z 4TUNE |

### 6.4. Charakter i przester

**Aliasing przesteru: sinus 1764 Hz, +24 dB [P]:**

| Krzywa | 1x zwykła | 1x ADAA | 2x ADAA | 4x ADAA | 8x ADAA |
|---|---|---|---|---|---|
| SOFT | −32 dB | −39 | −86 | −111 | −108 |
| TUBE | −31 | −38 | −89 | −110 | −107 |
| HARD | −27 | −35 | **−56** | −76 | −94 |
| FOLD | −20 | −25 | −99 | −97 | −93 |

- **SOFT i TUBE:** 2x + ADAA wystarcza.
- **HARD:** potrzebuje 4x + ADAA. Ten stopień dostaje własne 4x także w trybie NORMAL.
- **FOLD:** wynik zależy od granicy ±8 w kodzie i tego jednego poziomu. Nie używam go w V1.
- ADAA lekko przyciemnia dźwięk i opóźnia go o pół próbki [Ź43]. Przy 2x to pomijalne.
- **Kompensacja głośności:** stała tabela zależna od typu i DRIVE. Automatyczna, ucząca się z sygnału (`AutoGain`), zmienia poziom w trakcie nuty.
- **Asymetria:** tylko w TUBE, z filtrem DC.
- **Dynamic drive:** nie w V1. W pito i basie ruch daje obwiednia.

**Niedoskonałości starego sprzętu, które mogą mieć znaczenie [H]:** związane fazy w DCO, brak unisonu, chorus z szumem i ruchem, wąskie stereo, przestrajane sample. Aliasing JP-8000 bywa wskazywany jako źródło jego „powietrza” [Ź44], ale najpierw sprawdzimy w ślepym A/B, czy właściciel go chce.

### 6.5. Efekty

| Efekt | Decyzja | Uwaga |
|---|---|---|
| Chorus / Ensemble | MVP | konieczny dla hoovera |
| Delay | MVP | `EchoDelay` z repo |
| Reverb | MVP | `FdnReverb`, najdroższy efekt: 1,14 % rdzenia [P] |
| EQ | MVP | 3 pasma |
| Distortion | MVP | rozdz. 6.4 |
| Compression | MVP jako DENSITY, domyślnie 0 % (decyzja właściciela) | do nowoczesnej Mákiny, agresywnych leadów i hooverów. Dół prawie nie jest podbijany |
| Phaser | V1, do decyzji | nie znalazłem potwierdzenia w gatunku |
| Flanger | FUTURE | jw. |
| Dekorelacja stereo | FUTURE | ryzyko dla mono |

**Mono:** `UnisonBank` przy pełnej szerokości traci po zsumowaniu 1,8–2,3 dB, a przy połowie 0,3 dB [P]. To wynik bez chorusa i pogłosu.

### 6.6. Silnik

| Temat | Decyzja [W] |
|---|---|
| Polifonia | domyślnie 8, maks. 16 |
| Kradzież głosu | najpierw puszczone, potem najstarsze. Stary głos gaśnie 3 ms na osobnym miejscu, nowy startuje czysto |
| Mono, retrigger | reset fazy z krótkim przejściem 2 ms między starym i nowym oscylatorem |
| Legato | gest i obwiednie biegną dalej, zależnie od THROW TRIGGER |
| Glide | stały czas, w półtonach |
| Podział pracy | sztywne kawałki po 16 próbek liczone od zera silnika, niezależne od bufora FL |
| Oversampling | DRAFT 1x, NORMAL 2x, HIGH 4x. Cały głos w jednym oversamplerze |
| Latencja | zawsze zgłoszona i stała w danym trybie. Włączenie przesteru jej nie zmienia |
| Losowość | jedno ziarno zapisane w presecie, przywracane przy `reset()` i starcie transportu |
| Wątek audio | bez alokacji, blokad i plików. Wszystkie bufory powstają raz |

---

## 7. Audyt DOOMSDAY

### 7.1. Co uruchomiłem

| Test | Wynik |
|---|---|
| `Shared/Tests` | wszystko OK |
| `FourTune/Tests/RenderTest.cpp` (`FTN_QUICK=1`, bez długiego testu każdej gałki) | wszystko OK |
| DOOMSCOPE `selftest` | wszystko OK |
| Moje dodatkowe pomiary | **4 problemy, których powyższe testy nie sprawdzają** |

Testy uruchamiałem na kopii w Linuksie. W repo niczego nie zmieniłem. FL Studio i Windows nie były sprawdzane.

### 7.2. Znalezione problemy [P]

| # | Problem | Dowód | Znaczenie |
|---|---|---|---|
| 1 | **4TUNE brzmi inaczej przy innym buforze**, gdy działa szybka modulacja wysokości | te same nuty, różnica względem bufora 512: bufor 441 −37 dB, 100 −19 dB, 16 −9 dB | Eksport może różnić się od grania. Przyczyna: krok 16 próbek liczony od początku kawałka w `renderVoice` |
| 2 | **Brak powtarzalności po `reset()`** | 4TUNE z losową fazą: różnica tak duża jak sam sygnał (+4,5 dB). 5CR34M 4LPH4 z CHAOS: −20 dB | generator losowy i dryf nie wracają do początku |
| 3 | **Klik w MONO przy powtórzonej nucie** | sinus: skok 0,042 przy normalnym 0,0015 | faza wraca do zera przy pełnej głośności (`startVoice`) |
| 4 | **Niezgłoszona latencja** | `latencySamples()` w 4TUNE zwraca tylko limiter (91 próbek). Oversampling 2x dodaje 3,1, a 4x 4,4 próbki | mały błąd, ale zmienia się po włączeniu SCREAM / DIST |

Test 1 użył obwiedni +24 st w 40 ms na 7 piłach. Przy zwykłym plucku bez ruchu wysokości różnica będzie mniejsza. Fabrycznych presetów pod tym kątem nie mierzyłem.

Dodatkowo z czytania kodu, bez osobnego testu:
- `drive::OverSampler`, `AlphaEngine` i `FourGE1` tworzą oversampler w `prepare()`. `LESSONS.md` opisuje to jako możliwą przyczynę crashy w FL.
- `AlphaEngine`: piła w warstwie HASH nie ma korekcji aliasingu, chroni ją tylko 4x.
- `EchoDelay::reset()` nie przywraca czasu opóźnienia. Drugi render po `reset()` był przez to inny. Wykryte testem nowego silnika.
- `FdnReverb` i `EchoDelay` liczą współczynniki (`exp`, `pow`) dla każdej próbki. Łatwe oszczędności CPU.
- `AutoGain` w SCREAM jest przygotowany na 4x, nawet gdy działa 1x lub 2x, więc jego czasy reakcji zależą od trybu jakości.

### 7.3. Tabela decyzji

| Element | Decyzja | Co konkretnie |
|---|---|---|
| `polyBlep`, `wrap01` | **bez zmian** | fundament oscylatorów |
| `Svf`, `svfCoefs` | **bez zmian** | LP 12, BP, HP, low cut |
| `BiquadCoefs`, `Biquad` | **bez zmian** | EQ i krzywa dla GUI |
| `drive::Adaa1`, `DcBlock` | **bez zmian** | SOFT, TUBE, HARD |
| `MonoBass` | **bez zmian** | MONO BELOW |
| `host::ParamCache`, `BeatClock`, `sanitizeState` | **bez zmian** | host i projekt |
| `AnalyzerTap`, `Spectrum`, `Limiter`, `NoteStack` | **bez zmian** | wizualizacje, wyjście, mono |
| Tabela parametrów X-macro + zamrożone ID | **bez zmian (wzorzec)** | jak `FourTune/Source/Params.h` i `FourGE1/Source/Core/Params.h` |
| `UnisonBank` | **modyfikacja** | rozkład CLASSIC, normalizacja z SIDE, PWM, ziarno faz |
| `filter::Ladder` | **modyfikacja** | silniejsza kompensacja basu, tańszy `tanh`, tryb jednokanałowy |
| `drive::OverSampler` | **modyfikacja** | tworzenie raz, pełne próbki latencji |
| `FdnReverb` | **modyfikacja** | współczynniki raz na kawałek |
| `EchoDelay` | **przepisane dla Mákiny** | pełny reset, ducking, tańszy |
| `osc::Slop` | **modyfikacja** | ±6 ct, reset ziarna |
| `Ott3` | **modyfikacja** | łagodniejszy zakres dla DENSITY |
| `tune::dsp::Ahdsr` | **modyfikacja** | minimum ataku 0,3 ms, przenieść do `Shared` |
| `VoiceManager` | **modyfikacja** | nie kopiować całego głosu przy starcie nuty |
| DOOMSCOPE | **modyfikacja** | krótsze okno wysokości dla gestów 20–70 ms |
| Głos i sterowanie z `TuneEngine.h` | **przepisać** | siatka czasu, start głosu, latencja |
| `FxChain` | **przepisać** | zastąpić osobnymi blokami, bez `juce::Reverb` |
| Chorus (są trzy różne) | **przepisać jako jeden** | CHORUS i ENSEMBLE z kontrolą mono |
| THROW | **od podstaw** | gest co próbkę, start, lądowanie, odjazd |
| PWM SAW i związane fazy | **od podstaw** | dwie krawędzie |
| BOUNCE | **od podstaw, zrobione w prototypie** | pozycja taktu z hosta |
| MONO GUARD, CHORD, ERA | **od podstaw, zrobione w prototypie** | MEMORY zostaje na V1 |
| SCREAM, FORTUNE, CHAOS, ZAAG, kick, reverse bass | **nie przenosić** | to charakter hardstyle |

### 7.4. Wcześniejsze błędy, których nie powtarzamy

| Lekcja z repo | Zasada dla Mákiny |
|---|---|
| dopasowanie automatem dało „odkurzacz”, bo podrobiło górę szumem | najpierw struktura brzmienia, potem liczby |
| dopasowanie widma nie słyszy ataku i pisku | mierzyć w oknach czasu, osobno 0–15 ms |
| A/B samego szkieletu zostało odrzucone | właściciel dostaje dopiero kompletny, choć minimalny tor |
| ujednolicone presety z jednego szablonu brzmią tak samo | warianty różnią się gestem, falą i długością |
| widoczne gałki, które nic nie robiły | każda gałka testowana min / max |
| długość nuty jest nieznana na początku | BOUNCE korzysta z siatki BPM |
| melodia grająca sama z siebie po bezczynności | PANIC przy resecie, brak własnych nut |
| mieszanie 44,1 i 48 kHz w demie | każde narzędzie sprawdza sample rate |
| za dużo zakładek | mało parametrów na wierzchu |

---

## 8. Architektura instrumentu [W]

### 8.1. Przepływ sygnału

```mermaid
flowchart LR
  MIDI[MIDI] --> VM[Głosy: POLY / MONO / LEGATO]
  VM --> THR[THROW + glide + vibrato]
  subgraph GLOS[Jeden głos, oversampling 2x]
    THR --> A[OSC A 1-9]
    THR --> B[OSC B 1-9]
    THR --> S[SUB mono]
    B -. "SYNC / PM / RING (V1)" .-> A
    B -. PHASE LOCK .-> A
    A --> MX((MIX))
    B --> MX
    N[NOISE] --> MX
    MX --> HP[LOW CUT, śledzi nutę]
    HP --> F[FILTR LP24 / SVF]
    F --> AMP[AMP ENV]
    S --> AS[AMP ENV sub]
    AMP --> SUM(("+"))
    AS --> SUM
    SUM --> BN[BOUNCE, opcjonalny]
  end
  BN --> BUS[Suma głosów]
  BUS --> DR[DRIVE + CLEAN LOW]
  DR --> EQ[EQ]
  EQ --> DEN[DENSITY]
  DEN --> CH[CHORUS / ENSEMBLE]
  CH --> PH["PHASER (V1)"]
  PH --> DL[DELAY]
  DL --> RV[REVERB]
  RV --> ST[WIDTH + MONO BELOW + MONO GUARD]
  ST --> LIM[LIMITER]
  LIM --> OUT[OUT]
```

**Dwie świadome decyzje w torze:**
- **Sub omija LOW CUT i filtr.** Cutoff i rezonans nie zabierają dołu.
- **DRIVE działa na sumie, a nie na każdym głosie.** W mono (pito, bas, hoover) nie robi to różnicy, a kosztuje dużo mniej. Przy akordach pojawi się chropowatość. To do sprawdzenia uchem przy stabach.

### 8.2. Moduły

| # | Element | Decyzja | Uzasadnienie |
|---|---|---|---|
| 1 | Oscylatory | **2 + sub + szum** | Pito potrzebuje 1, lead 2, hoover 3 składowych, bas 2. Żadna z czterech rodzin nie potrzebuje czterech. |
| 2 | Typy | SAW, PWM SAW, PULSE, TRIANGLE, SINE, DUO | Wavetable nie wynika z researchu. |
| 3 | Unison | 1–9 na oscylator, rozkład CLASSIC | 7 to wzór JP, 9 to zapas. |
| 4 | Filtry | 1 główny + low cut śledzący nutę | Dwa pełne filtry podwoiłyby najdroższy element. |
| 5 | Modulacja | stałe połączenia w MVP, matryca 8 w V1 | Najczęstsze rzeczy mają własne gałki. |
| 6 | Obwiednie | AMP, FILTER; MOD w V1; THROW osobno | rozdz. 6.3 |
| 7 | LFO | własne PWM i vibrato w MVP, 2 ogólne w V1 | hoover działa bez matrycy |
| 8 | Efekty | jak na schemacie | rozdz. 6.5 |
| 9 | Makra | ERA, BITE, SPRING, SPACE | rozdz. 9.4 |
| 10 | Głosy | 8 domyślnie, 16 maks. | akord 4 nuty z wybrzmieniem |
| 11 | Presety | plik `.mkn`, tylko zmienione wartości + wersja + ziarno + metadane | brakujący parametr = wartość domyślna |
| 12 | Jakość | DRAFT / NORMAL / HIGH, osobno render | rozdz. 6.6 |

### 8.3. Budżet CPU

Procesor testowy: Intel Xeon 2,3 GHz, jeden rdzeń, 48 kHz, bufor 512. **Kolumna „szacunek” to obliczenie z pomiarów elementów, nie pomiar gotowej wtyczki.** Zakłada, że 2x podwaja koszt głosu, i nie zawiera samego filtra oversamplingu.

Zmierzone elementy [P]: piła ok. 0,015 %, drabinka stereo 0,33 %, pogłos 1,14 %, delay 0,22 %, limiter 0,19 %, kompresor 3 pasm 0,18 %, chorus 0,11 %, przester klasy SCREAM 2x ok. 0,6 %. Cały 4TUNE: 8 nut × 14 pił = 4,3 %, z efektami 6,4 %.

| Sytuacja | Szacunek w NORMAL 2x | Limit do przyjęcia [W] |
|---|---|---|
| pito, 1 głos, przester | ok. 1,3 % | 3 % |
| hoover H3, 1 głos | ok. 1,6 % | 4 % |
| lead L2, akord 4 nut + efekty | ok. 5 % | 8 % |
| 8 głosów × 18 pił + wszystkie efekty | ok. 12 % | 15 % |
| 16 głosów × 18 pił + wszystkie efekty | ok. 22 % | 25 % |

Najdroższa jest **drabinka**, nie piły: jedna stereo kosztuje tyle co około 22 piły. Tam szukamy oszczędności najpierw. Na komputerze właściciela trzeba to zmierzyć osobno.

---

## 9. Funkcje autorskie [W]

### 9.1. Propozycje i problemy, które rozwiązują

| Funkcja | Problem producenta | Jak działa | Etap |
|---|---|---|---|
| **THROW** | Pito robi się dziś obwiednią wysokości, pitch bendem albo obróbką audio [Ź2][Ź25]. Ruch trzeba składać z kilku miejsc | jeden moduł: skąd nuta startuje, jak ląduje, dokąd odjeżdża, czy na każdej nucie, czy tylko na początku frazy | MVP |
| **BOUNCE** (zatwierdzone) | Bas trzeba ręcznie docinać do BPM i pilnować, by nie wszedł na kick [Ź3] | nuta sama kończy się przed następnym kickiem, w procentach ćwierćnuty. AMOUNT ustala siłę, FADE i SHAPE kształt. Drugi tryb DUCK ścisza długą nutę na każdym kicku. Zmiana tempa niczego nie psuje. Domyślnie wyłączone | MVP |
| **OCTAVE LAYER** | Oktawowy bas wymaga osobnej ścieżki z bardzo krótkimi nutami [Ź3] | dolna warstwa z własną długością w tym samym głosie | MVP |
| **ERA** | Jeden głos brzmi klasycznie, wiele rozstrojonych nowocześnie [Ź2]. Przejście wymaga kilku gałek | jedna gałka od klasyki 1995–2005 (0 %) do współczesnej Mákiny (100 %) | MVP |
| **MONO GUARD** | Szeroki lead potrafi zniknąć po zsumowaniu do mono | zwęża stereo dopiero, gdy strata przekracza 3 dB | MVP |
| **CHORD** | Klasyczny stab to jeden akord przesuwany równolegle | akord pod jednym klawiszem | MVP, własny akord (MEMORY) w V1 |

### 9.2. Ograniczenie BOUNCE

Wtyczka nie wie w chwili startu, jak długa będzie nuta. Zna za to pozycję w takcie i tempo z FL, więc może wyliczyć następny kick na siatce ćwierćnut. Gdy transport stoi, BOUNCE liczy od początku nuty. Kicki poza siatką nie będą rozpoznane. Siatkę można zmienić na 1/8 lub 1/2.

### 9.3. Zakres

| MVP – pierwszy prototyp | V1 – pełna pierwsza wersja | FUTURE |
|---|---|---|
| 2 osc + sub + szum | sync, PM, ring | wavetable |
| THROW, vibrato, glide, BOUNCE, OCTAVE LAYER | strojenie BOUNCE po odsłuchu | rysowane obwiednie |
| LP 24, SVF, low cut KEY | MOD ENV, 2 LFO, matryca 8 | drugi pełny filtr |
| AMP i FILTER ENV, CHORD | MEMORY, STRUM | piano stab z własnych nagrań |
| DRIVE, EQ, DENSITY | phaser | flanger, dekorelacja |
| chorus, delay, pogłos, ERA, MONO GUARD | makra BITE, SPRING, SPACE | „surowa” piła jak w JP |
| 128 parametrów | +60, razem 188 | import własnych fal, arpeggiator |

Poza zakresem: kick i rozbudowany sekwencer.

### 9.4. Mapowanie makr (pierwsza propozycja)

| Makro 0 → 100 % | Zmiany dodawane do gałek |
|---|---|
| **ERA** | detune do +14 ct, spread do +75 pkt, +0 → +6 pił, cutoff +0,4 okt., WIDTH +20 pkt, DENSITY +35 pkt, trochę pogłosu (jeśli włączony). Tak działa w prototypie |
| **BITE** | cutoff +1,5 okt., drive +12 dB, EQ MID +4 dB przy 2,5 kHz, rezonans +10 pkt |
| **SPRING** | AMP i FILTER decay × 0,5, filtr env +1,5 okt., THROW TIME × 0,6 |
| **SPACE** | delay mix +20 pkt, pogłos mix +25 pkt, low cut pogłosu do 400 Hz |

ERA zmienia liczbę głosów, więc nowe głosy muszą wchodzić płynnie, przez głośność. W prototypie działa to bez trzasku [P].

---

## 10. Parametry

Pełny rejestr dla ChatGPT z zakresami, zależnościami i danymi do wizualizacji: **[PARAMS.md](PARAMS.md)**.

---

## 11. Pierwszy prototyp: PITO

### 11.1. Dlaczego PITO, a nie coś innego

| Kryterium | Pito | Lead | Hoover | Bas |
|---|---|---|---|---|
| Najprostszy tor | **1 osc** | 2 osc | 3 składowe + chorus | 2 osc + timing |
| Nowy klocek potrzebny później gdzie indziej | **THROW** | brak | PWM SAW | BOUNCE |
| Różni się od naszych wtyczek | **tak** | słabo, 4TUNE to robi | częściowo, 5CR34M ma hoovery | częściowo, RE4GE |
| Metoda opisana przez producenta gatunku | **tak** [Ź2] | ogólnie | tak, ale poza gatunkiem | tak [Ź3] |
| Da się ocenić solo | **tak** | tak | tak | nie, potrzebny kick |

**Po pomiarze:** tor pito to dziś DUO + 2 piły, więc kolumna „najprostszy tor” opisuje metodę z forum (wariant P4).

**Kontrargument:** jedno ze źródeł uznaje za główny znak gatunku lead na off-beat, a nie pito [Ź18]. Dlatego LEAD jest drugi. Używa tego samego toru i tylko dodaje unison oraz obwiednię filtra.

**Kolejność po decyzji właściciela:** najpierw wspólne moduły, bas, leady i hoovery. PITO po dostarczeniu referencji.

### 11.2. Plan

| Krok | Co robię | Kiedy przechodzimy dalej |
|---|---|---|
| 0 | Właściciel daje 3–5 przykładów pito i mówi, które są „te” | wiadomo, o jaki dźwięk chodzi |
| 1 | DOOMSCOPE: ruch wysokości, harmoniczne, obwiednia, stereo | mam zmierzony gest, nie zgadnięty |
| 2 | Szkic offline: 1 osc → THROW → LP 24 → AMP → SOFT | brak trzasków i aliasingu ponad próg |
| 3 | Warianty P1–P4 z rozdz. 3.4, poprawione o wynik kroku 1 | cztery wyraźnie różne brzmienia |
| 4 | A/B przy równej głośności (±0,2 LU), ta sama nuta i fraza, losowa kolejność, bez opisów | właściciel wskazuje kierunek |
| 5 | Rejestry: C5, G5, C6, G6 | charakter zostaje, nic nie kłuje |
| 6 | W miksie: 170 BPM, kick i bas, suche i z delayem | pito przebija się bez podkręcania |
| 7 | Dwie rundy poprawek najbliższego wariantu | właściciel mówi „to jest to” |
| 8 | Dopiero wtedy silnik C++ w `Makina/Source/DSP/`, zgodny ze szkicem | różnica szkic / wtyczka poniżej −60 dB |

Zasada: jeśli po dwóch rundach dalej „nie to”, zmieniam **źródło** dźwięku, a nie jego obróbkę. To główna lekcja z trzasku w 4GE.

**Szkic toru już zmierzony [P]** (1 piła, LP 24 9 kHz, rezonans 15 %, SOFT +12 dB, zjazd +24 st / 40 ms, mierzona nuta po zjeździe):

| Nuta | Aliasing 1x | 2x | 4x | Środek ciężkości widma (2x) |
|---|---|---|---|---|
| C4 | −52 dB | −63 | −70 | 464 Hz |
| C5 | −50 | −60 | −67 | 821 Hz |
| C6 | −47 | −56 | −64 | 1440 Hz |
| G6 | −45 | −55 | −62 | 1993 Hz |

NORMAL 2x daje więc co najmniej −54 dB dla nut od C4 do G6. Dalsza poprawa w HIGH i przy eksporcie.

### 11.3. Prototyp silnika – stan

Kod: `Makina/Source/DSP/` (`Engine.h`, `Blocks.h`, `ParamList.h`), test: `Makina/Tests/EngineTest.cpp`. To sam dźwięk, bez wtyczki, GUI i presetów. Używa bloków z `Shared/Source`.

| Działa | Jeszcze nie działa |
|---|---|
| OSC A/B (6 fal, unison, PWM, blokada fazy), SUB, NOISE | CROSS (SYNC / PM / RING) |
| THROW z synchronizacją BPM, glide, vibrato | dalsze referencje pitos |
| LP 24, LP 12, BP 12, HP 12, low cut KEY / FIXED | velocity > cutoff, noise tone |
| AMP ENV, FILTER ENV | MOD ENV, LFO 1/2, matryca |
| BOUNCE: CUT, DUCK, AMOUNT, GAP, FADE, SHAPE, OCTAVE LAYER | kick poza siatką |
| CHORD, POLY / MONO / LEGATO | MEMORY, STRUM |
| DRIVE, EQ, DENSITY, CHORUS / ENSEMBLE, DELAY, REVERB | PHASER |
| ERA, WIDTH, MONO BELOW, MONO GUARD, LIMITER | BITE, SPRING, SPACE, HQ RENDER |

**Wyniki testów [P]** (Linux, 44,1 kHz, 2x, o ile nie podano inaczej):

| Test | Wynik |
|---|---|
| bufor 1, 16, 64, 100, 441, 2048 i losowy wobec 512 | identycznie co do bitu |
| dwa rendery i nowa instancja | identycznie co do bitu |
| alokacje pamięci w czasie grania | 0 |
| powtórzona nuta w MONO | bez skoku |
| poziom przy 44,1 / 48 / 88,2 / 96 kHz | różnica do 0,02 dB |
| BOUNCE przy 150 / 170 / 190 BPM | cisza przed kickiem w każdym tempie |
| BOUNCE AMOUNT 50 % | −6,0 dB |
| BOUNCE OFF i DENSITY 0 % | sygnał nietknięty co do bitu |
| 1500 losowych ustawień | bez NaN i Inf, szczyt poniżej 0 dBFS |
| 64 presety fabryczne | grają, bez przesterowania wyjścia, strata w mono do 3,0 dB |
| aliasing piły i PWM, A4 / C6 / C7, także z SOFT +18 dB | 2x: −53 dB lub lepiej, 4x: −62 dB lub lepiej |
| BASS KEEP 0 / 70 / 100 % przy rezonansie 60 % | −10,5 / −1,8 / +0,3 dB |
| latencja | 115 próbek, stała |

**CPU, pojedynczy przebieg na współdzielonej maszynie** (wyniki wahały się o ok. 45 % między przebiegami, więc to rząd wielkości): bas, 1 glos 1,6 %, hoover + efekty 5,8 %, 8 glosow x 18 pil + efekty 17,3 %, 16 glosow x 18 pil + efekty 31,2 %. Dwa najcięższe scenariusze mogą przekraczać limity z rozdz. 8.3. Optymalizacja jest przed nami.

**Czego testy nie mówią:** czy to brzmi jak Mákina. Nie słyszałem tych plików. FL Studio i Windows nie były sprawdzane. HARD działa na razie w 2x, bez osobnego 4x z rozdz. 6.4.

### 11.4. Referencja pito 01 – pomiar i dopasowanie

Plik MP3 od właściciela: jedno pito, C4, cztery ćwierćnuty przy 170 BPM. Plik nie trafia do repo.

| Cecha | Pomiar [P] |
|---|---|
| Budowa | dwa czyste, równe tony: nuta (262 Hz) i dwie oktawy wyżej (1047 Hz) |
| „Brud” | zachowuje się jak dwie ciche piły rozstrojone łącznie o ok. 2 ct, po jednej na kanał. Interpretacja z zaniku H2 (ok. 0,85 s) i H3 (ok. 0,57 s) |
| Zjazd wysokości | start ok. +47 st, 88,2 ms do nuty. 1/16 przy 170 BPM to 88,2 ms |
| Kształt zjazdu | ucięta eksponenta, k ≈ 2,0. Średni błąd 0,1 półtonu, wobec 0,3 dla krzywej potęgowej |
| Głośność | najgłośniej na zjeździe, po 100–150 ms ok. 5 dB ciszej, potem prawie płasko |
| Stereo | poniżej ok. 300 Hz praktycznie mono, wyżej szerzej. Strata w mono 0,25 dB |

**Co zmieniło się w silniku:** nowa fala DUO z `oa_harm`, THROW do ±60 st (było ±36), krzywa eksponencjalna i `thr_sync` w rytmie BPM.

**Wynik:** wariant P1 różni się od referencji średnio o 4,9 dB w uśrednionych pasmach, liczonych co ok. 6–23 ms (środek i boki razem). Pierwsza próba miała 17,0 dB. Dwa główne tony trzymają się w granicach ok. 3 dB. Największa różnica: cichsza góra powyżej 8 kHz w pierwszych 20 ms i drobny kształt „brudu” w okresie. To zgodność liczb, nie dowód na zgodność brzmienia.

**Decyzja właściciela (2026-12-26): P1 brzmi jak referencja, „1:1”.** Wariant P1 DOBLE jest zatwierdzony i zamrożony. Test silnika porównuje go z zapisanym wzorcem.

**Błędne założenia, które to obaliło:** jedna piła jako podstawa, zjazd +7…+24 st, rejestr C5–C7, filtr 5–9 kHz. Jedna referencja nie opisuje jednak wszystkich pitos.

---

## 12. Plan testów

| Test | Jak | Warunek zaliczenia [W] |
|---|---|---|
| Sample rate 44,1 / 48 / 88,2 / 96 kHz | ta sama fraza | poziom ±0,5 dB, wysokość ±1 ct, centroid ±3 % |
| Rozmiar bufora 1, 16, 32, 64, 100, 441, 512, 1024, 2048 i losowy | porównanie z 512 | **identycznie co do bitu** |
| Aliasing | nuty C2–C8, każda fala, każdy przester | NORMAL ≤ −50 dB, HIGH ≤ −60 dB, w tym samym pomiarze co rozdz. 6 |
| Filtr | losowy cutoff co próbkę, rezonans 100 %, 10 s | szczyt < +12 dBFS przed limiterem, bez NaN |
| NaN i Inf | każdy parametr min / max + 2000 losowych ustawień | zero przypadków |
| DC offset | 2 s nuty każdej fali z TUBE | < −60 dBFS |
| Trzaski | powtórzona nuta, legato, kradzież, sinus | skok ≤ 2× największy normalny skok fali |
| Automatyzacja | każda automatyzowana gałka 0 → 100 % w 50 ms | brak schodków, brak skoku poziomu > 3 dB na próbkę |
| Zmiana presetu podczas grania | 100 zmian | bez trzasku, stare głosy gasną ≤ 10 ms |
| CPU | scenariusze z rozdz. 8.3 | w limicie |
| Polifonia | 16 + 20 nut naraz | bez trzasku i bez przekroczenia limitu |
| Mono | suma L+R dla presetów fabrycznych | strata ≤ 3 dB, poniżej 150 Hz ≤ 0,5 dB |
| Zapis i odczyt projektu | zapis, zamknięcie, odczyt, render | identycznie co do bitu |
| Powtarzalność | dwa rendery po `reset()` | identycznie co do bitu |
| Latencja | impuls przez całą wtyczkę | zgłoszona = zmierzona ±0,5 próbki, w każdym trybie |
| Wątek audio | test z podmienionym `malloc`, blokadą i plikami | zero wywołań |
| Bezczynność | 10 min ciszy po akordzie | cyfrowa cisza |
| Każda gałka działa | min i max | mierzalna zmiana |
| FL Studio | otwarcie, zamknięcie, Replace, eksport WAV | ręcznie przez właściciela na Windows |

---

## 13. Kontrola brzmienia

Testy mówią, czy wtyczka jest poprawna. **Czy brzmi jak Mákina, decyduje właściciel.** Żaden pomiar z tego dokumentu nie jest dowodem na autentyczność.

---

## 14. Biblioteka presetów V1

| Kategoria | Liczba | Zakres |
|---|---|---|
| PITOS | 14 | suche, z dołu, długie, legato, rezonansowe |
| LEADS | 14 | klasyczne, hymnowe, off-beat |
| HOOVERS | 8 | klasyczne, stab, szerokie |
| OFFBEAT BASS | 12 | suche, piłowe, gumowe, z oktawą |
| STABS & PLUCKS | 9 | akordy, krótkie melodie |
| ACID & FX | 7 | acid, lasery, przejścia |
| **Razem** | **64** | |

**Stan:** wszystkie 64 presety zatwierdził właściciel (2026-12-26), lista w [PRESETS.md](PRESETS.md). Test silnika pilnuje, żeby się nie zmieniły.

- Preset trafia do biblioteki po „tak” właściciela, nie po teście.
- Dwa presety w kategorii muszą różnić się falą, gestem lub długością, nie tylko cutoffem.
- Poziom wyrównany w obrębie kategorii do ±1 LU na tej samej frazie.
- Każdy preset ma metadane: kategoria, zakres klawiatury, sugerowany tryb MONO / POLY, okolice tempa.
- Nazwy własne. Bez nazwisk artystów, tytułów utworów i cudzych presetów.

---

## 15. Rekomendacja

Bas, leady i hoovery rozwijamy teraz. Gdy przyjdą referencje, pierwszym brzmieniem do dopracowania jest **PITO**, z wariantem **P1 DOBLE** jako punktem odniesienia, bo jest dopasowany do referencji 01. P2–P4 sprawdzają, w którą stronę ucho właściciela chce iść: agresywniej, bardziej nosowo czy prościej, na jednej pile.

---

## 16. Decyzje i pytania

### Decyzje właściciela (2026-12-25)

| Temat | Decyzja |
|---|---|
| PITO | Wysokie, piszczące, agresywne i sprężyste, jak w klasycznej hiszpańskiej Mákinie. Pierwsza referencja odtworzona. **P1 DOBLE zatwierdzony: „1:1”** (rozdz. 11.4) |
| BOUNCE | **Tak.** Automatyczne skracanie przed kickiem, synchronizacja z BPM, regulacja intensywności i kształtu, opcjonalne |
| OTT | **Tak**, jako DENSITY, domyślnie 0 % |
| Zakres epok | Klasyczna Mákina 1995–2005 **i** współczesne odmiany |

### Otwarte pytania

1. **Który kształt BOUNCE jest najbliżej?** Do odsłuchu w `1_bas_BOUNCE.wav`.
2. **ERA:** czy jedna gałka od klasyki do współczesności ma sens w tej postaci?
3. **OCTAVE LAYER i MONO GUARD:** zostawić?
4. **W jakim tempie najczęściej będziesz robił Mákinę?** Testy są w 170 BPM.
5. **Które utwory z listy referencji masz w bibliotece?**
6. **Czy sprzęt z lat 90. ma być wzorem brzmienia, czy tylko inspiracją?**

---

## 17. Czego nie udało się ustalić

- Jakim sprzętem zagrano konkretne pitos, leady i basy z lat 90.
- Technik produkcji Pastisa, Buenriego, Skudera, Metralli, Konika i Pildo.
- Czegokolwiek pewnego o DJ Xavi BCN.
- Treści tutoriali wideo Fires i rozmowy wideo z Ruboyem. Czytałem tylko strony tekstowe. **To najlepszy następny trop:** wideo mogą pokazywać dokładne ustawienia.
- Ustawień z japońskiego tutorialu screecha, bo są tylko na obrazku.
- Pełnego tekstu artykułu Resident Advisor o historii gatunku.
- Danych z instrukcji Virusa, Supernovy, JP-8000 i syntezatorów oznaczonych [O].

---

## 18. Źródła

| Nr | Źródło | Rodzaj |
|---|---|---|
| Ź1 | [Hispasonic – Conectados con Ruboy](https://www.hispasonic.com/tutoriales/musica-makina-conectados-ruben-moreno-ruboy/46063) (ES) | wywiad |
| Ź2 | [Makina Mania – Tutoriales de producción (Makina edition)](https://www.makinamania.net/index.php?topic=231119.30) (ES) | producent, forum |
| Ź3 | [Gil – J-Makina / Makina no tsukurikata, cz. 1](https://grimoire-gil-untitled.hatenablog.jp/entry/2023/03/13/002222) (JP) | tutorial |
| Ź4 | [Producción Newstyle avanzado – temario](https://produccionnewstyleavanzado.wordpress.com/temario/) (ES) | program kursu |
| Ź5 | [youym014 – screech w stylu M-Project w Synth1](https://youym014.hateblo.jp/entry/2015/03/19/125709) (JP) | tutorial |
| Ź6 | [Wikipedia ES – Mákina](https://es.wikipedia.org/wiki/Makina) | encyklopedia |
| Ź7 | [Remember4live – Historia Makinera](https://remember4live.es.tl/Historia-Makinera.htm) (ES) | społeczność |
| Ź8 | [Resident Advisor – A History of Mákina in Ten Tracks](https://ra.co/features/4340) (EN) | prasa, tylko fragment z wyszukiwarki |
| Ź9 | [es-academic – Mákina](https://es-academic.com/dic.nsf/eswiki/763065) (ES) | starsza kopia Wikipedii |
| Ź10 | [Discogs – Pont Aeri Vol. 4](https://www.discogs.com/release/371479-Dj-Skudero-Xavi-Metralla-Pont-Aeri-Vol-4) | baza wydań |
| Ź11 | [Makina Mania – Historia de salas y djs](https://www.makinamania.net/index.php?topic=50942.15) (ES/CA) | forum |
| Ź12 | [Diari d’Andorra – wywiad z DJ Buenrim](https://www.diariandorra.ad/la-contra/260313/dj-buenri-els-joves-han-redescobert-musica-makina_191857.html) (CA) | wywiad |
| Ź13 | [Wikipedia – The New Monkey](https://en.wikipedia.org/wiki/The_New_Monkey) | encyklopedia |
| Ź14 | [Skiddle – Makina and the North East](https://www.skiddle.com/news/all/Makina-and-the-North-East-From-Import-to-Institution/61314/) (EN) | wywiady |
| Ź15 | Amazon JP: [UMC Vol. 8](https://www.amazon.co.jp/UNDERGROUND-MAKINA-CONNECTIONZ-DEPATH-M-Project/dp/B005VXQAS2), [UMC Vol. 15](https://www.amazon.co.jp/UNDERGROUND-MAKINA-CONNECTIONZ-VOL-15-M-Project/dp/B00KDZH21C) (JP) | opis wydawcy |
| Ź16 | [Ameblo x-hard – czym jest Mákina](https://ameblo.jp/x-hard/entry-11659334857.html), [Billboard Japan – Land of Passion 2](https://www.billboard-japan.com/goods/detail/33217) (JP) | blog, sklep |
| Ź17 | [Wikipedia EN – Mákina](https://en.wikipedia.org/wiki/M%C3%A1kina) | encyklopedia |
| Ź18 | [EDM no Tami – Maquina](https://edmnotami.com/maquinamakina%E3%81%A8%E3%81%AF%EF%BC%9F/) (JP) | blog |
| Ź19 | [DJ Mag – Patrick Topping](https://djmag.com/cover-features/patrick-topping-northern-powerhouse) | prasa |
| Ź20 | [soundwitches – What is Makina](https://note.com/soundwitches/n/n6ec23df11a63?hl=en) | blog |
| Ź21 | [Melodigging – Makina](https://www.melodigging.com/genre/makina) | katalog, słabe źródło |
| Ź22 | [Wikipedia – Pastis & Buenri](https://en.wikipedia.org/wiki/Pastis_%26_Buenri) | encyklopedia |
| Ź23 | [Discogs – Pont Aeri Trilogy](https://www.discogs.com/release/152698-Various-Pont-Aeri-Trilogy), [wersja promo](https://www.discogs.com/release/4922564-Various-Pont-Aeri-Trilogy) | baza wydań |
| Ź24 | [Hard Dance Wiki – Makina](https://harddance.fandom.com/wiki/Makina) | społeczność |
| Ź25 | [Makina Mania – A la hora de sintetizar un pitido](https://www.makinamania.net/index.php?topic=38648.0) (ES, 2005) | forum archiwalne |
| Ź26 | [Gearnews – Roland Alpha Juno](https://www.gearnews.com/roland-alpha-juno-synth/) | prasa techniczna |
| Ź27 | [Wikipedia – Hoover sound](https://en.wikipedia.org/wiki/Hoover_sound) | encyklopedia |
| Ź28 | [Sound On Sound – Alpha Juno 1 & 2](https://www.soundonsound.com/reviews/roland-alpha-juno-1-2) | prasa techniczna |
| Ź29 | [Roland JUNO-2 Owner’s Manual](https://archive.org/stream/synthmanual-roland-juno-2-owners-manual/rolandjuno-2ownersmanual_djvu.txt) | oficjalna instrukcja, skan |
| Ź30 | [The Sober Raver – The Hoover](https://thesoberraver.substack.com/p/the-hoover-how-one-ridiculous-synth) | blog |
| Ź31 | [Vintage Synth Explorer – hoover crew](https://forum.vintagesynth.com/viewtopic.php?t=41373&start=15) | forum |
| Ź32 | [Midnight Rebels – hoover](https://midnightrebels.com/hoover-sound-joke-preset-90s-rave-history/) | blog |
| Ź33 | [Gearspace – Alpha Juno 2](https://gearspace.com/threads/finally-i-got-me-the-alpha-juno-2.513685/page-7) | forum |
| Ź34 | [Discogs – Makina Klassix](https://www.discogs.com/release/4115596-Various-Makina-Klassix) | baza wydań |
| Ź35 | [Discogs – Pont Aeri For The Eternity](https://www.discogs.com/master/770515-Various-Pont-Aeri-For-The-Eternity) | baza wydań |
| Ź36 | [Wikipedia – Roland Alpha Juno](https://en.wikipedia.org/wiki/Roland_Alpha_Juno) | encyklopedia |
| Ź37 | [Synth Anatomy – JE-8086 i Super Saw](https://synthanatomy.com/2026/01/je-8086-roland-dsp-emulator-insights-and-the-supersaw-is-no-longer-a-mystery.html) | prasa techniczna |
| Ź38 | [Ato Synth – kod Super Saw](https://atosynth.blogspot.com/2026/01/the-super-saw-code-from-usual-suspects.html) | blog techniczny |
| Ź39 | [Współczynniki z pracy A. Szabo „How to Emulate the Super Saw” (KTH 2010)](https://gist.github.com/audionerd/fe50790b7601cba65ddd855caffb05ad) | kod na podstawie pracy |
| Ź40 | [V. Välimäki – Virtual analog](https://www.musica.ed.ac.uk/wp-content/uploads/Manual_Upload/Valimaki-Virtual-analog.pdf) | wykład DSP |
| Ź41 | [KVR – Roland Supersaw](https://www.kvraudio.com/forum/viewtopic.php?p=4644620) | forum DSP |
| Ź42 | [F. Esqueda – Aliasing Reduction in Nonlinear Audio](https://aaltodoc.aalto.fi/items/a46ae786-3014-4c49-a409-957b4c330bcd) (w tym „Rounding corners with BLAMP”, DAFx-16) | doktorat |
| Ź43 | [Albertini i in. – ADAA in Wave Digital Filters, DAFx-20](https://re.public.polimi.it/retrieve/e0c31c10-6d11-4599-e053-1705fe0aef77/DAFx2020_paper_35.pdf), [Bilbao i in. 2017](https://core.ac.uk/download/322479137.pdf), [CCRMA – ADAA w praktyce](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html) | publikacje DSP |
| Ź44 | [Synthtopia – JP6K](https://www.synthtopia.com/content/2011/03/28/super-saw-synth-for-windows/) | prasa techniczna |

**Zakres czytania:** strony Ź1, Ź2 (jedna strona wątku), Ź3, Ź5, Ź25 i Ź39 otworzyłem i przeszukałem pod kątem szczegółów. Pozostałe znam z fragmentów zwróconych przez wyszukiwarkę, więc przed cytowaniem ich dalej warto je otworzyć.

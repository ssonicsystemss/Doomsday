# MAKINA v0.1 – wersja testowa

Syntezator do Mákiny (VST3, FL Studio, Windows). Dźwięk i presety są gotowe do testów. **Okno jest tymczasowe**, docelowy wygląd robi ChatGPT.

## Instalacja
1. Pobierz `MAKINA-VST3-Windows.zip` z Releases (tag `makina-latest`) i rozpakuj.
2. Skopiuj folder `MAKINA.vst3` do `C:\Program Files\Common Files\VST3`.
3. W FL Studio: Options → Manage plugins → Find installed plugins, potem dodaj MAKINA jako instrument.

**up4date:** jeśli masz program up4date, sam instaluje i podmienia MAKINA (gdy FL Studio jest zamknięte). Wtedy kroki 1 i 2 pomijasz.

## Co jest w środku
- 64 presety: pitos, leady, hoovery, bas, pianina i organy, acid i efekty. Lista po lewej, klik wczytuje.
- **THROW** – „rzut” wysokości na początku nuty, serce pito. START = z jak wysoka, TIME albo 1/64–1/8 = jak długo.
- **BOUNCE** – bas ucina się przed kolejnym kickiem, w rytmie projektu. GAP = ile ciszy, FADE i SHAPE = jak gaśnie, DUCK = ściszanie po kicku.
- **DENSITY** – gęstość w stylu OTT, 0 % = wyłączone. **ERA** – 0 = klasyka 1995–2005, 100 = nowocześnie.
- OUTPUT 1x / 2x / 4x – jakość. 2x to brzmienie, na którym presety zostały zatwierdzone.
- SAVE zapisuje własny preset do `Dokumenty / MAKINA / Presets`. Projekt FL zapamiętuje wszystkie ustawienia.

Okno pokazuje najważniejsze gałki. Reszta działających parametrów jest dostępna w hoście (automatyzacja).

## Czego jeszcze nie ma
CROSS, LFO 1 / 2, MOD ENV, PHASER, macierz modulacji, strum i pamięć akordów (akord MEMORY na razie nic nie robi), makra BITE / SPRING / SPACE.

## Dla programistów
- Silnik `Source/DSP/Engine.h` (bez GUI i plików), parametry `Source/Parameters/ParamInfo.h`, ID zamrożone w `Tests/param_ids.txt` (tylko dopisywanie na końcu).
- **GUI (ChatGPT):** podmienia tylko `Source/PluginEditor.h/.cpp`. Kontakt z dźwiękiem: `processor.apvts` (ID z `Docs/PARAMS.md`) i metody `PresetHost`.
- Opis: `Docs/PARAMS.md`, `Docs/PRESETS.md`, `Docs/RESEARCH_DSP.md`. `ParamList.h`, `ParamInfo.h` i `FactoryPresets.h` są wygenerowane.
- Testy: `Tests/RenderTest.cpp` (wtyczka), `Tests/EngineTest.cpp` (sam silnik, z zatwierdzonym brzmieniem w `PresetGold.h`).

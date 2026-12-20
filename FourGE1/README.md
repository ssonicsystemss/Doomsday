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
- Źródło SINE (909 / BD / HYBRID / NOISE / SAMPLE w etapie 3).
- Dodaj / duplikuj / usuń / zmień nazwę / kolor / kolejność lane, wszystko z cofaniem (Ctrl+Z).
- Silnik 4x oversampling, wynik nie zależy od rozmiaru bufora.

## Czego jeszcze nie ma
- Docelowe GUI (czeka na Twój wybór układu ekranu KICK: A / B / C).
- Łańcuch PRE EQ → DIST → POST EQ → DIST2 → ASYM → CLIPPER, makra, wersje, eksport.

## up4date
Na razie budowany tylko testowo (CI artefakt `4GE-v1-VST3-Windows`). Przy przełączeniu nowy 4GE
zastąpi stary jako aktualizacja 4GE, a stary zostanie jako **4GE OLD** (stare projekty dalej działają).

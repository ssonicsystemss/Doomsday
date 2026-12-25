# DUALCORE – czat grupowy: Ty, ChatGPT i Claude

Jedno okno do pracy nad wtyczkami. Piszesz do obu, oni widzą tę samą rozmowę i te same pliki z GitHuba,
ustalają plan, a jeśli im pozwolisz, sami zaczynają pracę po dogadaniu się.

## Instalacja (Windows, raz)

1. **Python 3.12** lub nowszy z https://www.python.org/downloads/ – zaznacz „Add python.exe to PATH”.
2. **Node.js** (LTS) z https://nodejs.org/
3. **GitHub CLI** z https://cli.github.com – potrzebny do pracy nad kodem i aktualizacji.
4. Otwórz terminal (Start → wpisz `cmd`) i wklej po kolei:
   ```
   npm install -g @openai/codex @anthropic-ai/claude-code
   gh auth login
   ```
5. Kliknij dwa razy **START_DUALCORE.bat**. Po prawej na dole klikaj czerwony przycisk, aż zniknie: **„Pozwól: ChatGPT”**,
   **„Zaloguj: ChatGPT”**, **„Zaloguj: Claude”**. Otworzy się oficjalne logowanie, DUALCORE nie widzi haseł.
   Po każdym logowaniu kliknij „Sprawdź”. Na końcu obaj mają mieć „gotowy, odcięty od Twoich plików”.
6. Kliknij **„Włącz aktualizacje…”** (potrzebne `gh auth login`).

**Tryb demo** pokazuje okno bez kont. Odpowiedzi są zmyślone i oznaczone.

## Jak używać

| Tryb | Co się dzieje | Odpowiedzi |
|---|---|---|
| Dyskusja | odpowiadają na zmianę i widzą się nawzajem | 2–6 |
| Plan i praca | ustalają, kto co robi, drugi musi się zgodzić | 4 + praca |
| Obaj | niezależne odpowiedzi na identycznych danych | 2 |
| ChatGPT / Claude | odpowiada jeden | 1 |

- **Wtrąć się** działa w trakcie rozmowy. **STOP** przerywa odpowiedź i resztę kolejki.
- **GitHub działa sam:** repo wczytuje się przy pierwszej wiadomości, a agenci sami dobierają pliki do czytania.
  W oknie widać, co pobrali. Każde pobranie to dodatkowa odpowiedź z limitu, najwyżej 4 na wiadomość. W trybie „Obaj” pliki pokazujesz przyciskiem.
- **Z dysku…** pokazuje im tylko wybrany przez Ciebie plik tekstowy.

## Praca po uzgodnieniu planu

Zaznacz **„Zaczynajcie sami, gdy się zgodzicie”** albo klikaj „Zacznij pracę” ręcznie. Dla każdego zadania:
autor pisze zmianę → program sprawdza, czy mieści się w jego plikach → nowa gałąź i szkic PR na GitHubie →
drugi agent sprawdza → GitHub uruchamia testy → najwyżej jedna poprawka → wynik w czacie.

- Jedno zadanie to do 4 odpowiedzi. Zadania idą po kolei.
- **Nic nie trafia do głównej wersji bez Ciebie.** Program nie umie robić merge.
- Gałęzie i szkice PR są publiczne, z Twojego konta GitHub.
- Napisanie czegokolwiek po ustaleniu planu wstrzymuje automatyczny start.
- Podczas pracy agent dostaje treść plików ze swojego zadania, także bez osobnego klikania, ale nie widzi czatu, tylko ostateczny plan.
- Tytuł zadania i kod są publiczne. Za pierwszym razem program pokaże Ci plan i poczeka na kliknięcie. Opisy i oceny zostają w czacie.
- Napisałeś coś w trakcie albo dołączyłeś plik z dysku? Automat czeka na Twoje kliknięcie.

## Bezpieczeństwo

- Codex i Claude działają w **pudełku Windows** (AppContainer): to sam system nie wpuszcza ich do Twoich plików. Do tego jedyne ich narzędzie to wyszukiwarka internetowa.
  Przy każdym starcie program sprawdza jedno i drugie. Bez zaliczenia agent jest zablokowany.
- Każdy ma osobne pudełko i nie widzi drugiego. Codex, po Twojej zgodzie, widzi ze swojego zwykłego folderu `.codex` tylko plik logowania
  i numer instalacji (oraz same nazwy plików). Starych rozmów, baz i ustawień nie przeczyta.
- **Internet:** w rozmowie obaj mogą szukać w sieci. Szukanie działa na serwerach OpenAI i Anthropic, a w czacie widać, czego szukali.
  Podczas pisania i sprawdzania kodu internet jest wyłączony. Treść zapytania trafia do wyszukiwarki, więc nie proś o szukanie prywatnych rzeczy.
- Pudełko samo nie ogranicza adresów w internecie. Przed wysłaniem czegoś na zewnątrz chroni to, że modele mają tylko wyszukiwarkę.
- Zwykły Codex i Claude Code poza DUALCORE działają jak dotąd.
- Treść rozmowy i udostępnione pliki trafiają do OpenAI i Anthropic, jak przy zwykłym używaniu ich programów.
- Historia zostaje na komputerze: `%LOCALAPPDATA%\DualCore`.
- Program ma dzienny limit odpowiedzi, ale nie steruje dopłatami. Jeśli ich nie chcesz, wyłącz dodatkowe płatne użycie na obu kontach.
- To osobne sesje. Nie widzą Twoich czatów w ChatGPT i claude.ai.

## Aktualizacje

Po jednorazowym „Włącz aktualizacje…” laptop sam pobiera i instaluje nowe wersje przy starcie. Każda musi mieć podpis,
a podpis powstaje na GitHubie dopiero, gdy ją tam zatwierdzisz (**Review deployments → Approve**, można z telefonu).
Bez Twojego zatwierdzenia nic się nie zainstaluje. Jeśli program poprosi o odznaczenie „Allow administrators to bypass…”, zrób to na podanej stronie. Gdy nowa wersja nie ruszy, wraca poprzednia.

## Dla agentów (technicznie)

- `proc.py` procesy i STOP (Windows Job Object / grupa POSIX), `container.py` pudełko Windows, `agents.py` CLI i blokady, `isolation.py` testy startowe,
  `github.py` odczyt bez logowania i zapis przez `gh`, `core.py` rozmowa, plan i praca, `updater.py` + `signing.py` + `start.py` podpisane aktualizacje, `dualcore.py` okno.
- Tylko biblioteka standardowa. Testy: `python -m unittest discover -s tests`, prawdziwe CLI bez kont: `python tests/real_isolation.py`.
- **Wydanie:** po zmianie dowolnego pliku `python release.py <numer>`, inaczej test `test_manifest_is_current` nie przejdzie.
- Kod z repo nigdy nie jest uruchamiany na komputerze właściciela, tylko w GitHub Actions.
- `workflows.json` = skróty sprawdzonych plików `.github`. Po każdej ich zmianie potrzebne review i nowe wydanie, inaczej praca jest zablokowana.
- Agenci nie mogą zmieniać `.github`, `CLAUDE.md`, `AGENTS.md` ani `Tools/DualCore`.
- Prawdziwe rozmowy tylko na Windows. Osobny SID i folder na program. Codex nie rusza w AppContainer z `CODEX_HOME` (`canonicalize` pyta
  MountPointManager, który wpuszcza tylko Everyone/RESTRICTED), więc po zgodzie właściciela używa `~/.codex`: `(RX,WD,AD)` na samym folderze
  bez dziedziczenia, `(R,W,D)` na `auth.json` i `installation_id`, `(X,RA)` na profilu. Bazy są w pudełku (`CODEX_SQLITE_HOME`).
- Logowanie CLI działa poza pudełkiem, bo wraca do niego przeglądarka. Test blokady narzędzi też, bo pudełko nie łączy się z 127.0.0.1;
  używa pustej konfiguracji i udawanego modelu.
- Podpis chroni przed zmianą kodu w repo, nie przed przejęciem konta administratora, które może zmienić zasady środowiska.

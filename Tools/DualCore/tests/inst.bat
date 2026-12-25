@echo off
setlocal
title DUALCORE - instalacja na dysku E
set "CEL=E:\DualCore"
echo.
echo  DUALCORE: przenosi sie w calosci do %CEL%
echo.

if not exist "%~dp0pliki\start.py" goto rozpakuj
if not exist E:\ goto brakdysku

set "PATH=%PATH%;%ProgramFiles%\nodejs"
where npm.cmd >nul 2>nul
if errorlevel 1 goto braknode

mkdir "%CEL%\programy" "%CEL%\dane" "%CEL%\tmp" 2>nul
set "TEMP=%CEL%\tmp"
set "TMP=%CEL%\tmp"

echo.
echo  Sprzatam po nieudanej probie na dysku C...
call npm.cmd cache clean --force >nul 2>nul

robocopy "%~dp0pliki" "%CEL%\app" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 goto blad

echo  Instaluje Codex i Claude Code (to moze potrwac kilka minut)...
call npm.cmd install -g --prefix "%CEL%\programy" --cache "%CEL%\npm-cache" @openai/codex @anthropic-ai/claude-code
if errorlevel 1 goto blad
if not exist "%CEL%\programy\codex.cmd" goto blad
if not exist "%CEL%\programy\claude.cmd" goto blad
rmdir /s /q "%CEL%\npm-cache" 2>nul

echo  Zapisuje, gdzie DUALCORE ma ich szukac...
powershell -NoProfile -Command "$d='E:\DualCore\programy'; $k=[Microsoft.Win32.Registry]::CurrentUser.OpenSubKey('Environment',$true); $p=[string]$k.GetValue('Path','','DoNotExpandEnvironmentNames'); if (($p -split ';') -notcontains $d) { $k.SetValue('Path',($p.TrimEnd(';')+';'+$d).TrimStart(';'),'ExpandString') }; $k.Close()"
if errorlevel 1 goto blad
setx DUALCORE_DATA "%CEL%\dane" >nul
if errorlevel 1 goto blad

echo.
call "%CEL%\programy\codex.cmd" --version
call "%CEL%\programy\claude.cmd" --version
echo.
set "PATH=%PATH%;%ProgramFiles%\GitHub CLI"
where gh.exe >nul 2>nul
if not errorlevel 1 goto ghjest
echo  Instaluje GitHub CLI (do zmian w repo)...
winget install --exact --id GitHub.cli --source winget --accept-source-agreements --accept-package-agreements
where gh.exe >nul 2>nul
if errorlevel 1 goto bezgh
:ghjest
gh.exe auth status --hostname github.com >nul 2>nul
if not errorlevel 1 goto poGh
echo.
echo  Teraz logowanie do GitHuba. Skopiuj kod z ekranu, nacisnij Enter i wklej go w przegladarce.
echo.
echo TU-LOGOWANIE
if errorlevel 1 goto bezgh
goto poGh
:bezgh
echo.
echo  GitHub CLI jeszcze nie dziala. Rozmowa bedzie dzialac, zmiany w repo jeszcze nie.
:poGh
powershell -NoProfile -Command "$s=(New-Object -ComObject WScript.Shell); $l=$s.CreateShortcut([IO.Path]::Combine([Environment]::GetFolderPath('Desktop'),'DUALCORE.lnk')); $l.TargetPath='E:\DualCore\app\START_DUALCORE.bat'; $l.WorkingDirectory='E:\DualCore\app'; $l.IconLocation='E:\DualCore\app\ikona.ico'; $l.WindowStyle=7; $l.Save()"
echo  GOTOWE. Na pulpicie jest skrot DUALCORE. Zamknij stare okno DUALCORE.
echo.
set "PATH=%PATH%;%CEL%\programy"
set "DUALCORE_DATA=%CEL%\dane"
start "" "%CEL%\app\START_DUALCORE.bat"
rem
exit /b 0

:rozpakuj
echo  Najpierw rozpakuj caly plik ZIP (prawy przycisk, Wyodrebnij), a potem kliknij ZAINSTALUJ.bat w rozpakowanym folderze.
goto koniec
:brakdysku
echo  Nie moge odczytac dysku E. Zrob zrzut ekranu tego okna.
goto koniec
:format
echo  Dysk E nie jest w formacie NTFS, a zabezpieczenie DUALCORE go wymaga. Zrob zrzut ekranu.
goto koniec
:malo
echo  Na dysku E jest mniej niz 4 GB wolnego miejsca.
goto koniec
:braknode
echo  Nie widze Node.js. Zrob zrzut ekranu tego okna.
goto koniec
:blad
echo.
echo  Cos nie wyszlo. Zrob zrzut ekranu tego okna.
:koniec
echo.
rem
exit /b 1

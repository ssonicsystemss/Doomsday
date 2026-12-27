@echo off
rem ==== up4date - instalacja (dwuklik, raz). Prosi raz o prawa administratora. ====
rem Program siedzi w zasobniku (ikonka "u4" przy zegarze), co 10 minut sam sprawdza i podmienia 4GE, 4TUNE i MAKINA - bez wyskakujacych okienek.
rem Sam tez sie aktualizuje. Usuwa stary "4GE Updater" (zastepuje go).
setlocal
net session >nul 2>&1
if errorlevel 1 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
set "D=%LOCALAPPDATA%\up4date"
set "OLD=%LOCALAPPDATA%\4GE_Updater"
if not exist "%~dp0up4date.exe" (
    echo Brak pliku "up4date.exe" obok tego instalatora - rozpakuj caly folder z ZIP-a.
    pause
    exit /b 1
)
rem stary 4GE Updater (program i wersja z PowerShella) - precz; jego ustawienia przechodza do up4date
schtasks /Delete /F /TN "4GE Updater" >nul 2>&1
taskkill /F /IM "4GE Updater.exe" >nul 2>&1
schtasks /Delete /F /TN "up4date" >nul 2>&1
taskkill /F /IM "up4date.exe" >nul 2>&1
if not exist "%D%" mkdir "%D%"
if exist "%OLD%\settings.xml" if not exist "%D%\settings.xml" copy /Y "%OLD%\settings.xml" "%D%\settings.xml" >nul
del /Q "%OLD%\4GE Updater.exe" "%OLD%\4GE_Updater.ps1" "%OLD%\run_hidden.vbs" "%OLD%\new.ps1" >nul 2>&1
powershell -NoProfile -Command "Remove-Item ([Environment]::GetFolderPath('Desktop')+'\4GE Updater.lnk'),([Environment]::GetFolderPath('Desktop')+'\Sprawdz aktualizacje 4GE.lnk') -ErrorAction SilentlyContinue"

copy /Y "%~dp0up4date.exe" "%D%\up4date.exe" >nul
schtasks /Create /F /RL HIGHEST /IT /RU "%USERNAME%" /TN "up4date" /SC ONLOGON /TR "\"%D%\up4date.exe\" --background" >nul
if errorlevel 1 (echo Nie udalo sie ustawic startu z Windows ^(Harmonogram zadan^).) else (echo Start razem z Windows: ustawiony.)
powershell -NoProfile -Command "$s=(New-Object -ComObject WScript.Shell).CreateShortcut([Environment]::GetFolderPath('Desktop')+'\up4date.lnk'); $s.TargetPath='%D%\up4date.exe'; $s.Save()"
echo Ikona na pulpicie: "up4date" (otwiera okno; program i tak dziala w tle).
schtasks /Run /TN "up4date" >nul
echo.
echo Gotowe. Ikonka "u4" jest przy zegarze (moze byc schowana pod strzalka ^^).
pause

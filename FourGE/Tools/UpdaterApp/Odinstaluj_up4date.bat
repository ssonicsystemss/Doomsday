@echo off
rem ==== up4date - usuniecie (pluginy 4GE, 4TUNE i MAKINA zostaja) ====
net session >nul 2>&1
if errorlevel 1 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)
schtasks /Delete /F /TN "up4date" >nul 2>&1
taskkill /F /IM "up4date.exe" >nul 2>&1
schtasks /Delete /F /TN "4GE Updater" >nul 2>&1
taskkill /F /IM "4GE Updater.exe" >nul 2>&1
powershell -NoProfile -Command "Remove-Item ([Environment]::GetFolderPath('Desktop')+'\up4date.lnk'),([Environment]::GetFolderPath('Desktop')+'\4GE Updater.lnk'),([Environment]::GetFolderPath('Desktop')+'\Sprawdz aktualizacje 4GE.lnk') -ErrorAction SilentlyContinue"
rmdir /S /Q "%LOCALAPPDATA%\up4date" 2>nul
rmdir /S /Q "%LOCALAPPDATA%\4GE_Updater" 2>nul
echo up4date usuniety (pluginy 4GE, 4TUNE i MAKINA zostaly na miejscu).
pause
